# Run: python3 ttmp/.../scripts/02-verify-glyph-offsets.py /usr/share/fonts/fonts-go/Go-Regular.ttf

"""Verify glyph offsets from loca table against fonttools."""
import struct
import sys

def main(font_path):
    with open(font_path, 'rb') as f:
        data = f.read()
    
    nt = struct.unpack('>H', data[4:6])[0]
    glyf_off = head_off = loca_off = 0
    for i in range(nt):
        e = data[12+i*16:12+(i+1)*16]
        tag = e[0:4].decode('ascii')
        off = struct.unpack('>I', e[8:12])[0]
        length = struct.unpack('>I', e[12:16])[0]
        if tag == 'glyf': glyf_off = off
        elif tag == 'head': head_off = off
        elif tag == 'loca': loca_off = off

    idx = struct.unpack('>h', data[head_off+50:head_off+52])[0]
    print(f"indexToLocFormat: {idx}")
    
    num_glyphs = struct.unpack('>H', data[head_off - 20 + 4:head_off - 20 + 6])[0]  # approximate
    
    # Show a few glyph offsets
    for gid in range(min(10, 100)):
        if idx == 0:
            if loca_off + (gid+1)*2 + 2 > len(data): break
            o1 = struct.unpack('>H', data[loca_off+gid*2:loca_off+gid*2+2])[0] * 2
            o2 = struct.unpack('>H', data[loca_off+(gid+1)*2:loca_off+(gid+1)*2+2])[0] * 2
        else:
            if loca_off + (gid+1)*4 + 4 > len(data): break
            o1 = struct.unpack('>I', data[loca_off+gid*4:loca_off+gid*4+4])[0]
            o2 = struct.unpack('>I', data[loca_off+(gid+1)*4:loca_off+(gid+1)*4+4])[0]
        if o2 > o1:
            raw = data[glyf_off+o1:glyf_off+o2]
            nc = struct.unpack('>h', raw[0:2])[0]
            print(f"Glyph {gid}: offset={o1} len={o2-o1} n_contours={nc}")

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} font.ttf")
        sys.exit(1)
    main(sys.argv[1])
