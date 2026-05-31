# Run: python3 ttmp/.../scripts/04-render-glyphs-pgm.py <path.pgm>

"""Render PGM glyph images as ASCII art for visual inspection."""
import sys

def render_pgm(path, label=""):
    with open(path, 'rb') as f:
        f.readline()  # P5
        line2 = f.readline()
        line3 = f.readline()
        w, h = map(int, line2.split())
        data = f.read()
    if label:
        print(f"=== {label} ({w}x{h}) ===")
    else:
        print(f"=== {path} ({w}x{h}) ===")
    for y in range(h):
        row = data[y*w:(y+1)*w]
        line = ''
        for x in range(w):
            v = row[x]
            if v == 0: line += ' '
            elif v < 32: line += '.'
            elif v < 96: line += '+'
            elif v < 160: line += '#'
            else: line += '@'
        print(line)

if __name__ == '__main__':
    for path in sys.argv[1:]:
        render_pgm(path)
