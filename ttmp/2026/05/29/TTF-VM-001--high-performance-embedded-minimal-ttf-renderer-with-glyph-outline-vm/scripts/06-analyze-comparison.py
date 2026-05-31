# Run: python3 ttmp/.../scripts/06-analyze-comparison.py /path/to/compare/directory/

#!/usr/bin/env python3
"""Analyze side-by-side comparison PNGs from the glyph atlas.
Reads the compare/ directory, finds the red divider, and reports
per-row pixel value statistics for both halves to identify rendering
differences, misalignment, and artifacts.
Usage: python3 06-analyze-comparison.py <atlas_dir> [glyph_hex ...]
"""
import sys, os
from PIL import Image

def analyze_glyph(path, name):
    img = Image.open(path)
    w, h = img.size
    
    div_x = None
    for x in range(w):
        r, g, b = img.getpixel((x, h//2))
        if r > 150 and g < 100 and b < 100:
            div_x = x; break
    if div_x is None:
        print(f"  {name}: no divider found")
        return
    
    our_first = our_last = stb_first = stb_last = None
    for y in range(0, h, 8):
        for x in range(0, div_x-2, 8):
            r, g, b = img.getpixel((x, y+4))
            if r < 240:
                if our_first is None: our_first = y//8
                our_last = y//8
                break
    for y in range(0, h, 8):
        for x in range(div_x+3, w, 8):
            r, g, b = img.getpixel((x, y+4))
            if r < 240:
                if stb_first is None: stb_first = y//8
                stb_last = y//8
                break
    
    print(f"  {name}: our rows {our_first}-{our_last} ({our_last-our_first+1}h), "
          f"stb rows {stb_first}-{stb_last} ({stb_last-stb_first+1}h), "
          f"offset={our_first - stb_first if our_first and stb_first else '?'}")

if __name__ == "__main__":
    atlas_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    glyphs = sys.argv[2:] if len(sys.argv) > 2 else None
    
    compare_dir = os.path.join(atlas_dir, "compare")
    if not os.path.isdir(compare_dir):
        print(f"No compare/ directory in {atlas_dir}")
        sys.exit(1)
    
    for fn in sorted(os.listdir(compare_dir)):
        if not fn.startswith("glyph_") or not fn.endswith(".png"):
            continue
        cp_hex = fn.replace("glyph_", "").replace(".png", "")
        if glyphs and cp_hex not in glyphs:
            continue
        analyze_glyph(os.path.join(compare_dir, fn), fn)
