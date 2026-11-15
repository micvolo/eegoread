#!/usr/bin/env python3
"""Mac-only book preparation CLI. Authentication and downloads stay outside firmware.

Unofficial eapi endpoints verified against an eapi-compatible book catalog:
https://catalog.example.com
No upstream account-management or registration code is included.
"""
import argparse
import getpass
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from urllib.parse import urlsplit, urljoin
import xml.etree.ElementTree as ET
import zipfile

import requests

from mac_keychain import Keychain

ROOT = Path(__file__).resolve().parent.parent
LANGUAGES = {"it": "italian", "en": "english"}
MAX_BYTES = 128 * 1024 * 1024
DEFAULT_ORIGIN = "https://catalog.example.com"
SD_ROOT = Path("/Volumes/EEGOREAD")


def https_url(value, origin_only=False):
    u = urlsplit(value.strip())
    if (u.scheme != "https" or not u.hostname or u.username or u.password or
            u.fragment or (origin_only and (u.path not in ("", "/") or u.query))):
        raise ValueError("Indica un URL HTTPS completo; per il login usa solo https://dominio.")
    return f"https://{u.netloc}" if origin_only else value.strip()


class Client:
    def __init__(self, origin, user=None, key=None):
        self.origin = https_url(origin, origin_only=True)
        self.http = requests.Session()
        self.http.trust_env = False  # do not pick up unrelated .netrc credentials
        self.http.headers["User-Agent"] = "Eegoread-books/1.0"
        self.http.cookies.set("siteLanguageV2", "en")
        if user and key:
            self.http.cookies.set("remix_userid", str(user))
            self.http.cookies.set("remix_userkey", key)

    def api(self, path, data=None):
        try:
            r = self.http.request("POST" if data is not None else "GET", self.origin + path,
                                  data=data, timeout=(10, 30), allow_redirects=False)
        except requests.RequestException:
            raise RuntimeError("Connessione HTTPS non riuscita. Controlla il sito e la rete.") from None
        if r.status_code != 200:
            raise RuntimeError(f"API HTTP {r.status_code}: accesso non riuscito; nessun redirect seguito.")
        try:
            result = r.json()
        except ValueError:
            raise RuntimeError("Il sito non ha restituito JSON: API o protezione anti-bot non compatibile.") from None
        if not isinstance(result, dict) or not result.get("success"):
            raise RuntimeError("Richiesta rifiutata dall’API. Verifica login, sessione e limiti dell’account.")
        return result


def session():
    raw = Keychain().get()
    if not raw:
        raise RuntimeError("Prima esegui: ./eegoread books login")
    token = json.loads(raw)
    return Client(token["origin"], token["user"], token["key"])


def login(args):
    if not sys.stdin.isatty():
        raise RuntimeError("Esegui il login nel tuo Terminale interattivo; non passare credenziali come argomenti.")
    origin = https_url(args.url or DEFAULT_ORIGIN, origin_only=True)
    print(f"Login su {origin} (cambia indirizzo con --url https://dominio).")
    email = input("Email dell’account: ").strip()
    password = getpass.getpass("Password (nascosta): ")
    if not email or not password:
        raise ValueError("Email e password sono obbligatorie.")
    result = Client(origin).api("/eapi/user/login", {"email": email, "password": password})
    password = None
    user = result.get("user", {})
    if not user.get("id") or not user.get("remix_userkey"):
        raise RuntimeError("Il login non ha restituito un token di sessione utilizzabile.")
    Keychain().put(json.dumps({"origin": origin, "user": str(user["id"]), "key": user["remix_userkey"]}))
    print("Login verificato. Token salvato nel Portachiavi come eegoread.books; password non salvata.")


def search(args):
    client = session()
    found, seen = [], set()
    for language in args.language or ["it", "en"]:
        result = client.api("/eapi/book/search", {"message": args.query, "languages": LANGUAGES[language],
                            "extensions[]": "epub", "limit": args.limit, "page": 1})
        for book in result.get("books", []):
            identity = (str(book["id"]), str(book["hash"]))
            if identity in seen:
                continue
            seen.add(identity)
            found.append({k: book.get(k) for k in ("id", "hash", "title", "author", "language", "year", "publisher", "extension", "filesizeString")})
    if args.json:
        print(json.dumps(found, ensure_ascii=False, indent=2))
    else:
        for b in found:
            print(f"{b['id']} {b['hash']}  {b['language']}  {b['title']} — {b['author']} ({b['year']})  {b['filesizeString']}")
        if not found:
            print("Nessun EPUB trovato nelle lingue selezionate.")


def epub_metadata(path):
    with zipfile.ZipFile(path) as z:
        if sum(i.file_size for i in z.infolist()) > 256 * 1024 * 1024:
            raise ValueError("Contenuto EPUB decompresso oltre il limite di 256 MB.")
        if z.read("mimetype").strip() != b"application/epub+zip":
            raise ValueError("Il file scaricato non è un EPUB.")
        container = ET.fromstring(z.read("META-INF/container.xml"))
        opf = container.find(".//{*}rootfile").attrib["full-path"]
        root = ET.fromstring(z.read(opf))
        title, author, language = (root.findtext(".//{*}" + k, "").strip() for k in ("title", "creator", "language"))
        if not title or not author or not language:
            raise ValueError("EPUB privo di titolo, autore o lingua.")
        if z.testzip() is not None:
            raise ValueError("EPUB corrotto.")
        return title, author, language


