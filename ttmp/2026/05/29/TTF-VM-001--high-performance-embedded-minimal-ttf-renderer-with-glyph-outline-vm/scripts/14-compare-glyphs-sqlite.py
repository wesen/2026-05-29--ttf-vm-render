# Run: ./13-glyph-dump > /tmp/glyph_dump.jsonl && python3 ttmp/.../scripts/14-compare-glyphs-sqlite.py /tmp/glyph_dump.jsonl ttmp/.../scripts/glyph_validation.db

#!/usr/bin/env python3
"""14-compare-glyphs-sqlite.py — Compare our decoder output against fonttools ground truth.

Reads the JSONL output from 13-glyph-dump.cpp and compares coordinates/flags
against the ground truth in the SQLite database. Populates glyph_decoded,
coord_diff, and glyph_summary tables.

Usage: python3 14-compare-glyphs-sqlite.py <glyph_dump.jsonl> <validation.db>
"""
import sys, os, json, sqlite3

def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <glyph_dump.jsonl> <validation.db>")
        sys.exit(1)
    
    jsonl_path = sys.argv[1]
    db_path = sys.argv[2]
    font_path_key = '/usr/share/fonts/fonts-go/Go-Regular.ttf'  # matches GT key
    
    conn = sqlite3.connect(db_path)
    c = conn.cursor()
    
    # Verify ground truth exists
    c.execute("SELECT COUNT(*) FROM glyph_ground_truth WHERE font_path=?", (font_path_key,))
    gt_count = c.fetchone()[0]
    if gt_count == 0:
        print("ERROR: No ground truth data found. Run 12-validate-glyphs-sqlite.py first.")
        sys.exit(1)
    print(f"Ground truth: {gt_count} glyphs")
    
    # Load our decoded glyphs
    decoded_rows = []
    coord_diff_rows = []
    summary_rows = []
    
    with open(jsonl_path) as f:
        for line in f:
            d = json.loads(line.strip())
            gid = d['gid']
            
            decoded_rows.append((
                font_path_key, gid,
                d.get('num_contours', 0),
                d.get('num_points', 0),
                json.dumps([]),  # flags — not available from dump yet
                json.dumps(d.get('points', [])),
                d.get('x_min', 0), d.get('y_min', 0),
                d.get('x_max', 0), d.get('y_max', 0),
                d.get('advance', 0), d.get('lsb', 0),
                d.get('compiled_bytecode_size', 0),
                0,  # is_compound — not directly available
                1 if d.get('valid') else 0,
                None if d.get('valid') else str(d.get('error', 'unknown'))
            ))
            
            # Compare against ground truth
            c.execute("""
                SELECT num_points, coordinates, flags, instruction_length, is_compound
                FROM glyph_ground_truth
                WHERE font_path=? AND glyph_id=?
            """, (font_path_key, gid))
            row = c.fetchone()
            if not row:
                continue
            
            gt_npts, gt_coords_json, gt_flags_json, gt_inst_len, gt_compound = row
            gt_coords = json.loads(gt_coords_json) if gt_coords_json else []
            gt_flags = json.loads(gt_flags_json) if gt_flags_json else []
            
            # Extract our points as coordinate pairs
            our_pts = d.get('points', [])
            our_coords = [(p[0], p[1]) for p in our_pts if p[2] != 'Z']
            
            # Compare bounding boxes
            coord_mismatches = 0
            flag_mismatches = 0
            max_coord_error = 0
            total_error = 0
            error_count = 0
            
            # Compare coordinates point-by-point
            n_cmp = min(len(gt_coords), len(our_coords))
            for pi in range(n_cmp):
                gx, gy = gt_coords[pi]
                ox, oy = our_coords[pi]
                dx = abs(gx - ox)
                dy = abs(gy - oy)
                err = max(dx, dy)
                
                if dx > 0 or dy > 0:
                    coord_mismatches += 1
                    max_coord_error = max(max_coord_error, err)
                    total_error += dx + dy
                    error_count += 1
                
                # Flag comparison (only if we have GT flags)
                if pi < len(gt_flags):
                    # Our on-curve detection: M, L, H, V are on-curve; Q is off-curve
                    our_oncurve = our_pts[pi][2] in ('M', 'L', 'H', 'V')
                    gt_oncurve = bool(gt_flags[pi] & 1)
                    if our_oncurve != gt_oncurve:
                        flag_mismatches += 1
            
            avg_error = (total_error / error_count) if error_count > 0 else 0.0
            
            summary_rows.append((
                font_path_key, gid,
                max(len(gt_coords), len(our_coords)),
                coord_mismatches, flag_mismatches,
                max_coord_error, avg_error,
                d.get('compiled_bytecode_size', 0),
                gt_inst_len
            ))
    
    # Batch insert decoded data
    conn.executemany("""
    INSERT OR REPLACE INTO glyph_decoded
    (font_path, glyph_id, num_contours, num_points, flags, coordinates,
     x_min, y_min, x_max, y_max, advance, lsb, bytecode_size,
     is_compound, valid, error)
    VALUES (:fp,:gid,:nc,:np,:fl,:co,:xm,:ym,:xx,:yx,:adv,:lsb,:bc,:ic,:v,:err)
    """, [
        {"fp":r[0],"gid":r[1],"nc":r[2],"np":r[3],"fl":r[4],"co":r[5],
         "xm":r[6],"ym":r[7],"xx":r[8],"yx":r[9],"adv":r[10],"lsb":r[11],
         "bc":r[12],"ic":r[13],"v":r[14],"err":r[15]}
        for r in decoded_rows
    ])
    
    conn.executemany("""
    INSERT OR REPLACE INTO glyph_summary
    (font_path, glyph_id, total_points, coord_mismatches, flag_mismatches,
     max_coord_error, avg_coord_error, bytecode_size, gt_instruction_size)
    VALUES (?,?,?,?,?,?,?,?,?)
    """, summary_rows)
    
    conn.commit()
    
    # Print summary statistics
    c.execute("""
        SELECT COUNT(*) FROM glyph_summary WHERE coord_mismatches = 0
    """)
    perfect = c.fetchone()[0]
    
    c.execute("""
        SELECT COUNT(*) FROM glyph_summary WHERE coord_mismatches > 0
    """)
    mismatched = c.fetchone()[0]
    
    c.execute("""
        SELECT AVG(avg_coord_error) FROM glyph_summary WHERE coord_mismatches > 0
    """)
    avg_err = c.fetchone()[0] or 0
    
    c.execute("""
        SELECT MAX(max_coord_error) FROM glyph_summary
    """)
    max_err = c.fetchone()[0] or 0
    
    c.execute("""
        SELECT glyph_id, total_points, coord_mismatches, max_coord_error, 
               avg_coord_error, bytecode_size
        FROM glyph_summary
        WHERE coord_mismatches > 0
        ORDER BY max_coord_error DESC
        LIMIT 20
    """)
    worst = c.fetchall()
    
    c.execute("""
        SELECT AVG(bytecode_size), MAX(bytecode_size), MIN(bytecode_size)
        FROM glyph_summary
        WHERE bytecode_size > 1
    """)
    bc_stats = c.fetchone()
    
    print(f"\n{'='*60}")
    print(f"VALIDATION REPORT")
    print(f"{'='*60}")
    print(f"Total glyphs:     {len(decoded_rows)}")
    print(f"Perfect match:    {perfect} ({100*perfect/len(decoded_rows):.1f}%)")
    print(f"Mismatches:       {mismatched} ({100*mismatched/len(decoded_rows):.1f}%)")
    print(f"Max coord error:  {max_err}")
    print(f"Avg coord error:  {avg_err:.2f} (among mismatched)")
    print(f"\nBytecode size: avg={bc_stats[0]:.1f} max={bc_stats[1]} min={bc_stats[2]}")
    
    if worst:
        print(f"\nTop {len(worst)} worst mismatches:")
        print(f"  {'GID':>4}  {'Pts':>4}  {'Mism':>5}  {'MaxErr':>7}  {'AvgErr':>7}  {'BC':>4}")
        for row in worst:
            print(f"  {row[0]:>4}  {row[1]:>4}  {row[2]:>5}  {row[3]:>7}  {row[4]:>7.2f}  {row[5]:>4}")
    
    # Bounding box comparison
    c.execute("""
        SELECT COUNT(*) FROM glyph_ground_truth g
        JOIN glyph_decoded d ON g.font_path = d.font_path AND g.glyph_id = d.glyph_id
        WHERE g.x_min != d.x_min OR g.y_min != d.y_min
           OR g.x_max != d.x_max OR g.y_max != d.y_max
    """)
    bbox_mismatch = c.fetchone()[0]
    print(f"\nBounding box mismatches: {bbox_mismatch}")
    
    # Advance width comparison
    c.execute("""
        SELECT COUNT(*) FROM glyph_ground_truth g
        JOIN glyph_decoded d ON g.font_path = d.font_path AND g.glyph_id = d.glyph_id
        WHERE g.advance != d.advance
    """)
    adv_mismatch = c.fetchone()[0]
    print(f"Advance mismatches: {adv_mismatch}")
    
    conn.close()
    print(f"\nDatabase: {db_path}")

if __name__ == '__main__':
    main()
