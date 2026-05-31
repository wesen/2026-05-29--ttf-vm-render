# Run: python3 ttmp/.../scripts/03-bruteforce-flag-search.py /usr/share/fonts/fonts-go/Go-Regular.ttf <glyph_id>

"""Brute-force search for the correct instruction length that produces
matching coordinates when parsing a specific glyph's flag/coordinate data.
This was used to diagnose the TTF decoder coordinate parsing bug."""
import struct
import sys

def main(font_path, glyph_id):
    with open(font_path, 'rb') as f:
        data = f.read()
    
    nt = struct.unpack('>H', data[4:6])[0]
    glyf_off = head_off = loca_off = 0
    for i in range(nt):
        e = data[12+i*16:12+(i+1)*16]
        tag = e[0:4].decode('ascii')
        off = struct.unpack('>I', e[8:12])[0]
        if tag == 'glyf': glyf_off = off
        elif tag == 'head': head_off = off
        elif tag == 'loca': loca_off = off

    idx = struct.unpack('>h', data[head_off+50:head_off+52])[0]
    gid = int(glyph_id)
    
    if idx == 0:
        o1 = struct.unpack('>H', data[loca_off+gid*2:loca_off+gid*2+2])[0] * 2
        o2 = struct.unpack('>H', data[loca_off+(gid+1)*2:loca_off+(gid+1)*2+2])[0] * 2
    else:
        o1 = struct.unpack('>I', data[loca_off+gid*4:loca_off+gid*4+4])[0]
        o2 = struct.unpack('>I', data[loca_off+(gid+1)*4:loca_off+(gid+1)*4+4])[0]
    
    raw = data[glyf_off+o1:glyf_off+o2]
    print(f"Glyph {gid}: offset={o1}, len={o2-o1}")
    print(f"Raw hex: {raw.hex()}")
    
    # Parse header
    nc = struct.unpack('>h', raw[0:2])[0]
    print(f"n_contours={nc}")
    if nc <= 0:
        print("Compound glyph, skipping")
        return
    
    # Get total_points from endPts
    p = 10
    end_pts = []
    for c in range(nc):
        ep = struct.unpack('>H', raw[p:p+2])[0]; p += 2
        end_pts.append(ep)
    total_points = end_pts[-1] + 1
    print(f"endPts={end_pts} total_points={total_points}")
    
    # Try different instruction lengths
    instr_start = p + 2  # after the instrLen field
    instr_len_field = struct.unpack('>H', raw[p:p+2])[0]
    print(f"Declared instructionLength={instr_len_field}")
    
    for instr_len in range(0, min(50, len(raw) - instr_start)):
        flag_start = instr_start + instr_len
        if flag_start >= len(raw):
            continue
        
        # Read flags with repeat expansion
        pp = flag_start
        flags = []
        fi = 0
        ok = True
        while fi < total_points:
            if pp >= len(raw):
                ok = False; break
            f = raw[pp]; pp += 1
            flags.append(f)
            fi += 1
            if f & 0x80:
                if pp >= len(raw):
                    ok = False; break
                rep = raw[pp]; pp += 1
                while rep > 0 and fi < total_points:
                    flags.append(f); fi += 1; rep -= 1
        
        if not ok or len(flags) != total_points:
            continue
        
        # Read X
        cx = 0; xs = []
        for i in range(total_points):
            if flags[i] & 0x02:
                if pp >= len(raw): ok = False; break
                d = raw[pp]; pp += 1
                cx += d if (flags[i] & 0x10) else -d
            else:
                if flags[i] & 0x10: pass
                else:
                    if pp+2 > len(raw): ok = False; break
                    d = struct.unpack('>h', raw[pp:pp+2])[0]; pp += 2
                    cx += d
            xs.append(cx)
        
        if not ok: continue
        
        # Read Y
        cy = 0; ys = []
        for i in range(total_points):
            if flags[i] & 0x04:
                if pp >= len(raw): ok = False; break
                d = raw[pp]; pp += 1
                cy += d if (flags[i] & 0x20) else -d
            else:
                if flags[i] & 0x20: pass
                else:
                    if pp+2 > len(raw): ok = False; break
                    d = struct.unpack('>h', raw[pp:pp+2])[0]; pp += 2
                    cy += d
            ys.append(cy)
        
        if not ok: continue
        
        # Check if we consumed exactly the right number of bytes
        if pp == len(raw):
            oncurve = [bool(f & 1) for f in flags]
            print(f"\n✓ instrLen={instr_len}: EXACT byte consumption ({pp} == {len(raw)})")
            print(f"  flags: {[hex(f) for f in flags]}")
            print(f"  X: {xs}")
            print(f"  Y: {ys}")
            print(f"  oncurve: {oncurve}")

if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} font.ttf glyph_id")
        sys.exit(1)
    main(sys.argv[1], sys.argv[2])
