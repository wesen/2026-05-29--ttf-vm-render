# Depends: fonttools (pip install fonttools), sqlite3

# Run: python3 ttmp/.../scripts/12-validate-glyphs-sqlite.py /usr/share/fonts/fonts-go/Go-Regular.ttf

#!/usr/bin/env python3
"""12-validate-glyphs-sqlite.py — Build SQLite database of per-glyph validation data.

Compares our C++ TTF decoder's output against fonttools ground truth,
stores per-glyph coordinate diffs, bytecode stats, and rendering metrics
in a SQLite database for systematic regression testing.

Compile the C++ decoder first:
  g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti \
      -fno-threadsafe-statics -DVM_STATIC_ALLOC \
      -Wno-missing-field-initializers -o glyph_dump src/glyph_dump.cpp

Usage: python3 12-validate-glyphs-sqlite.py <font.ttf> <glyph_dump_binary> [output.db]
"""
import sys, os, sqlite3, struct, subprocess, json
from fontTools.ttLib import TTFont

def create_db(db_path):
    """Create the SQLite schema for glyph validation data."""
    conn = sqlite3.connect(db_path)
    c = conn.cursor()
    
    c.executescript("""
    CREATE TABLE IF NOT EXISTS font_info (
        font_path TEXT PRIMARY KEY,
        num_glyphs INTEGER,
        units_per_em INTEGER,
        ascender INTEGER,
        descender INTEGER,
        created TEXT DEFAULT CURRENT_TIMESTAMP
    );
    
    CREATE TABLE IF NOT EXISTS glyph_ground_truth (
        font_path TEXT,
        glyph_id INTEGER,
        glyph_name TEXT,
        unicode_cp INTEGER,
        num_contours INTEGER,
        num_points INTEGER,
        end_pts TEXT,
        flags TEXT,
        coordinates TEXT,
        x_min INTEGER, y_min INTEGER,
        x_max INTEGER, y_max INTEGER,
        advance INTEGER,
        lsb INTEGER,
        instruction_length INTEGER,
        is_compound INTEGER,
        components TEXT,
        PRIMARY KEY (font_path, glyph_id)
    );
    
    CREATE TABLE IF NOT EXISTS glyph_decoded (
        font_path TEXT,
        glyph_id INTEGER,
        num_contours INTEGER,
        num_points INTEGER,
        flags TEXT,
        coordinates TEXT,
        x_min INTEGER, y_min INTEGER,
        x_max INTEGER, y_max INTEGER,
        advance INTEGER,
        lsb INTEGER,
        bytecode_size INTEGER,
        is_compound INTEGER,
        valid INTEGER,
        error TEXT,
        PRIMARY KEY (font_path, glyph_id)
    );
    
    CREATE TABLE IF NOT EXISTS coord_diff (
        font_path TEXT,
        glyph_id INTEGER,
        point_idx INTEGER,
        gt_x INTEGER, gt_y INTEGER,
        dec_x INTEGER, dec_y INTEGER,
        dx INTEGER, dy INTEGER,
        flag_gt INTEGER, flag_dec INTEGER,
        flag_match INTEGER,
        PRIMARY KEY (font_path, glyph_id, point_idx)
    );
    
    CREATE TABLE IF NOT EXISTS glyph_summary (
        font_path TEXT,
        glyph_id INTEGER,
        total_points INTEGER,
        coord_mismatches INTEGER,
        flag_mismatches INTEGER,
        max_coord_error INTEGER,
        avg_coord_error REAL,
        bytecode_size INTEGER,
        gt_instruction_size INTEGER,
        PRIMARY KEY (font_path, glyph_id)
    );
    
    CREATE TABLE IF NOT EXISTS render_metrics (
        font_path TEXT,
        glyph_id INTEGER,
        pixel_size INTEGER,
        aa_level INTEGER,
        our_width INTEGER, our_height INTEGER,
        stb_width INTEGER, stb_height INTEGER,
        our_x_offset INTEGER, our_y_offset INTEGER,
        stb_x_offset INTEGER, stb_y_offset INTEGER,
        total_pixels INTEGER,
        diff_pixels INTEGER,
        diff_pct REAL,
        PRIMARY KEY (font_path, glyph_id, pixel_size, aa_level)
    );
    """)
    
    conn.commit()
    return conn

