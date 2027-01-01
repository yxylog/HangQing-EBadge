#!/usr/bin/env python3
"""Generate XIAOQISTOCK's external 20px LVGL binary font (SIL OFL 1.1).

Prereqs: python3 tools/fetch_fonts.py ; npm install lv_font_conv (or pass --bin).
"""
import argparse
import hashlib
from pathlib import Path
import subprocess

# CJK Unified Ideographs + Extension A (0x3400-0x9FFF), ASCII, CJK punctuation,
# general punctuation, arrows and geometric shapes. About 27.6k Han glyphs.
RANGES = ("0x20-0x7E,0xA0-0xFF,0x2000-0x206F,0x2190-0x21FF,"
          "0x2460-0x24FF,0x25A0-0x25FF,0x3000-0x303F,0xFF00-0xFFEF,0x3400-0x9FFF")


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default=str(root / "tools/fonts/NotoSansSC-Regular.ttf"))
    ap.add_argument("--bin", default="lv_font_conv", help="lv_font_conv executable path")
    ap.add_argument("--out", default=str(root / "dist_font/stock_cjk_20.bin"))
    args = ap.parse_args()
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    cmd = [args.bin, "--font", args.font, "--size", "20", "--bpp", "2",
           "--format", "bin", "--no-compress", "--no-kerning",
           "--range", RANGES, "-o", str(out)]
    subprocess.run(cmd, check=True)
    data = out.read_bytes()
    print(f"OK {out} bytes={len(data)} sha256={hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
