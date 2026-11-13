"""Generate the bundled Noto Serif UI sizes with the active Python environment."""

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
FONT_DIR = ROOT / "lib/EpdFont/builtinFonts"
UI_FONTS = (
    ("serif_ui_small", 10, "Regular"),
    ("serif_ui_subtitle", 13, "Regular"),
    ("serif_ui_subtitle_bold", 13, "Bold"),
    ("serif_ui_body", 15, "Regular"),
    ("serif_ui_body_bold", 15, "Bold"),
)


def main():
    for name, size, weight in UI_FONTS:
        # Only replace a generated header after conversion succeeds.
        result = subprocess.run(
            [
                sys.executable,
                str(ROOT / "lib/EpdFont/scripts/fontconvert.py"),
                name,
                str(size),
                str(FONT_DIR / "source/NotoSerif" / f"NotoSerif-{weight}.ttf"),
            ],
            stdout=subprocess.PIPE,
            check=True,
        )
        (FONT_DIR / f"{name}.h").write_bytes(result.stdout)


if __name__ == "__main__":
    main()
