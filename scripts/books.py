#!/usr/bin/env python3
"""Mac-only book preparation CLI. Authentication and downloads stay outside firmware."""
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
ORIGIN_ENV = "EEGOREAD_BOOKS_URL"
SD_ROOT = Path("/Volumes/EEGOREAD")


def https_url(value, origin_only=False):
    u = urlsplit(value.strip())
    if (u.scheme != "https" or not u.hostname or u.username or u.password or
            u.fragment or (origin_only and (u.path not in ("", "/") or u.query))):
        raise ValueError("Provide a full HTTPS URL; for login use only https://domain.")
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
            raise RuntimeError("HTTPS request failed. Check the site and your network.") from None
        if r.status_code != 200:
            raise RuntimeError(f"API HTTP {r.status_code}: request failed; redirects are not followed.")
        try:
            result = r.json()
        except ValueError:
            raise RuntimeError("The server did not return JSON: incompatible API or anti-bot challenge.") from None
        if not isinstance(result, dict) or not result.get("success"):
            raise RuntimeError("API rejected the request. Check your login, session and account limits.")
        return result


def session():
    raw = Keychain().get()
    if not raw:
        raise RuntimeError("Run ./eegoread books login first.")
    token = json.loads(raw)
    return Client(token["origin"], token["user"], token["key"])


def login(args):
    if not sys.stdin.isatty():
        raise RuntimeError("Run login in an interactive terminal; do not pass credentials as arguments.")
    raw_origin = args.url or os.environ.get(ORIGIN_ENV, "")
    if not raw_origin:
        raise ValueError(f"Pass the catalog origin with --url https://domain or {ORIGIN_ENV}.")
    origin = https_url(raw_origin, origin_only=True)
    print(f"Logging in to {origin}.")
    email = input("Account email: ").strip()
    password = getpass.getpass("Password (hidden): ")
    if not email or not password:
        raise ValueError("Email and password are required.")
    result = Client(origin).api("/eapi/user/login", {"email": email, "password": password})
    password = None
    user = result.get("user", {})
    if not user.get("id") or not user.get("remix_userkey"):
        raise RuntimeError("Login did not return a usable session token.")
    Keychain().put(json.dumps({"origin": origin, "user": str(user["id"]), "key": user["remix_userkey"]}))
    print("Login verified. Session token saved to Keychain under eegoread.books; password not stored.")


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
            print("No EPUB found in the selected languages.")


def epub_metadata(path):
    with zipfile.ZipFile(path) as z:
        if sum(i.file_size for i in z.infolist()) > 256 * 1024 * 1024:
            raise ValueError("Uncompressed EPUB content exceeds the 256 MB limit.")
        if z.read("mimetype").strip() != b"application/epub+zip":
            raise ValueError("Downloaded file is not an EPUB.")
        container = ET.fromstring(z.read("META-INF/container.xml"))
        opf = container.find(".//{*}rootfile").attrib["full-path"]
        root = ET.fromstring(z.read(opf))
        title, author, language = (root.findtext(".//{*}" + k, "").strip() for k in ("title", "creator", "language"))
        if not title or not author or not language:
            raise ValueError("EPUB is missing title, author or language.")
        if z.testzip() is not None:
            raise ValueError("Corrupted EPUB.")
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
                        raise RuntimeError("Download redirect without a Location header.")
                    url = https_url(urljoin(url, r.headers["Location"]))
                    continue
                if r.status_code != 200:
                    raise RuntimeError(f"Download HTTP {r.status_code}.")
                total = 0
                for chunk in r.iter_content(65536):
                    total += len(chunk)
                    if total > MAX_BYTES:
                        raise ValueError("Download exceeds the 128 MB limit.")
                    destination.write(chunk)
                return
    raise RuntimeError("Too many redirects during download.")


def download(args):
    # IDs and hashes become path components, never arbitrary URLs or filesystem paths.
    if not args.id.isdecimal() or not args.hash.isalnum():
        raise ValueError("Invalid book ID or hash.")
    data = session().api(f"/eapi/book/{args.id}/{args.hash}/file")["file"]
    if str(data.get("extension", "")).lower() != "epub":
        raise ValueError("Selected edition is not an EPUB.")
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
    print(f"{title} — {author} [{language}]\n{out}\nCurate with verified notes before installing.")


