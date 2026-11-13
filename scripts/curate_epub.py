#!/usr/bin/env python3
"""Curate one EPUB for the book info page (see AGENTS.md, "Curating a book").

    scripts/curate_epub.py BOOK.epub NOTES.json [--sd /Volumes/EEGOREAD]

NOTES.json: {"year", "original", "translator", "about", "anecdote",
"author-life", "author-bio": str, "recommended": ["Title|Author|Why", ...]}.

Writes "Author - Title.epub" next to BOOK.epub with junk metadata stripped and
the notes as <meta name="eegoread:KEY">. With --sd and BOOK.epub under
SD/BOOKS, the original is replaced and the reading position follows the new
name (the device keys its cache by std::hash of the path).
"""
import argparse, html, json, os, re, shutil, sys, tempfile, zipfile


def device_hash(path: str) -> int:
    """std::hash<std::string> on the ESP32 (libstdc++ 32-bit murmur2)."""
    data, m = path.encode(), 0x5BD1E995
    h, i, n = (0xC70F6907 ^ len(data)) & 0xFFFFFFFF, 0, len(data)
    while n >= 4:
        k = (int.from_bytes(data[i:i + 4], "little") * m) & 0xFFFFFFFF
        k = ((k ^ (k >> 24)) * m) & 0xFFFFFFFF
        h = ((h * m) & 0xFFFFFFFF) ^ k
        i, n = i + 4, n - 4
    if n == 3: h ^= data[i + 2] << 16
    if n >= 2: h ^= data[i + 1] << 8
    if n >= 1: h = ((h ^ data[i]) * m) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * m) & 0xFFFFFFFF
    return h ^ (h >> 15)


def curate_opf(opf: str, notes: dict) -> str:
    opf = re.sub(r'\s*<meta name="(calibre|eegoread):[^"]*" content="[^"]*"\s*/>', "", opf)
    opf = re.sub(r'\s*<dc:contributor[^>]*role="bkp"[^>]*>[^<]*</dc:contributor>', "", opf)
    opf = re.sub(r'\s*<dc:identifier[^>]*scheme="calibre"[^>]*>[^<]*</dc:identifier>', "", opf)
    opf = re.sub(r"&lt;p&gt;[A-Z]{2,6}\d{5,}&lt;/p&gt;\s*", "", opf)  # store codes in the blurb
    pairs = [(k, v) for k, v in notes.items() if k != "recommended" and v]
    pairs += [("recommended", r) for r in notes.get("recommended", [])]
    meta = "".join(f'\n    <meta name="eegoread:{k}" content="{html.escape(v, quote=True)}"/>' for k, v in pairs)
    return re.sub(r"\s*</(opf:)?metadata>", lambda m: meta + "\n  " + m.group(0).strip(), opf, count=1)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("epub")
    ap.add_argument("notes")
    ap.add_argument("--sd")
    a = ap.parse_args()
    notes = json.load(open(a.notes, encoding="utf-8"))

    src = zipfile.ZipFile(a.epub)
    container = src.read("META-INF/container.xml").decode()
    opf_path = re.search(r'full-path="([^"]+)"', container).group(1)
    opf = src.read(opf_path).decode("utf-8")
    title = html.unescape(re.search(r"<dc:title[^>]*>([^<]+)", opf).group(1).strip())
    author = html.unescape(re.search(r"<dc:creator[^>]*>([^<]+)", opf).group(1).strip())
    name = re.sub(r'[\\/:*?"<>|]', "", f"{author} - {title}") + ".epub"
    out = os.path.join(os.path.dirname(os.path.abspath(a.epub)), name)

    fd, tmp = tempfile.mkstemp(suffix=".epub")
    os.close(fd)
    with zipfile.ZipFile(tmp, "w") as dst:
        dst.writestr(zipfile.ZipInfo("mimetype"), b"application/epub+zip", zipfile.ZIP_STORED)
        for item in src.infolist():
            if item.filename == "mimetype" or os.path.basename(item.filename).startswith("."):
                continue
            data = curate_opf(opf, notes).encode() if item.filename == opf_path else src.read(item)
            dst.writestr(item.filename, data, zipfile.ZIP_DEFLATED, 9)
    src.close()

    old_abs = os.path.abspath(a.epub)
    shutil.move(tmp, out)
    if old_abs != out:
        os.remove(old_abs)
    print(out)

    if a.sd:
        sd = os.path.abspath(a.sd)
        old, new = "/" + os.path.relpath(old_abs, sd), "/" + os.path.relpath(out, sd)
        if old == new:
            return
        crosspoint = os.path.join(sd, ".crosspoint")
        old_cache = os.path.join(crosspoint, f"epub_{device_hash(old)}")
        new_cache = os.path.join(crosspoint, f"epub_{device_hash(new)}")
        progress = os.path.join(old_cache, "progress.bin")
        if os.path.exists(progress):
            os.makedirs(new_cache, exist_ok=True)
            shutil.copy(progress, new_cache)
        shutil.rmtree(old_cache, ignore_errors=True)
        for f in ("recent.json", "state.json"):
            p = os.path.join(crosspoint, f)
            if os.path.exists(p):
                s = open(p, encoding="utf-8").read().replace(old, new)
                s = s.replace(os.path.basename(old_cache), os.path.basename(new_cache))
                open(p, "w", encoding="utf-8").write(s)
        idx = os.path.join(crosspoint, "library.idx")
        if os.path.exists(idx):
            os.remove(idx)
        print(f"moved position {old} -> {new}")


if __name__ == "__main__":
    sys.exit(main())