def fetch_file(url, destination):
    # Separate client: signed download links never receive login cookies or .netrc credentials.
    with requests.Session() as http:
        http.trust_env = False
        for _ in range(6):
            http.cookies.clear()
            with http.get(https_url(url), stream=True, timeout=(10, 60), allow_redirects=False) as r:
                if r.status_code in (301, 302, 303, 307, 308):
                    if not r.headers.get("Location"):
                        raise RuntimeError("Redirect di download senza destinazione.")
                    url = https_url(urljoin(url, r.headers["Location"]))
                    continue
                if r.status_code != 200:
                    raise RuntimeError(f"Download HTTP {r.status_code}.")
                total = 0
                for chunk in r.iter_content(65536):
                    total += len(chunk)
                    if total > MAX_BYTES:
                        raise ValueError("Download oltre il limite di 128 MB.")
                    destination.write(chunk)
                return
    raise RuntimeError("Troppi redirect durante il download.")


def download(args):
    # IDs and hashes become path components, never arbitrary URLs or filesystem paths.
    if not args.id.isdecimal() or not args.hash.isalnum():
        raise ValueError("ID o hash del libro non valido.")
    data = session().api(f"/eapi/book/{args.id}/{args.hash}/file")["file"]
    if str(data.get("extension", "")).lower() != "epub":
        raise ValueError("L’edizione scelta non è EPUB.")
    url = https_url(data["downloadLink"])
    out = ROOT / ".cache/books" / f"{args.id}-{args.hash}.epub"
    out.parent.mkdir(parents=True, exist_ok=True)
    fd, pending = tempfile.mkstemp(dir=out.parent, suffix=".part")
    try:
        with os.fdopen(fd, "wb") as f:
            fetch_file(url, f)
        title, author, language = epub_metadata(pending)
        os.replace(pending, out)
    finally:
        Path(pending).unlink(missing_ok=True)
    print(f"{title} — {author} [{language}]\n{out}\nDa curare con note verificate prima di installarlo.")


def install(args):
    src, notes_path = Path(args.epub).resolve(), Path(args.notes).resolve()
    epub_metadata(src)
    notes = json.loads(notes_path.read_text())
    if not isinstance(notes, dict) or not notes.get("about") or not notes.get("author-bio"):
        raise ValueError("Servono note verificate con almeno about e author-bio, nella lingua del libro.")
    if len(notes.get("about", "")) > 400 or len(notes.get("author-bio", "")) > 300:
        raise ValueError("Note troppo lunghe: about ≤400, author-bio ≤300 caratteri.")
    recommendations = notes.get("recommended", [])
    if not isinstance(recommendations, list) or len(recommendations) != 3 or any(
            not isinstance(r, str) or len(r.split("|")) != 3 or not all(r.split("|")) for r in recommendations):
        raise ValueError("Servono esattamente tre consigli: Titolo|Autore|Motivo.")
    with tempfile.TemporaryDirectory(prefix="eegoread-curate-") as work:
        working = Path(work) / "incoming.epub"
        shutil.copyfile(src, working)
        subprocess.run([sys.executable, str(ROOT / "scripts/curate_epub.py"), str(working), str(notes_path)], check=True)
        curated, = Path(work).glob("*.epub")
        epub_metadata(curated)
        master = ROOT / "books" / curated.name
        if master.exists() and master.read_bytes() != curated.read_bytes():
            raise ValueError("Esiste già una copia master diversa: controllala prima di sostituirla.")
        shutil.copyfile(curated, master)
    subprocess.run([str(ROOT / "eegoread"), "sd"], check=True)
    target = SD_ROOT / "BOOKS" / master.name
    subprocess.run(["cp", "-X", str(master), str(target)], check=True)
    if hashlib.sha256(master.read_bytes()).digest() != hashlib.sha256(target.read_bytes()).digest():
        raise RuntimeError("La copia sulla SD non coincide con il master. Scheda lasciata montata.")
    subprocess.run([str(ROOT / "eegoread"), "sd", "eject"], check=True)
    print(f"Installato e verificato: {master.name}")


def main():
    parser = argparse.ArgumentParser(description="Libri sul Mac: italiano e inglese, solo EPUB. Credenziali nel Portachiavi.")
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("login", help="Login locale interattivo; salva il token, non la password")
    p.add_argument("--url", help=f"Origine HTTPS verificata nel browser (predefinito: {DEFAULT_ORIGIN})")
    sub.add_parser("status", help="Verifica la sessione salvata senza mostrare dati personali")
    sub.add_parser("logout", help="Elimina il token locale dal Portachiavi")
    p = sub.add_parser("search", help="Cerca prima in italiano, poi in inglese")
    p.add_argument("query")
    p.add_argument("--language", action="append", choices=LANGUAGES)
    p.add_argument("--limit", type=int, choices=range(1, 21), default=5, metavar="1..20")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("download", help="Scarica l’edizione scelta nella cache locale")
    p.add_argument("id")
    p.add_argument("hash")
    p = sub.add_parser("install", help="Cura un EPUB con note verificate, salva il master e copia sulla SD")
    p.add_argument("epub")
    p.add_argument("--notes", required=True)
    args = parser.parse_args()
    try:
        if args.command == "login":
            login(args)
        elif args.command == "logout":
            Keychain().delete()
            print("Token locale rimosso.")
        elif args.command == "status":
            session().api("/eapi/user/profile")
            print("Sessione valida.")
        elif args.command == "search":
            search(args)
        elif args.command == "download":
            download(args)
        elif args.command == "install":
            install(args)
    except requests.RequestException:
        parser.exit(1, "Errore: connessione o download interrotto. Riprova.\n")
    except (RuntimeError, ValueError, KeyError, OSError, zipfile.BadZipFile, ET.ParseError, subprocess.CalledProcessError) as exc:
        # API responses and credentials are never included in diagnostics.
        message = str(exc) if isinstance(exc, (RuntimeError, ValueError)) else type(exc).__name__
        parser.exit(1, f"Errore: {message}\n")


if __name__ == "__main__":
    main()