def install(args):
    src, notes_path = Path(args.epub).resolve(), Path(args.notes).resolve()
    epub_metadata(src)
    notes = json.loads(notes_path.read_text())
    if not isinstance(notes, dict) or not notes.get("about") or not notes.get("author-bio"):
        raise ValueError("Verified notes require at least about and author-bio, in the book's language.")
    if len(notes.get("about", "")) > 400 or len(notes.get("author-bio", "")) > 300:
        raise ValueError("Notes too long: about <= 400, author-bio <= 300 characters.")
    recommendations = notes.get("recommended", [])
    if not isinstance(recommendations, list) or len(recommendations) != 3 or any(
            not isinstance(r, str) or len(r.split("|")) != 3 or not all(r.split("|")) for r in recommendations):
        raise ValueError("Exactly three recommendations are required: Title|Author|Why.")
    with tempfile.TemporaryDirectory(prefix="eegoread-curate-") as work:
        working = Path(work) / "incoming.epub"
        shutil.copyfile(src, working)
        subprocess.run([sys.executable, str(ROOT / "scripts/curate_epub.py"), str(working), str(notes_path)], check=True)
        curated, = Path(work).glob("*.epub")
        epub_metadata(curated)
        master = ROOT / "books" / curated.name
        master.parent.mkdir(parents=True, exist_ok=True)
        if master.exists() and master.read_bytes() != curated.read_bytes():
            raise ValueError("A different local master copy already exists; inspect it before replacing.")
        shutil.copyfile(curated, master)
    subprocess.run([str(ROOT / "eegoread"), "sd"], check=True)
    target = SD_ROOT / "BOOKS" / master.name
    subprocess.run(["cp", "-X", str(master), str(target)], check=True)
    if hashlib.sha256(master.read_bytes()).digest() != hashlib.sha256(target.read_bytes()).digest():
        raise RuntimeError("SD copy does not match local master. Card left mounted.")
    subprocess.run([str(ROOT / "eegoread"), "sd", "eject"], check=True)
    print(f"Installed and verified: {master.name}")


def main():
    parser = argparse.ArgumentParser(description="Mac book helper: Italian and English EPUBs. Credentials stay in Keychain.")
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("login", help="Interactive local login; saves session token, not password")
    p.add_argument("--url", help=f"Catalog HTTPS origin (or {ORIGIN_ENV} env var)")
    sub.add_parser("status", help="Check saved session without printing personal data")
    sub.add_parser("logout", help="Delete local token from Keychain")
    p = sub.add_parser("search", help="Search Italian, then English EPUBs")
    p.add_argument("query")
    p.add_argument("--language", action="append", choices=LANGUAGES)
    p.add_argument("--limit", type=int, choices=range(1, 21), default=5, metavar="1..20")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("download", help="Download selected edition to local cache")
    p.add_argument("id")
    p.add_argument("hash")
    p = sub.add_parser("install", help="Curate EPUB with verified notes, save local master and copy to SD")
    p.add_argument("epub")
    p.add_argument("--notes", required=True)
    args = parser.parse_args()
    try:
        if args.command == "login":
            login(args)
        elif args.command == "logout":
            Keychain().delete()
            print("Local token removed.")
        elif args.command == "status":
            session().api("/eapi/user/profile")
            print("Session valid.")
        elif args.command == "search":
            search(args)
        elif args.command == "download":
            download(args)
        elif args.command == "install":
            install(args)
    except requests.RequestException:
        parser.exit(1, "Error: connection or download interrupted. Try again.\n")
    except (RuntimeError, ValueError, KeyError, OSError, zipfile.BadZipFile, ET.ParseError, subprocess.CalledProcessError) as exc:
        # API responses and credentials are never included in diagnostics.
        message = str(exc) if isinstance(exc, (RuntimeError, ValueError)) else type(exc).__name__
        parser.exit(1, f"Error: {message}\n")


if __name__ == "__main__":
    main()