def populate_ground_truth(conn, font_path, font):
    """Extract ground-truth data from fonttools for every glyph."""
    glyf = font['glyf']
    hmtx = font['hmtx']
    glyph_order = font.getGlyphOrder()
    
    # Build reverse cmap: glyph_id → unicode codepoint
    gid_to_cp = {}
    for table in font['cmap'].tables:
        if hasattr(table, 'cmap'):
            for cp, gname in table.cmap.items():
                gid = font.getGlyphID(gname)
                if gid is not None:
                    gid_to_cp[gid] = cp
    
    rows = []
    for gid, gname in enumerate(glyph_order):
        if gname not in glyf:
            continue
        g = glyf[gname]
        
        is_compound = g.numberOfContours < 0 if hasattr(g, 'numberOfContours') else False
        
        if is_compound:
            nc = -1
            end_pts = '[]'
            flags = '[]'
            coords = '[]'
            components = json.dumps([
                {"glyphName": c.glyphName, "x": c.x, "y": c.y}
                for c in g.components
            ]) if hasattr(g, 'components') else '[]'
            inst_len = len(g.program.getBytecode()) if hasattr(g, 'program') else 0
            np = 0
        else:
            nc = g.numberOfContours if hasattr(g, 'numberOfContours') and g.numberOfContours is not None else 0
            end_pts = json.dumps(g.endPtsOfContours) if hasattr(g, 'endPtsOfContours') else '[]'
            flags = json.dumps(list(g.flags)) if hasattr(g, 'flags') else '[]'
            coords = json.dumps([[int(x), int(y)] for x, y in g.coordinates]) if hasattr(g, 'coordinates') else '[]'
            components = '[]'
            inst_len = len(g.program.getBytecode()) if hasattr(g, 'program') else 0
            np = len(g.flags) if hasattr(g, 'flags') else 0
        
        adv, lsb = hmtx[gname]
        
        rows.append((
            font_path, gid, gname,
            gid_to_cp.get(gid),
            nc, np, end_pts, flags, coords,
            g.xMin if hasattr(g, 'xMin') and g.xMin is not None else 0,
            g.yMin if hasattr(g, 'yMin') and g.yMin is not None else 0,
            g.xMax if hasattr(g, 'xMax') and g.xMax is not None else 0,
            g.yMax if hasattr(g, 'yMax') and g.yMax is not None else 0,
            adv, lsb, inst_len,
            1 if is_compound else 0,
            components
        ))
    
    conn.executemany("""
    INSERT OR REPLACE INTO glyph_ground_truth
    (font_path, glyph_id, glyph_name, unicode_cp,
     num_contours, num_points, end_pts, flags, coordinates,
     x_min, y_min, x_max, y_max, advance, lsb, instruction_length,
     is_compound, components)
    VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)
    """, rows)
    conn.commit()
    return len(rows)

def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <font.ttf> <glyph_dump_binary> [output.db]")
        sys.exit(1)
    
    font_path = os.path.abspath(sys.argv[1])
    dump_bin = os.path.abspath(sys.argv[2])
    db_path = sys.argv[3] if len(sys.argv) > 3 else os.path.join(
        os.path.dirname(__file__), 'glyph_validation.db')
    
    print(f"Font: {font_path}")
    print(f"Dump binary: {dump_bin}")
    print(f"Database: {db_path}")
    
    # Load font
    font = TTFont(font_path)
    
    # Create DB
    conn = create_db(db_path)
    
    # Font info
    head = font['head']
    hhea = font['hhea']
    conn.execute("INSERT OR REPLACE INTO font_info VALUES (?,?,?,?,?,CURRENT_TIMESTAMP)",
                 (font_path, len(font['glyf']), head.unitsPerEm,
                  hhea.ascender, hhea.descender))
    conn.commit()
    print(f"Font info: {len(font['glyf'])} glyphs, unitsPerEm={head.unitsPerEm}")
    
    # Ground truth
    n = populate_ground_truth(conn, font_path, font)
    print(f"Ground truth: {n} glyphs stored")
    
    # Now we need the C++ decoder output. Check if glyph_dump exists.
    # For now, we just have ground truth. The C++ dump tool will be built next.
    
    # Summary queries
    c = conn.cursor()
    c.execute("SELECT COUNT(*) FROM glyph_ground_truth WHERE is_compound=0")
    simple = c.fetchone()[0]
    c.execute("SELECT COUNT(*) FROM glyph_ground_truth WHERE is_compound=1")
    compound = c.fetchone()[0]
    c.execute("SELECT AVG(num_points) FROM glyph_ground_truth WHERE is_compound=0 AND num_points > 0")
    avg_pts = c.fetchone()[0] or 0
    c.execute("SELECT AVG(instruction_length) FROM glyph_ground_truth WHERE instruction_length > 0")
    avg_inst = c.fetchone()[0] or 0
    
    print(f"\nGlyph stats:")
    print(f"  Simple: {simple}, Compound: {compound}")
    print(f"  Avg points (simple): {avg_pts:.1f}")
    print(f"  Avg instruction length: {avg_inst:.1f}")
    
    conn.close()
    print(f"\nDatabase written to: {db_path}")

if __name__ == '__main__':
    main()
