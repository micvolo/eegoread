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
import argparse, html, json, os, re, shutil, subprocess, sys, tempfile, zipfile

MAX_IMAGE_EDGE = 768
IMAGE_EXTS = (".jpg", ".jpeg", ".png", ".gif", ".webp")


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


def keep_meta(tag: str) -> bool:
    """Only the cover pointer and EPUB 3 property metas survive; tool/store junk goes."""
    name = re.search(r'\bname="([^"]*)"', tag)
    return name is None or name.group(1) == "cover"


def keep_identifier(tag: str) -> bool:
    """The package's unique identifier (it has an id) and the ISBN."""
    return 'id="' in tag.split(">")[0] or re.search(r'scheme="ISBN"', tag, re.I) is not None


def curate_opf(opf: str, notes: dict) -> str:
    opf = re.sub(r"\s*<!--.*?-->", "", opf, flags=re.S)
    opf = re.sub(r"\s*<meta\b[^>]*/>", lambda m: m.group(0) if keep_meta(m.group(0)) else "", opf)
    opf = re.sub(r"\s*<dc:identifier\b[^>]*>[^<]*</dc:identifier>",
                 lambda m: m.group(0) if keep_identifier(m.group(0)) else "", opf)
    opf = re.sub(r'\s*<dc:contributor[^>]*role="bkp"[^>]*>[^<]*</dc:contributor>', "", opf)
    opf = re.sub(r'\s*<dc:date[^>]*event="modification"[^>]*>[^<]*</dc:date>', "", opf)
    opf = re.sub(r"&lt;p&gt;[A-Z]{2,6}\d{5,}&lt;/p&gt;\s*", "", opf)  # store codes in the blurb
    pairs = [(k, v) for k, v in notes.items() if k != "recommended" and v]
    pairs += [("recommended", r) for r in notes.get("recommended", [])]
    meta = "".join(f'\n    <meta name="eegoread:{k}" content="{html.escape(v, quote=True)}"/>' for k, v in pairs)
    return re.sub(r"\s*</(opf:)?metadata>", lambda m: meta + "\n  " + m.group(0).strip(), opf, count=1)


def curate_ncx(ncx: bytes, title: str) -> bytes:
    """Drop TOC entries that only repeat the book title or point at the printed
    contents page; their children move up one level."""
    import xml.etree.ElementTree as ET
    ns = "http://www.daisy.org/z3986/2005/ncx/"
    ET.register_namespace("", ns)
    root = ET.fromstring(ncx)
    redundant = {title.casefold(), "contents", "table of contents", "indice", "sommario"}

    def clean(parent):
        for i, point in enumerate(list(parent)):
            if point.tag != f"{{{ns}}}navPoint":
                continue
            clean(point)
            label = point.find(f"{{{ns}}}navLabel/{{{ns}}}text")
            if label is not None and (label.text or "").strip().casefold() in redundant:
                at = list(parent).index(point)
                parent.remove(point)
                for j, child in enumerate(point.findall(f"{{{ns}}}navPoint")):
                    parent.insert(at + j, child)

    clean(root.find(f"{{{ns}}}navMap"))
    ET.indent(root)
    return ("<?xml version='1.0' encoding='utf-8'?>\n" + ET.tostring(root, encoding="unicode")).encode()


def is_progressive_jpeg(data: bytes) -> bool:
    """True when the first frame header is SOF2 (progressive DCT)."""
    i = 2
    while i + 4 <= len(data) and data[i] == 0xFF:
        marker = data[i + 1]
        if marker in (0xC0, 0xC1):
            return False
        if marker == 0xC2:
            return True
        if marker == 0xDA:
            return False
        i += 2 + int.from_bytes(data[i + 2:i + 4], "big")
    return False


def baseline_jpeg(data: bytes) -> bytes:
    """The device decodes progressive JPEGs as blocky noise: rewrite them as
    baseline, losslessly (jpegtran keeps the DCT coefficients)."""
    if not is_progressive_jpeg(data):
        return data
    out = subprocess.run(["jpegtran", "-copy", "none", "-optimize"], input=data, capture_output=True, check=True)
    return out.stdout


def optimize_image(data: bytes, filename: str) -> bytes:
    """Downscale oversized images to the panel's longest edge (768 px) so the
    device does not waste time decoding multi-megapixel art, and rewrite
    progressive JPEGs as baseline."""
    low = filename.lower()
    if shutil.which("sips") and low.endswith((".jpg", ".jpeg", ".png")):
        suffix = os.path.splitext(low)[1]
        fd, tmp = tempfile.mkstemp(suffix=suffix)
        try:
            with os.fdopen(fd, "wb") as f:
                f.write(data)
            info = subprocess.run(["sips", "-g", "pixelWidth", "-g", "pixelHeight", tmp],
                                  capture_output=True, text=True)
            w = re.search(r"pixelWidth:\s*(\d+)", info.stdout)
            h = re.search(r"pixelHeight:\s*(\d+)", info.stdout)
            if w and h and max(int(w.group(1)), int(h.group(1))) > MAX_IMAGE_EDGE:
                cmd = ["sips", "-Z", str(MAX_IMAGE_EDGE)]
                if low.endswith((".jpg", ".jpeg")):
                    cmd += ["-s", "formatOptions", "85"]
                cmd.append(tmp)
                if subprocess.run(cmd, capture_output=True).returncode == 0:
                    resized = open(tmp, "rb").read()
                    if resized:
                        data = resized
        finally:
            if os.path.exists(tmp):
                os.remove(tmp)
    if low.endswith((".jpg", ".jpeg")):
        data = baseline_jpeg(data)
    return data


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
            low = item.filename.lower()
            if item.filename == opf_path:
                data = curate_opf(opf, notes).encode()
                compress = zipfile.ZIP_DEFLATED
            elif low.endswith(".ncx"):
                data = curate_ncx(src.read(item), title)
                compress = zipfile.ZIP_DEFLATED
            elif low.endswith(IMAGE_EXTS):
                data = optimize_image(src.read(item), item.filename)
                # Images are already compressed; storing skips inflate on ESP32.
                compress = zipfile.ZIP_STORED
            else:
                data = src.read(item)
                compress = zipfile.ZIP_DEFLATED
            if compress == zipfile.ZIP_STORED:
                dst.writestr(item.filename, data, zipfile.ZIP_STORED)
            else:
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
