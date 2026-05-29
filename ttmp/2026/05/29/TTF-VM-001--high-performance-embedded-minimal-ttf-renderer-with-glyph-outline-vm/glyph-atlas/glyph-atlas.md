---
title: Glyph Atlas & VM Disassembly
doc_type: reference
ticket: TTF-VM-001
topics: [ttf-vm, rendering, disassembly]
created: 2026-05-29
---

# TTF-VM Renderer — Glyph Atlas & Comparison

> Font: `Go-Regular.ttf` | Pixel size: 48px | AA: 8× subpixel | Upscale: 8× | Compiled: 666 glyphs

**Display convention**: Black on white (inverted from coverage mask). Left = TTF-VM renderer, Right = stb_truetype reference. Red line = divider.

## Opcode Reference

| Opcode | Value | Operands | Description |
|--------|-------|----------|-------------|
| END | 0x00 | — | Stop execution |
| MOVE_I16 | 0x01 | dx:i16, dy:i16 | Move pen, start contour |
| LINE_I16 | 0x02 | dx:i16, dy:i16 | Line to |
| QUAD_I16 | 0x03 | dcx:i16, dcy:i16, dx:i16, dy:i16 | Quadratic Bézier |
| HLINE_I16 | 0x04 | dx:i16 | Horizontal line |
| VLINE_I16 | 0x05 | dy:i16 | Vertical line |
| MOVE_I8 | 0x06 | dx:i8, dy:i8 | Move pen (compact) |
| LINE_I8 | 0x07 | dx:i8, dy:i8 | Line (compact) |
| QUAD_I8 | 0x08 | dcx:i8, dcy:i8, dx:i8, dy:i8 | Quadratic (compact) |
| HLINE_I8 | 0x09 | dx:i8 | Horizontal line (compact) |
| VLINE_I8 | 0x0A | dy:i8 | Vertical line (compact) |
| CLOSE | 0x0B | — | Close current contour |
| CALL | 0x0C | glyph_id:u16 | Execute sub-glyph (no transform) |
| CALL_XY | 0x0D | glyph_id:u16, dx:i16, dy:i16 | Sub-glyph with offset |
| CALL_MAT | 0x0E | glyph_id:u16, a,b,c,d:i16, dx:i16, dy:i16 | Sub-glyph with 2×2 matrix |

## Pipeline

```
TTF binary → ttf_parse → ttf_cmap → ttf_decode → PathBuffer
  → opt_remove_zero_length → opt_normalize_winding → opt_detect_hv_lines
  → BytecodeWriter → VM bytecode (compact, delta-encoded)
  → GlyphVM::execute → EdgeBuffer → rasterize → CoverageMask → PNG
```

## Font Statistics

| Metric | Value |
|--------|------|
| Total glyphs | 666 |
| Simple glyphs | 513 |
| Compound glyphs | 153 |
| Empty/invalid | 0 |
| Total bytecode | 72617 bytes |
| Avg bytecode | 109 bytes/glyph |
| Max bytecode | 1038 bytes |

## Uppercase Letters

### A (U+0041, glyph 36)

**Left**: TTF-VM | **Right**: stb_truetype

![A comparison](compare/glyph_0041.png)

- **Bounding box**: (19, 0) → (1342, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 19 font units
- **Bytecode**: 56 bytes
- **Rendered**: 33×36 px → 264×288 (upscaled)
- **stb_truetype**: 28×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=19   dy=0      → (19,0)
  3 | LINE_I16     dx=562   dy=1480   → (581,1480)
  8 | HLINE_I16    dx=208             → (789,1480)
 11 | LINE_I16     dx=553   dy=-1480  → (1342,0)
 16 | HLINE_I16    dx=-226            → (1116,0)
 19 | LINE_I16     dx=-154  dy=410    → (962,410)
 24 | HLINE_I16    dx=-594            → (368,410)
 27 | LINE_I16     dx=-154  dy=-410   → (214,0)
 32 | HLINE_I16    dx=-195            → (19,0)
 35 | CLOSE       
 36 | MOVE_I16     dx=409   dy=566    → (428,566)
 41 | HLINE_I16    dx=476             → (904,566)
 44 | LINE_I16     dx=-237  dy=634    → (667,1200)
 49 | LINE_I16     dx=-239  dy=-634   → (428,566)
 54 | CLOSE       
 55 | END         
```

</details>

### B (U+0042, glyph 37)

**Left**: TTF-VM | **Right**: stb_truetype

![B comparison](compare/glyph_0042.png)

- **Bounding box**: (165, 0) → (1231, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 165 font units
- **Bytecode**: 172 bytes
- **Rendered**: 26×36 px → 208×288 (upscaled)
- **stb_truetype**: 22×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=474             → (639,1480)
 11 | QUAD_I16     ctrl=(931,1480) → (1051,1404)
 20 | QUAD_I16     ctrl=(1172,1329) → (1172,1145)
 29 | QUAD_I16     ctrl=(1172,875) → (844,771)
 38 | QUAD_I16     ctrl=(1231,665) → (1231,371)
 47 | QUAD_I16     ctrl=(1231,228) → (1150,131)
 56 | QUAD_I16     ctrl=(1086,53) → (993,26)
 65 | QUAD_I16     ctrl=(900,0) → (691,0)
 74 | HLINE_I16    dx=-526            → (165,0)
 77 | CLOSE       
 78 | MOVE_I16     dx=210   dy=157    → (375,157)
 83 | HLINE_I16    dx=155             → (530,157)
 86 | QUAD_I16     ctrl=(826,157) → (917,200)
 95 | QUAD_I16     ctrl=(1009,244) → (1009,384)
104 | QUAD_I16     ctrl=(1009,536) → (890,616)
113 | QUAD_I16     ctrl=(771,697) → (546,697)
122 | HLINE_I16    dx=-171            → (375,697)
125 | VLINE_I16    dy=-540            → (375,157)
128 | CLOSE       
129 | MOVE_I16     dx=0     dy=673    → (375,830)
134 | HLINE_I16    dx=179             → (554,830)
137 | QUAD_I16     ctrl=(956,830) → (956,1111)
146 | QUAD_I16     ctrl=(956,1235) → (876,1279)
155 | QUAD_I16     ctrl=(796,1323) → (569,1323)
164 | HLINE_I16    dx=-194            → (375,1323)
167 | VLINE_I16    dy=-493            → (375,830)
170 | CLOSE       
171 | END         
```

</details>

### C (U+0043, glyph 38)

**Left**: TTF-VM | **Right**: stb_truetype

![C comparison](compare/glyph_0043.png)

- **Bounding box**: (116, -37) → (1352, 1517) font units
- **Advance**: 1479 font units
- **LSB**: 116 font units
- **Bytecode**: 121 bytes
- **Rendered**: 30×38 px → 240×304 (upscaled)
- **stb_truetype**: 26×32 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1352  dy=76     → (1352,76)
  5 | QUAD_I16     ctrl=(1133,-37) → (863,-37)
 14 | QUAD_I16     ctrl=(497,-37) → (306,161)
 23 | QUAD_I16     ctrl=(116,359) → (116,739)
 32 | QUAD_I16     ctrl=(116,1117) → (310,1317)
 41 | QUAD_I16     ctrl=(504,1517) → (871,1517)
 50 | QUAD_I16     ctrl=(1084,1517) → (1350,1452)
 59 | VLINE_I16    dy=-197            → (1350,1255)
 62 | QUAD_I16     ctrl=(1044,1360) → (864,1360)
 71 | QUAD_I16     ctrl=(609,1360) → (475,1200)
 80 | QUAD_I16     ctrl=(341,1041) → (341,737)
 89 | QUAD_I16     ctrl=(341,446) → (484,286)
 98 | QUAD_I16     ctrl=(627,127) → (888,127)
107 | QUAD_I16     ctrl=(1111,127) → (1352,256)
116 | VLINE_I16    dy=-180            → (1352,76)
119 | CLOSE       
120 | END         
```

</details>

### D (U+0044, glyph 39)

**Left**: TTF-VM | **Right**: stb_truetype

![D comparison](compare/glyph_0044.png)

- **Bounding box**: (165, 0) → (1386, 1480) font units
- **Advance**: 1479 font units
- **LSB**: 165 font units
- **Bytecode**: 103 bytes
- **Rendered**: 30×36 px → 240×288 (upscaled)
- **stb_truetype**: 26×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=474             → (639,1480)
 11 | QUAD_I16     ctrl=(1386,1480) → (1386,775)
 20 | QUAD_I16     ctrl=(1386,406) → (1191,203)
 29 | QUAD_I16     ctrl=(997,0) → (642,0)
 38 | HLINE_I16    dx=-477            → (165,0)
 41 | CLOSE       
 42 | MOVE_I16     dx=210   dy=157    → (375,157)
 47 | HLINE_I16    dx=252             → (627,157)
 50 | QUAD_I16     ctrl=(897,157) → (1029,304)
 59 | QUAD_I16     ctrl=(1161,452) → (1161,755)
 68 | QUAD_I16     ctrl=(1161,1016) → (1035,1165)
 77 | QUAD_I16     ctrl=(958,1256) → (851,1289)
 86 | QUAD_I16     ctrl=(744,1323) → (530,1323)
 95 | HLINE_I16    dx=-155            → (375,1323)
 98 | VLINE_I16    dy=-1166           → (375,157)
101 | CLOSE       
102 | END         
```

</details>

### E (U+0045, glyph 40)

**Left**: TTF-VM | **Right**: stb_truetype

![E comparison](compare/glyph_0045.png)

- **Bounding box**: (190, 0) → (1307, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 190 font units
- **Bytecode**: 43 bytes
- **Rendered**: 28×36 px → 224×288 (upscaled)
- **stb_truetype**: 24×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=190   dy=0      → (190,0)
  5 | VLINE_I16    dy=1480            → (190,1480)
  8 | HLINE_I16    dx=1073            → (1263,1480)
 11 | VLINE_I16    dy=-157            → (1263,1323)
 14 | HLINE_I16    dx=-863            → (400,1323)
 17 | VLINE_I16    dy=-475            → (400,848)
 20 | HLINE_I16    dx=764             → (1164,848)
 23 | VLINE_I16    dy=-155            → (1164,693)
 26 | HLINE_I16    dx=-764            → (400,693)
 29 | VLINE_I16    dy=-536            → (400,157)
 32 | HLINE_I16    dx=907             → (1307,157)
 35 | VLINE_I16    dy=-157            → (1307,0)
 38 | HLINE_I16    dx=-1117           → (190,0)
 41 | CLOSE       
 42 | END         
```

</details>

### F (U+0046, glyph 41)

**Left**: TTF-VM | **Right**: stb_truetype

![F comparison](compare/glyph_0046.png)

- **Bounding box**: (191, 0) → (1196, 1480) font units
- **Advance**: 1251 font units
- **LSB**: 191 font units
- **Bytecode**: 37 bytes
- **Rendered**: 25×36 px → 200×288 (upscaled)
- **stb_truetype**: 22×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=191   dy=0      → (191,0)
  5 | VLINE_I16    dy=1480            → (191,1480)
  8 | HLINE_I16    dx=1005            → (1196,1480)
 11 | VLINE_I16    dy=-157            → (1196,1323)
 14 | HLINE_I16    dx=-795            → (401,1323)
 17 | VLINE_I16    dy=-496            → (401,827)
 20 | HLINE_I16    dx=695             → (1096,827)
 23 | VLINE_I16    dy=-155            → (1096,672)
 26 | HLINE_I16    dx=-695            → (401,672)
 29 | VLINE_I16    dy=-672            → (401,0)
 32 | HLINE_I16    dx=-210            → (191,0)
 35 | CLOSE       
 36 | END         
```

</details>

### G (U+0047, glyph 42)

**Left**: TTF-VM | **Right**: stb_truetype

![G comparison](compare/glyph_0047.png)

- **Bounding box**: (93, -37) → (1405, 1517) font units
- **Advance**: 1593 font units
- **LSB**: 93 font units
- **Bytecode**: 115 bytes
- **Rendered**: 32×38 px → 256×304 (upscaled)
- **stb_truetype**: 28×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1405  dy=688    → (1405,688)
  5 | VLINE_I16    dy=-648            → (1405,40)
  8 | QUAD_I16     ctrl=(1141,-37) → (868,-37)
 17 | QUAD_I16     ctrl=(93,-37) → (93,737)
 26 | QUAD_I16     ctrl=(93,1113) → (294,1315)
 35 | QUAD_I16     ctrl=(495,1517) → (868,1517)
 44 | QUAD_I16     ctrl=(1132,1517) → (1403,1450)
 53 | VLINE_I16    dy=-194            → (1403,1256)
 56 | QUAD_I16     ctrl=(1089,1360) → (868,1360)
 65 | QUAD_I16     ctrl=(318,1360) → (318,740)
 74 | QUAD_I16     ctrl=(318,440) → (469,280)
 83 | QUAD_I16     ctrl=(621,120) → (904,120)
 92 | QUAD_I16     ctrl=(1020,120) → (1196,157)
101 | VLINE_I16    dy=377             → (1196,534)
104 | HLINE_I16    dx=-247            → (949,534)
107 | VLINE_I16    dy=154             → (949,688)
110 | HLINE_I16    dx=456             → (1405,688)
113 | CLOSE       
114 | END         
```

</details>

### H (U+0048, glyph 43)

**Left**: TTF-VM | **Right**: stb_truetype

![H comparison](compare/glyph_0048.png)

- **Bounding box**: (165, 0) → (1313, 1480) font units
- **Advance**: 1479 font units
- **LSB**: 165 font units
- **Bytecode**: 43 bytes
- **Rendered**: 28×36 px → 224×288 (upscaled)
- **stb_truetype**: 24×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=210             → (375,1480)
 11 | VLINE_I16    dy=-624            → (375,856)
 14 | HLINE_I16    dx=729             → (1104,856)
 17 | VLINE_I16    dy=624             → (1104,1480)
 20 | HLINE_I16    dx=209             → (1313,1480)
 23 | VLINE_I16    dy=-1480           → (1313,0)
 26 | HLINE_I16    dx=-209            → (1104,0)
 29 | VLINE_I16    dy=699             → (1104,699)
 32 | HLINE_I16    dx=-729            → (375,699)
 35 | VLINE_I16    dy=-699            → (375,0)
 38 | HLINE_I16    dx=-210            → (165,0)
 41 | CLOSE       
 42 | END         
```

</details>

### I (U+0049, glyph 44)

**Left**: TTF-VM | **Right**: stb_truetype

![I comparison](compare/glyph_0049.png)

- **Bounding box**: (124, 0) → (693, 1480) font units
- **Advance**: 817 font units
- **LSB**: 124 font units
- **Bytecode**: 41 bytes
- **Rendered**: 15×36 px → 120×288 (upscaled)
- **stb_truetype**: 13×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=124  dy=0      → (124,0)
  3 | VLINE_I16    dy=157             → (124,157)
  6 | HLINE_I16    dx=180             → (304,157)
  9 | VLINE_I16    dy=1166            → (304,1323)
 12 | HLINE_I16    dx=-180            → (124,1323)
 15 | VLINE_I16    dy=157             → (124,1480)
 18 | HLINE_I16    dx=569             → (693,1480)
 21 | VLINE_I16    dy=-157            → (693,1323)
 24 | HLINE_I16    dx=-180            → (513,1323)
 27 | VLINE_I16    dy=-1166           → (513,157)
 30 | HLINE_I16    dx=180             → (693,157)
 33 | VLINE_I16    dy=-157            → (693,0)
 36 | HLINE_I16    dx=-569            → (124,0)
 39 | CLOSE       
 40 | END         
```

</details>

### J (U+004A, glyph 45)

**Left**: TTF-VM | **Right**: stb_truetype

![J comparison](compare/glyph_004A.png)

- **Bounding box**: (20, -296) → (811, 1480) font units
- **Advance**: 1015 font units
- **LSB**: 20 font units
- **Bytecode**: 70 bytes
- **Rendered**: 20×43 px → 160×344 (upscaled)
- **stb_truetype**: 17×38 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=20    dy=-232   → (20,-232)
  5 | VLINE_I16    dy=181             → (20,-51)
  8 | QUAD_I16     ctrl=(186,-128) → (335,-128)
 17 | QUAD_I16     ctrl=(494,-128) → (547,-65)
 26 | QUAD_I16     ctrl=(601,-3) → (601,180)
 35 | VLINE_I16    dy=1144            → (601,1324)
 38 | HLINE_I16    dx=-250            → (351,1324)
 41 | VLINE_I16    dy=156             → (351,1480)
 44 | HLINE_I16    dx=460             → (811,1480)
 47 | VLINE_I16    dy=-1293           → (811,187)
 50 | QUAD_I16     ctrl=(811,-296) → (329,-296)
 59 | QUAD_I16     ctrl=(162,-296) → (20,-232)
 68 | CLOSE       
 69 | END         
```

</details>

### K (U+004B, glyph 46)

**Left**: TTF-VM | **Right**: stb_truetype

![K comparison](compare/glyph_004B.png)

- **Bounding box**: (191, 0) → (1317, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 191 font units
- **Bytecode**: 48 bytes
- **Rendered**: 28×36 px → 224×288 (upscaled)
- **stb_truetype**: 24×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=191   dy=0      → (191,0)
  5 | VLINE_I16    dy=1480            → (191,1480)
  8 | HLINE_I16    dx=197             → (388,1480)
 11 | VLINE_I16    dy=-728            → (388,752)
 14 | LINE_I16     dx=615   dy=728    → (1003,1480)
 19 | HLINE_I16    dx=211             → (1214,1480)
 22 | LINE_I16     dx=-596  dy=-706   → (618,774)
 27 | LINE_I16     dx=699   dy=-774   → (1317,0)
 32 | HLINE_I16    dx=-266            → (1051,0)
 35 | LINE_I16     dx=-663  dy=750    → (388,750)
 40 | VLINE_I16    dy=-750            → (388,0)
 43 | HLINE_I16    dx=-197            → (191,0)
 46 | CLOSE       
 47 | END         
```

</details>

### L (U+004C, glyph 47)

**Left**: TTF-VM | **Right**: stb_truetype

![L comparison](compare/glyph_004C.png)

- **Bounding box**: (165, 0) → (1101, 1480) font units
- **Advance**: 1139 font units
- **LSB**: 165 font units
- **Bytecode**: 25 bytes
- **Rendered**: 23×36 px → 184×288 (upscaled)
- **stb_truetype**: 20×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=210             → (375,1480)
 11 | VLINE_I16    dy=-1323           → (375,157)
 14 | HLINE_I16    dx=726             → (1101,157)
 17 | VLINE_I16    dy=-157            → (1101,0)
 20 | HLINE_I16    dx=-936            → (165,0)
 23 | CLOSE       
 24 | END         
```

</details>

### M (U+004D, glyph 48)

**Left**: TTF-VM | **Right**: stb_truetype

![M comparison](compare/glyph_004D.png)

- **Bounding box**: (165, 0) → (1541, 1480) font units
- **Advance**: 1706 font units
- **LSB**: 165 font units
- **Bytecode**: 54 bytes
- **Rendered**: 34×36 px → 272×288 (upscaled)
- **stb_truetype**: 29×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=291             → (456,1480)
 11 | LINE_I16     dx=407   dy=-1145  → (863,335)
 16 | LINE_I16     dx=418   dy=1145   → (1281,1480)
 21 | HLINE_I16    dx=260             → (1541,1480)
 24 | VLINE_I16    dy=-1480           → (1541,0)
 27 | HLINE_I16    dx=-196            → (1345,0)
 30 | VLINE_I16    dy=1203            → (1345,1203)
 33 | LINE_I16     dx=-404  dy=-1104  → (941,99)
 38 | HLINE_I16    dx=-203            → (738,99)
 41 | LINE_I16     dx=-392  dy=1108   → (346,1207)
 46 | VLINE_I16    dy=-1207           → (346,0)
 49 | HLINE_I16    dx=-181            → (165,0)
 52 | CLOSE       
 53 | END         
```

</details>

### N (U+004E, glyph 49)

**Left**: TTF-VM | **Right**: stb_truetype

![N comparison](compare/glyph_004E.png)

- **Bounding box**: (165, 0) → (1313, 1480) font units
- **Advance**: 1479 font units
- **LSB**: 165 font units
- **Bytecode**: 41 bytes
- **Rendered**: 28×36 px → 224×288 (upscaled)
- **stb_truetype**: 24×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=205             → (370,1480)
 11 | LINE_I16     dx=763   dy=-1143  → (1133,337)
 16 | VLINE_I16    dy=1143            → (1133,1480)
 19 | HLINE_I16    dx=180             → (1313,1480)
 22 | VLINE_I16    dy=-1480           → (1313,0)
 25 | HLINE_I16    dx=-206            → (1107,0)
 28 | LINE_I16     dx=-762  dy=1143   → (345,1143)
 33 | VLINE_I16    dy=-1143           → (345,0)
 36 | HLINE_I16    dx=-180            → (165,0)
 39 | CLOSE       
 40 | END         
```

</details>

### O (U+004F, glyph 50)

**Left**: TTF-VM | **Right**: stb_truetype

![O comparison](compare/glyph_004F.png)

- **Bounding box**: (93, -37) → (1501, 1517) font units
- **Advance**: 1593 font units
- **LSB**: 93 font units
- **Bytecode**: 157 bytes
- **Rendered**: 35×38 px → 280×304 (upscaled)
- **stb_truetype**: 30×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=-37    → (787,-37)
  5 | QUAD_I16     ctrl=(474,-37) → (283,176)
 14 | QUAD_I16     ctrl=(93,389) → (93,740)
 23 | QUAD_I16     ctrl=(93,1095) → (284,1306)
 32 | QUAD_I16     ctrl=(476,1517) → (797,1517)
 41 | QUAD_I16     ctrl=(1117,1517) → (1309,1306)
 50 | QUAD_I16     ctrl=(1501,1095) → (1501,743)
 59 | QUAD_I16     ctrl=(1501,383) → (1309,173)
 68 | QUAD_I16     ctrl=(1117,-37) → (787,-37)
 77 | CLOSE       
 78 | MOVE_I16     dx=3     dy=157    → (790,120)
 83 | QUAD_I16     ctrl=(1023,120) → (1149,282)
 92 | QUAD_I16     ctrl=(1276,445) → (1276,743)
101 | QUAD_I16     ctrl=(1276,1034) → (1149,1197)
110 | QUAD_I16     ctrl=(1023,1360) → (797,1360)
119 | QUAD_I16     ctrl=(570,1360) → (444,1197)
128 | QUAD_I16     ctrl=(318,1034) → (318,740)
137 | QUAD_I16     ctrl=(318,450) → (443,285)
146 | QUAD_I16     ctrl=(569,120) → (790,120)
155 | CLOSE       
156 | END         
```

</details>

### P (U+0050, glyph 51)

**Left**: TTF-VM | **Right**: stb_truetype

![P comparison](compare/glyph_0050.png)

- **Bounding box**: (167, 0) → (1278, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 167 font units
- **Bytecode**: 100 bytes
- **Rendered**: 28×36 px → 224×288 (upscaled)
- **stb_truetype**: 23×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=167   dy=0      → (167,0)
  5 | VLINE_I16    dy=1480            → (167,1480)
  8 | HLINE_I16    dx=540             → (707,1480)
 11 | QUAD_I16     ctrl=(935,1480) → (1034,1454)
 20 | QUAD_I16     ctrl=(1134,1428) → (1199,1351)
 29 | QUAD_I16     ctrl=(1278,1255) → (1278,1082)
 38 | QUAD_I16     ctrl=(1278,568) → (645,568)
 47 | HLINE_I16    dx=-268            → (377,568)
 50 | VLINE_I16    dy=-568            → (377,0)
 53 | HLINE_I16    dx=-210            → (167,0)
 56 | CLOSE       
 57 | MOVE_I16     dx=210   dy=727    → (377,727)
 62 | HLINE_I16    dx=259             → (636,727)
 65 | QUAD_I16     ctrl=(1056,727) → (1056,1067)
 74 | QUAD_I16     ctrl=(1056,1220) → (969,1271)
 83 | QUAD_I16     ctrl=(883,1323) → (641,1323)
 92 | HLINE_I16    dx=-264            → (377,1323)
 95 | VLINE_I16    dy=-596            → (377,727)
 98 | CLOSE       
 99 | END         
```

</details>

### Q (U+0051, glyph 52)

**Left**: TTF-VM | **Right**: stb_truetype

![Q comparison](compare/glyph_0051.png)

- **Bounding box**: (93, -296) → (1639, 1517) font units
- **Advance**: 1593 font units
- **LSB**: 93 font units
- **Bytecode**: 180 bytes
- **Rendered**: 38×44 px → 304×352 (upscaled)
- **stb_truetype**: 33×38 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1639  dy=-129   → (1639,-129)
  5 | LINE_I16     dx=-133  dy=-167   → (1506,-296)
 10 | QUAD_I16     ctrl=(1157,-182) → (922,-27)
 19 | QUAD_I16     ctrl=(823,-38) → (769,-38)
 28 | QUAD_I16     ctrl=(471,-38) → (282,179)
 37 | QUAD_I16     ctrl=(93,397) → (93,740)
 46 | QUAD_I16     ctrl=(93,1093) → (284,1305)
 55 | QUAD_I16     ctrl=(475,1517) → (793,1517)
 64 | QUAD_I16     ctrl=(1117,1517) → (1309,1305)
 73 | QUAD_I16     ctrl=(1502,1094) → (1502,738)
 82 | QUAD_I16     ctrl=(1502,230) → (1114,30)
 91 | QUAD_I16     ctrl=(1361,-81) → (1639,-129)
100 | CLOSE       
101 | MOVE_I16     dx=-363  dy=860    → (1276,731)
106 | QUAD_I16     ctrl=(1276,1032) → (1150,1196)
115 | QUAD_I16     ctrl=(1024,1360) → (792,1360)
124 | QUAD_I16     ctrl=(570,1360) → (444,1195)
133 | QUAD_I16     ctrl=(318,1031) → (318,740)
142 | QUAD_I16     ctrl=(318,449) → (444,284)
151 | QUAD_I16     ctrl=(570,120) → (792,120)
160 | QUAD_I16     ctrl=(1019,120) → (1147,282)
169 | QUAD_I16     ctrl=(1276,444) → (1276,731)
178 | CLOSE       
179 | END         
```

</details>

### R (U+0052, glyph 53)

**Left**: TTF-VM | **Right**: stb_truetype

![R comparison](compare/glyph_0052.png)

- **Bounding box**: (165, 0) → (1434, 1480) font units
- **Advance**: 1479 font units
- **LSB**: 165 font units
- **Bytecode**: 104 bytes
- **Rendered**: 31×36 px → 248×288 (upscaled)
- **stb_truetype**: 27×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=165   dy=0      → (165,0)
  5 | VLINE_I16    dy=1480            → (165,1480)
  8 | HLINE_I16    dx=618             → (783,1480)
 11 | QUAD_I16     ctrl=(1239,1480) → (1239,1113)
 20 | QUAD_I16     ctrl=(1239,817) → (940,693)
 29 | LINE_I16     dx=494   dy=-693   → (1434,0)
 34 | HLINE_I16    dx=-258            → (1176,0)
 37 | LINE_I16     dx=-421  dy=626    → (755,626)
 42 | HLINE_I16    dx=-380            → (375,626)
 45 | VLINE_I16    dy=-626            → (375,0)
 48 | HLINE_I16    dx=-210            → (165,0)
 51 | CLOSE       
 52 | MOVE_I16     dx=210   dy=783    → (375,783)
 57 | HLINE_I16    dx=235             → (610,783)
 60 | QUAD_I16     ctrl=(824,783) → (923,857)
 69 | QUAD_I16     ctrl=(1023,931) → (1023,1092)
 78 | QUAD_I16     ctrl=(1023,1216) → (942,1269)
 87 | QUAD_I16     ctrl=(862,1323) → (675,1323)
 96 | HLINE_I16    dx=-300            → (375,1323)
 99 | VLINE_I16    dy=-540            → (375,783)
102 | CLOSE       
103 | END         
```

</details>

### S (U+0053, glyph 54)

**Left**: TTF-VM | **Right**: stb_truetype

![S comparison](compare/glyph_0053.png)

- **Bounding box**: (120, -37) → (1243, 1517) font units
- **Advance**: 1366 font units
- **LSB**: 120 font units
- **Bytecode**: 165 bytes
- **Rendered**: 28×38 px → 224×304 (upscaled)
- **stb_truetype**: 24×32 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=120  dy=52     → (120,52)
  3 | VLINE_I16    dy=208             → (120,260)
  6 | QUAD_I16     ctrl=(405,120) → (710,120)
 15 | QUAD_I16     ctrl=(1027,120) → (1027,359)
 24 | QUAD_I16     ctrl=(1027,465) → (965,520)
 33 | QUAD_I16     ctrl=(904,576) → (716,637)
 42 | LINE_I16     dx=-201  dy=66     → (515,703)
 47 | QUAD_I16     ctrl=(128,831) → (128,1115)
 56 | QUAD_I16     ctrl=(128,1517) → (668,1517)
 65 | QUAD_I16     ctrl=(912,1517) → (1151,1454)
 74 | VLINE_I16    dy=-193            → (1151,1261)
 77 | QUAD_I16     ctrl=(903,1360) → (655,1360)
 86 | QUAD_I16     ctrl=(331,1360) → (331,1140)
 95 | QUAD_I16     ctrl=(331,1051) → (391,998)
104 | QUAD_I16     ctrl=(452,945) → (614,891)
113 | LINE_I16     dx=206   dy=-67    → (820,824)
118 | QUAD_I16     ctrl=(1053,748) → (1148,650)
127 | QUAD_I16     ctrl=(1243,553) → (1243,390)
136 | QUAD_I16     ctrl=(1243,192) → (1097,77)
145 | QUAD_I16     ctrl=(952,-37) → (703,-37)
154 | QUAD_I16     ctrl=(434,-37) → (120,52)
163 | CLOSE       
164 | END         
```

</details>

### T (U+0054, glyph 55)

**Left**: TTF-VM | **Right**: stb_truetype

![T comparison](compare/glyph_0054.png)

- **Bounding box**: (20, 0) → (1230, 1480) font units
- **Advance**: 1251 font units
- **LSB**: 20 font units
- **Bytecode**: 31 bytes
- **Rendered**: 30×36 px → 240×288 (upscaled)
- **stb_truetype**: 25×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=520   dy=0      → (520,0)
  5 | VLINE_I16    dy=1323            → (520,1323)
  8 | HLINE_I16    dx=-500            → (20,1323)
 11 | VLINE_I16    dy=157             → (20,1480)
 14 | HLINE_I16    dx=1210            → (1230,1480)
 17 | VLINE_I16    dy=-157            → (1230,1323)
 20 | HLINE_I16    dx=-500            → (730,1323)
 23 | VLINE_I16    dy=-1323           → (730,0)
 26 | HLINE_I16    dx=-210            → (520,0)
 29 | CLOSE       
 30 | END         
```

</details>

### U (U+0055, glyph 56)

**Left**: TTF-VM | **Right**: stb_truetype

![U comparison](compare/glyph_0055.png)

- **Bounding box**: (166, -37) → (1312, 1480) font units
- **Advance**: 1479 font units
- **LSB**: 166 font units
- **Bytecode**: 111 bytes
- **Rendered**: 28×37 px → 224×296 (upscaled)
- **stb_truetype**: 24×32 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=166   dy=1480   → (166,1480)
  5 | HLINE_I16    dx=210             → (376,1480)
  8 | VLINE_I16    dy=-934            → (376,546)
 11 | QUAD_I16     ctrl=(376,388) → (401,314)
 20 | QUAD_I8      ctrl=(427,241) → (499,190)
 25 | QUAD_I16     ctrl=(597,120) → (767,120)
 34 | QUAD_I16     ctrl=(967,120) → (1047,213)
 43 | QUAD_I16     ctrl=(1128,307) → (1128,539)
 52 | VLINE_I16    dy=941             → (1128,1480)
 55 | HLINE_I16    dx=184             → (1312,1480)
 58 | VLINE_I16    dy=-938            → (1312,542)
 61 | QUAD_I16     ctrl=(1312,344) → (1273,242)
 70 | QUAD_I16     ctrl=(1234,140) → (1129,64)
 79 | QUAD_I16     ctrl=(989,-37) → (755,-37)
 88 | QUAD_I16     ctrl=(448,-37) → (307,103)
 97 | QUAD_I16     ctrl=(166,243) → (166,548)
106 | VLINE_I16    dy=932             → (166,1480)
109 | CLOSE       
110 | END         
```

</details>

### V (U+0056, glyph 57)

**Left**: TTF-VM | **Right**: stb_truetype

![V comparison](compare/glyph_0056.png)

- **Bounding box**: (36, 0) → (1355, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 36 font units
- **Bytecode**: 36 bytes
- **Rendered**: 32×36 px → 256×288 (upscaled)
- **stb_truetype**: 28×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=607   dy=0      → (607,0)
  5 | LINE_I16     dx=-571  dy=1480   → (36,1480)
 10 | HLINE_I16    dx=216             → (252,1480)
 13 | LINE_I16     dx=472   dy=-1215  → (724,265)
 18 | LINE_I16     dx=452   dy=1215   → (1176,1480)
 23 | HLINE_I16    dx=179             → (1355,1480)
 26 | LINE_I16     dx=-550  dy=-1480  → (805,0)
 31 | HLINE_I16    dx=-198            → (607,0)
 34 | CLOSE       
 35 | END         
```

</details>

### W (U+0057, glyph 58)

**Left**: TTF-VM | **Right**: stb_truetype

![W comparison](compare/glyph_0057.png)

- **Bounding box**: (25, 0) → (1908, 1480) font units
- **Advance**: 1933 font units
- **LSB**: 25 font units
- **Bytecode**: 62 bytes
- **Rendered**: 46×36 px → 368×288 (upscaled)
- **stb_truetype**: 39×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=406   dy=0      → (406,0)
  5 | LINE_I16     dx=-381  dy=1480   → (25,1480)
 10 | HLINE_I16    dx=202             → (227,1480)
 13 | LINE_I16     dx=303   dy=-1169  → (530,311)
 18 | LINE_I16     dx=347   dy=1169   → (877,1480)
 23 | HLINE_I16    dx=202             → (1079,1480)
 26 | LINE_I16     dx=333   dy=-1158  → (1412,322)
 31 | LINE_I16     dx=325   dy=1158   → (1737,1480)
 36 | HLINE_I16    dx=171             → (1908,1480)
 39 | LINE_I16     dx=-416  dy=-1480  → (1492,0)
 44 | HLINE_I16    dx=-208            → (1284,0)
 47 | LINE_I16     dx=-329  dy=1141   → (955,1141)
 52 | LINE_I16     dx=-341  dy=-1141  → (614,0)
 57 | HLINE_I16    dx=-208            → (406,0)
 60 | CLOSE       
 61 | END         
```

</details>

### X (U+0058, glyph 59)

**Left**: TTF-VM | **Right**: stb_truetype

![X comparison](compare/glyph_0058.png)

- **Bounding box**: (28, 0) → (1338, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 28 font units
- **Bytecode**: 57 bytes
- **Rendered**: 32×36 px → 256×288 (upscaled)
- **stb_truetype**: 28×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=28   dy=0      → (28,0)
  3 | LINE_I16     dx=545   dy=735    → (573,735)
  8 | LINE_I16     dx=-521  dy=745    → (52,1480)
 13 | HLINE_I16    dx=248             → (300,1480)
 16 | LINE_I16     dx=401   dy=-575   → (701,905)
 21 | LINE_I16     dx=427   dy=575    → (1128,1480)
 26 | HLINE_I16    dx=199             → (1327,1480)
 29 | LINE_I16     dx=-529  dy=-710   → (798,770)
 34 | LINE_I16     dx=540   dy=-770   → (1338,0)
 39 | HLINE_I16    dx=-248            → (1090,0)
 42 | LINE_I16     dx=-420  dy=598    → (670,598)
 47 | LINE_I16     dx=-444  dy=-598   → (226,0)
 52 | HLINE_I16    dx=-198            → (28,0)
 55 | CLOSE       
 56 | END         
```

</details>

### Y (U+0059, glyph 60)

**Left**: TTF-VM | **Right**: stb_truetype

![Y comparison](compare/glyph_0059.png)

- **Bounding box**: (30, 0) → (1337, 1480) font units
- **Advance**: 1366 font units
- **LSB**: 30 font units
- **Bytecode**: 42 bytes
- **Rendered**: 32×36 px → 256×288 (upscaled)
- **stb_truetype**: 28×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=561   dy=0      → (561,0)
  5 | VLINE_I16    dy=617             → (561,617)
  8 | LINE_I16     dx=-531  dy=863    → (30,1480)
 13 | HLINE_I16    dx=240             → (270,1480)
 16 | LINE_I16     dx=421   dy=-685   → (691,795)
 21 | LINE_I16     dx=451   dy=685    → (1142,1480)
 26 | HLINE_I16    dx=195             → (1337,1480)
 29 | LINE_I16     dx=-566  dy=-858   → (771,622)
 34 | VLINE_I16    dy=-622            → (771,0)
 37 | HLINE_I16    dx=-210            → (561,0)
 40 | CLOSE       
 41 | END         
```

</details>

### Z (U+005A, glyph 61)

**Left**: TTF-VM | **Right**: stb_truetype

![Z comparison](compare/glyph_005A.png)

- **Bounding box**: (101, 0) → (1148, 1480) font units
- **Advance**: 1251 font units
- **LSB**: 101 font units
- **Bytecode**: 39 bytes
- **Rendered**: 26×36 px → 208×288 (upscaled)
- **stb_truetype**: 22×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=101  dy=0      → (101,0)
  3 | VLINE_I16    dy=169             → (101,169)
  6 | LINE_I16     dx=795   dy=1154   → (896,1323)
 11 | HLINE_I16    dx=-746            → (150,1323)
 14 | VLINE_I16    dy=157             → (150,1480)
 17 | HLINE_I16    dx=998             → (1148,1480)
 20 | VLINE_I16    dy=-157            → (1148,1323)
 23 | LINE_I16     dx=-795  dy=-1154  → (353,169)
 28 | HLINE_I16    dx=795             → (1148,169)
 31 | VLINE_I16    dy=-169            → (1148,0)
 34 | HLINE_I16    dx=-1047           → (101,0)
 37 | CLOSE       
 38 | END         
```

</details>

## Lowercase Letters

### a (U+0061, glyph 68)

**Left**: TTF-VM | **Right**: stb_truetype

![a comparison](compare/glyph_0061.png)

- **Bounding box**: (95, -25) → (1098, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 95 font units
- **Bytecode**: 171 bytes
- **Rendered**: 25×28 px → 200×224 (upscaled)
- **stb_truetype**: 22×24 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=774   dy=138    → (774,138)
  5 | QUAD_I16     ctrl=(596,-25) → (416,-25)
 14 | QUAD_I16     ctrl=(273,-25) → (184,58)
 23 | QUAD_I16     ctrl=(95,141) → (95,274)
 32 | QUAD_I16     ctrl=(95,642) → (699,642)
 41 | HLINE_I8     dx=46              → (745,642)
 43 | VLINE_I16    dy=131             → (745,773)
 46 | QUAD_I16     ctrl=(745,962) → (538,962)
 55 | QUAD_I16     ctrl=(369,962) → (189,866)
 64 | VLINE_I16    dy=163             → (189,1029)
 67 | QUAD_I16     ctrl=(388,1110) → (572,1110)
 76 | QUAD_I16     ctrl=(766,1110) → (854,1029)
 85 | QUAD_I16     ctrl=(942,949) → (942,773)
 94 | VLINE_I16    dy=-492            → (942,281)
 97 | QUAD_I16     ctrl=(942,112) → (1046,112)
106 | QUAD_I8      ctrl=(1059,112) → (1084,116)
111 | LINE_I8      dx=14   dy=-109   → (1098,7)
114 | QUAD_I16     ctrl=(1030,-25) → (949,-25)
123 | QUAD_I16     ctrl=(812,-25) → (774,138)
132 | CLOSE       
133 | MOVE_I8      dx=-29  dy=107    → (745,245)
136 | VLINE_I16    dy=281             → (745,526)
139 | LINE_I8      dx=-65  dy=2      → (680,528)
142 | QUAD_I16     ctrl=(299,528) → (299,308)
151 | QUAD_I16     ctrl=(299,136) → (482,136)
160 | QUAD_I16     ctrl=(611,136) → (745,245)
169 | CLOSE       
170 | END         
```

</details>

### b (U+0062, glyph 69)

**Left**: TTF-VM | **Right**: stb_truetype

![b comparison](compare/glyph_0062.png)

- **Bounding box**: (154, -25) → (1052, 1579) font units
- **Advance**: 1139 font units
- **LSB**: 154 font units
- **Bytecode**: 129 bytes
- **Rendered**: 23×39 px → 184×312 (upscaled)
- **stb_truetype**: 19×34 px (offset 3,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=351   dy=703    → (351,703)
  5 | VLINE_I16    dy=-554            → (351,149)
  8 | QUAD_I16     ctrl=(487,123) → (556,123)
 17 | QUAD_I16     ctrl=(839,123) → (839,556)
 26 | QUAD_I16     ctrl=(839,733) → (783,835)
 35 | QUAD_I16     ctrl=(728,938) → (632,938)
 44 | QUAD_I16     ctrl=(503,938) → (351,703)
 53 | CLOSE       
 54 | MOVE_I16     dx=0     dy=179    → (351,882)
 59 | QUAD_I16     ctrl=(469,1110) → (675,1110)
 68 | QUAD_I16     ctrl=(845,1110) → (948,963)
 77 | QUAD_I16     ctrl=(1052,816) → (1052,574)
 86 | QUAD_I16     ctrl=(1052,287) → (918,131)
 95 | QUAD_I16     ctrl=(785,-25) → (540,-25)
104 | QUAD_I16     ctrl=(445,-25) → (351,0)
113 | LINE_I16     dx=-197  dy=-12    → (154,-12)
118 | VLINE_I16    dy=1591            → (154,1579)
121 | HLINE_I16    dx=197             → (351,1579)
124 | VLINE_I16    dy=-697            → (351,882)
127 | CLOSE       
128 | END         
```

</details>

### c (U+0063, glyph 70)

**Left**: TTF-VM | **Right**: stb_truetype

![c comparison](compare/glyph_0063.png)

- **Bounding box**: (86, -25) → (926, 1110) font units
- **Advance**: 1024 font units
- **LSB**: 86 font units
- **Bytecode**: 112 bytes
- **Rendered**: 21×28 px → 168×224 (upscaled)
- **stb_truetype**: 18×24 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=926   dy=33     → (926,33)
  5 | QUAD_I16     ctrl=(754,-25) → (578,-25)
 14 | QUAD_I16     ctrl=(360,-25) → (223,132)
 23 | QUAD_I16     ctrl=(86,290) → (86,541)
 32 | QUAD_I16     ctrl=(86,809) → (225,959)
 41 | QUAD_I16     ctrl=(365,1110) → (613,1110)
 50 | QUAD_I16     ctrl=(745,1110) → (914,1074)
 59 | VLINE_I16    dy=-164            → (914,910)
 62 | QUAD_I16     ctrl=(754,959) → (654,959)
 71 | QUAD_I16     ctrl=(303,959) → (303,541)
 80 | QUAD_I16     ctrl=(303,347) → (394,240)
 89 | QUAD_I16     ctrl=(485,134) → (645,134)
 98 | QUAD_I16     ctrl=(769,134) → (926,203)
107 | VLINE_I16    dy=-170            → (926,33)
110 | CLOSE       
111 | END         
```

</details>

### d (U+0064, glyph 71)

**Left**: TTF-VM | **Right**: stb_truetype

![d comparison](compare/glyph_0064.png)

- **Bounding box**: (86, -25) → (984, 1579) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 130 bytes
- **Rendered**: 23×39 px → 184×312 (upscaled)
- **stb_truetype**: 19×34 px (offset 1,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=382    → (787,382)
  5 | VLINE_I16    dy=555             → (787,937)
  8 | QUAD_I16     ctrl=(651,962) → (583,962)
 17 | QUAD_I16     ctrl=(299,962) → (299,529)
 26 | QUAD_I16     ctrl=(299,353) → (354,250)
 35 | QUAD_I16     ctrl=(410,148) → (506,148)
 44 | QUAD_I16     ctrl=(635,148) → (787,382)
 53 | CLOSE       
 54 | MOVE_I16     dx=0     dy=-179   → (787,203)
 59 | QUAD_I16     ctrl=(669,-25) → (463,-25)
 68 | QUAD_I16     ctrl=(293,-25) → (189,122)
 77 | QUAD_I16     ctrl=(86,270) → (86,512)
 86 | QUAD_I16     ctrl=(86,798) → (219,954)
 95 | QUAD_I16     ctrl=(353,1110) → (598,1110)
104 | QUAD_I16     ctrl=(693,1110) → (787,1086)
113 | VLINE_I16    dy=493             → (787,1579)
116 | HLINE_I16    dx=197             → (984,1579)
119 | VLINE_I16    dy=-1579           → (984,0)
122 | HLINE_I16    dx=-197            → (787,0)
125 | VLINE_I16    dy=203             → (787,203)
128 | CLOSE       
129 | END         
```

</details>

### e (U+0065, glyph 72)

**Left**: TTF-VM | **Right**: stb_truetype

![e comparison](compare/glyph_0065.png)

- **Bounding box**: (86, -25) → (1019, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 115 bytes
- **Rendered**: 23×28 px → 184×224 (upscaled)
- **stb_truetype**: 20×24 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=818   dy=660    → (818,660)
  5 | QUAD_I16     ctrl=(818,963) → (573,963)
 14 | QUAD_I16     ctrl=(320,963) → (296,660)
 23 | HLINE_I16    dx=522             → (818,660)
 26 | CLOSE       
 27 | MOVE_I16     dx=195   dy=-469   → (1013,191)
 32 | VLINE_I16    dy=-156            → (1013,35)
 35 | QUAD_I16     ctrl=(819,-25) → (636,-25)
 44 | QUAD_I16     ctrl=(385,-25) → (235,133)
 53 | QUAD_I16     ctrl=(86,291) → (86,556)
 62 | QUAD_I16     ctrl=(86,810) → (218,960)
 71 | QUAD_I16     ctrl=(351,1110) → (576,1110)
 80 | QUAD_I16     ctrl=(1019,1110) → (1019,573)
 89 | LINE_I8      dx=-1   dy=-61    → (1018,512)
 92 | HLINE_I16    dx=-725            → (293,512)
 95 | QUAD_I16     ctrl=(321,125) → (682,125)
104 | QUAD_I16     ctrl=(838,125) → (1013,191)
113 | CLOSE       
114 | END         
```

</details>

### f (U+0066, glyph 73)

**Left**: TTF-VM | **Right**: stb_truetype

![f comparison](compare/glyph_0066.png)

- **Bounding box**: (31, 0) → (630, 1604) font units
- **Advance**: 569 font units
- **LSB**: 31 font units
- **Bytecode**: 80 bytes
- **Rendered**: 16×39 px → 128×312 (upscaled)
- **stb_truetype**: 13×33 px (offset 0,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=175   dy=0      → (175,0)
  5 | VLINE_I16    dy=938             → (175,938)
  8 | HLINE_I16    dx=-144            → (31,938)
 11 | VLINE_I16    dy=148             → (31,1086)
 14 | HLINE_I16    dx=144             → (175,1086)
 17 | VLINE_I16    dy=130             → (175,1216)
 20 | QUAD_I16     ctrl=(175,1604) → (486,1604)
 29 | QUAD_I16     ctrl=(549,1604) → (630,1578)
 38 | VLINE_I16    dy=-157            → (630,1421)
 41 | QUAD_I8      ctrl=(557,1456) → (505,1456)
 46 | QUAD_I8      ctrl=(431,1456) → (402,1407)
 51 | QUAD_I16     ctrl=(373,1359) → (373,1237)
 60 | VLINE_I16    dy=-151            → (373,1086)
 63 | HLINE_I16    dx=225             → (598,1086)
 66 | VLINE_I16    dy=-148            → (598,938)
 69 | HLINE_I16    dx=-225            → (373,938)
 72 | VLINE_I16    dy=-938            → (373,0)
 75 | HLINE_I16    dx=-198            → (175,0)
 78 | CLOSE       
 79 | END         
```

</details>

### g (U+0067, glyph 74)

**Left**: TTF-VM | **Right**: stb_truetype

![g comparison](compare/glyph_0067.png)

- **Bounding box**: (93, -420) → (991, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 93 font units
- **Bytecode**: 181 bytes
- **Rendered**: 23×37 px → 184×296 (upscaled)
- **stb_truetype**: 20×32 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=794   dy=432    → (794,432)
  5 | VLINE_I16    dy=505             → (794,937)
  8 | QUAD_I16     ctrl=(658,962) → (591,962)
 17 | QUAD_I16     ctrl=(306,962) → (306,574)
 26 | QUAD_I16     ctrl=(306,401) → (362,299)
 35 | QUAD_I16     ctrl=(418,197) → (513,197)
 44 | QUAD_I16     ctrl=(642,197) → (794,432)
 53 | CLOSE       
 54 | MOVE_I16     dx=0     dy=-179   → (794,253)
 59 | QUAD_I16     ctrl=(677,25) → (470,25)
 68 | QUAD_I16     ctrl=(302,25) → (197,170)
 77 | QUAD_I16     ctrl=(93,316) → (93,550)
 86 | QUAD_I16     ctrl=(93,817) → (226,963)
 95 | QUAD_I16     ctrl=(360,1110) → (603,1110)
104 | QUAD_I16     ctrl=(700,1110) → (794,1086)
113 | HLINE_I16    dx=197             → (991,1086)
116 | VLINE_I16    dy=-790            → (991,296)
119 | QUAD_I16     ctrl=(991,40) → (964,-82)
128 | QUAD_I16     ctrl=(938,-204) → (866,-282)
137 | QUAD_I16     ctrl=(737,-420) → (465,-420)
146 | QUAD_I16     ctrl=(275,-420) → (100,-361)
155 | VLINE_I16    dy=171             → (100,-190)
158 | QUAD_I16     ctrl=(309,-271) → (462,-271)
167 | QUAD_I16     ctrl=(794,-271) → (794,82)
176 | VLINE_I16    dy=171             → (794,253)
179 | CLOSE       
180 | END         
```

</details>

### h (U+0068, glyph 75)

**Left**: TTF-VM | **Right**: stb_truetype

![h comparison](compare/glyph_0068.png)

- **Bounding box**: (154, 0) → (997, 1579) font units
- **Advance**: 1139 font units
- **LSB**: 154 font units
- **Bytecode**: 72 bytes
- **Rendered**: 21×39 px → 168×312 (upscaled)
- **stb_truetype**: 18×33 px (offset 3,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1579            → (154,1579)
  8 | HLINE_I16    dx=197             → (351,1579)
 11 | VLINE_I16    dy=-697            → (351,882)
 14 | QUAD_I16     ctrl=(508,1110) → (718,1110)
 23 | QUAD_I16     ctrl=(997,1110) → (997,780)
 32 | VLINE_I16    dy=-780            → (997,0)
 35 | HLINE_I16    dx=-198            → (799,0)
 38 | VLINE_I16    dy=716             → (799,716)
 41 | QUAD_I16     ctrl=(799,847) → (771,894)
 50 | QUAD_I8      ctrl=(744,941) → (668,941)
 55 | QUAD_I16     ctrl=(501,941) → (351,703)
 64 | VLINE_I16    dy=-703            → (351,0)
 67 | HLINE_I16    dx=-197            → (154,0)
 70 | CLOSE       
 71 | END         
```

</details>

### i (U+0069, glyph 76)

**Left**: TTF-VM | **Right**: stb_truetype

![i comparison](compare/glyph_0069.png)

- **Bounding box**: (144, 0) → (361, 1500) font units
- **Advance**: 505 font units
- **LSB**: 144 font units
- **Bytecode**: 37 bytes
- **Rendered**: 7×37 px → 56×296 (upscaled)
- **stb_truetype**: 6×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1086            → (154,1086)
  8 | HLINE_I16    dx=197             → (351,1086)
 11 | VLINE_I16    dy=-1086           → (351,0)
 14 | HLINE_I16    dx=-197            → (154,0)
 17 | CLOSE       
 18 | MOVE_I16     dx=-10   dy=1283   → (144,1283)
 23 | LINE_I8      dx=0    dy=0      → (144,1283)
 26 | HLINE_I16    dx=217             → (361,1283)
 29 | VLINE_I16    dy=217             → (361,1500)
 32 | HLINE_I16    dx=-217            → (144,1500)
 35 | CLOSE       
 36 | END         
```

</details>

### j (U+006A, glyph 77)

**Left**: TTF-VM | **Right**: stb_truetype

![j comparison](compare/glyph_006A.png)

- **Bounding box**: (-84, -419) → (387, 1500) font units
- **Advance**: 519 font units
- **LSB**: -84 font units
- **Bytecode**: 74 bytes
- **Rendered**: 13×46 px → 104×368 (upscaled)
- **stb_truetype**: 10×40 px (offset -2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=-84   dy=-397   → (-84,-397)
  5 | VLINE_I16    dy=144             → (-84,-253)
  8 | QUAD_I8      ctrl=(-31,-271) → (40,-271)
 13 | QUAD_I8      ctrl=(125,-271) → (152,-218)
 18 | QUAD_I16     ctrl=(179,-166) → (179,0)
 27 | VLINE_I16    dy=1086            → (179,1086)
 30 | HLINE_I16    dx=198             → (377,1086)
 33 | VLINE_I16    dy=-1086           → (377,0)
 36 | QUAD_I16     ctrl=(377,-419) → (57,-419)
 45 | QUAD_I16     ctrl=(-34,-419) → (-84,-397)
 54 | CLOSE       
 55 | MOVE_I16     dx=253   dy=1680   → (169,1283)
 60 | LINE_I8      dx=0    dy=0      → (169,1283)
 63 | HLINE_I16    dx=218             → (387,1283)
 66 | VLINE_I16    dy=217             → (387,1500)
 69 | HLINE_I16    dx=-218            → (169,1500)
 72 | CLOSE       
 73 | END         
```

</details>

### k (U+006B, glyph 78)

**Left**: TTF-VM | **Right**: stb_truetype

![k comparison](compare/glyph_006B.png)

- **Bounding box**: (154, 0) → (1006, 1579) font units
- **Advance**: 1024 font units
- **LSB**: 154 font units
- **Bytecode**: 48 bytes
- **Rendered**: 21×39 px → 168×312 (upscaled)
- **stb_truetype**: 18×33 px (offset 3,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1579            → (154,1579)
  8 | HLINE_I16    dx=197             → (351,1579)
 11 | VLINE_I16    dy=-1020           → (351,559)
 14 | LINE_I16     dx=364   dy=527    → (715,1086)
 19 | HLINE_I16    dx=188             → (903,1086)
 22 | LINE_I16     dx=-347  dy=-513   → (556,573)
 27 | LINE_I16     dx=450   dy=-573   → (1006,0)
 32 | HLINE_I16    dx=-240            → (766,0)
 35 | LINE_I16     dx=-415  dy=557    → (351,557)
 40 | VLINE_I16    dy=-557            → (351,0)
 43 | HLINE_I16    dx=-197            → (154,0)
 46 | CLOSE       
 47 | END         
```

</details>

### l (U+006C, glyph 79)

**Left**: TTF-VM | **Right**: stb_truetype

![l comparison](compare/glyph_006C.png)

- **Bounding box**: (154, -25) → (523, 1579) font units
- **Advance**: 548 font units
- **LSB**: 154 font units
- **Bytecode**: 68 bytes
- **Rendered**: 10×39 px → 80×312 (upscaled)
- **stb_truetype**: 8×34 px (offset 3,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=351   dy=336    → (351,336)
  5 | QUAD_I8      ctrl=(351,279) → (361,238)
 10 | QUAD_I8      ctrl=(371,198) → (393,172)
 15 | QUAD_I8      ctrl=(416,147) → (448,135)
 20 | QUAD_I8      ctrl=(481,123) → (523,124)
 25 | VLINE_I16    dy=-143            → (523,-19)
 28 | QUAD_I8      ctrl=(501,-25) → (463,-25)
 33 | QUAD_I8      ctrl=(398,-25) → (339,-3)
 38 | QUAD_I8      ctrl=(281,19) → (239,60)
 43 | QUAD_I8      ctrl=(198,102) → (176,162)
 48 | QUAD_I16     ctrl=(154,223) → (154,300)
 57 | VLINE_I16    dy=1279            → (154,1579)
 60 | HLINE_I16    dx=197             → (351,1579)
 63 | VLINE_I16    dy=-1243           → (351,336)
 66 | CLOSE       
 67 | END         
```

</details>

### m (U+006D, glyph 80)

**Left**: TTF-VM | **Right**: stb_truetype

![m comparison](compare/glyph_006D.png)

- **Bounding box**: (154, 0) → (1564, 1110) font units
- **Advance**: 1706 font units
- **LSB**: 154 font units
- **Bytecode**: 132 bytes
- **Rendered**: 35×28 px → 280×224 (upscaled)
- **stb_truetype**: 29×23 px (offset 3,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1086            → (154,1086)
  8 | HLINE_I16    dx=197             → (351,1086)
 11 | VLINE_I16    dy=-204            → (351,882)
 14 | QUAD_I16     ctrl=(442,1021) → (504,1065)
 23 | QUAD_I16     ctrl=(566,1110) → (666,1110)
 32 | QUAD_I16     ctrl=(881,1110) → (958,882)
 41 | QUAD_I16     ctrl=(1049,1021) → (1110,1065)
 50 | QUAD_I16     ctrl=(1172,1110) → (1272,1110)
 59 | QUAD_I16     ctrl=(1564,1110) → (1564,790)
 68 | VLINE_I16    dy=-790            → (1564,0)
 71 | HLINE_I16    dx=-197            → (1367,0)
 74 | LINE_I16     dx=-1    dy=759    → (1366,759)
 79 | QUAD_I16     ctrl=(1366,946) → (1218,946)
 88 | QUAD_I16     ctrl=(1090,946) → (958,728)
 97 | VLINE_I16    dy=-728            → (958,0)
100 | HLINE_I16    dx=-198            → (760,0)
103 | VLINE_I16    dy=759             → (760,759)
106 | QUAD_I16     ctrl=(760,946) → (611,946)
115 | QUAD_I16     ctrl=(483,946) → (351,728)
124 | VLINE_I16    dy=-728            → (351,0)
127 | HLINE_I16    dx=-197            → (154,0)
130 | CLOSE       
131 | END         
```

</details>

### n (U+006E, glyph 81)

**Left**: TTF-VM | **Right**: stb_truetype

![n comparison](compare/glyph_006E.png)

- **Bounding box**: (154, 0) → (997, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 154 font units
- **Bytecode**: 72 bytes
- **Rendered**: 21×28 px → 168×224 (upscaled)
- **stb_truetype**: 18×23 px (offset 3,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1086            → (154,1086)
  8 | HLINE_I16    dx=197             → (351,1086)
 11 | VLINE_I16    dy=-204            → (351,882)
 14 | QUAD_I16     ctrl=(508,1110) → (718,1110)
 23 | QUAD_I16     ctrl=(997,1110) → (997,780)
 32 | VLINE_I16    dy=-780            → (997,0)
 35 | HLINE_I16    dx=-198            → (799,0)
 38 | VLINE_I16    dy=716             → (799,716)
 41 | QUAD_I16     ctrl=(799,847) → (771,894)
 50 | QUAD_I8      ctrl=(744,941) → (668,941)
 55 | QUAD_I16     ctrl=(501,941) → (351,703)
 64 | VLINE_I16    dy=-703            → (351,0)
 67 | HLINE_I16    dx=-197            → (154,0)
 70 | CLOSE       
 71 | END         
```

</details>

### o (U+006F, glyph 82)

**Left**: TTF-VM | **Right**: stb_truetype

![o comparison](compare/glyph_006F.png)

- **Bounding box**: (86, -25) → (1052, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 121 bytes
- **Rendered**: 24×28 px → 192×224 (upscaled)
- **stb_truetype**: 21×24 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=562   dy=-25    → (562,-25)
  5 | QUAD_I16     ctrl=(343,-25) → (214,129)
 14 | QUAD_I16     ctrl=(86,283) → (86,543)
 23 | QUAD_I16     ctrl=(86,806) → (215,958)
 32 | QUAD_I16     ctrl=(345,1110) → (569,1110)
 41 | QUAD_I16     ctrl=(792,1110) → (922,958)
 50 | QUAD_I16     ctrl=(1052,807) → (1052,545)
 59 | QUAD_I16     ctrl=(1052,277) → (922,126)
 68 | QUAD_I16     ctrl=(792,-25) → (562,-25)
 77 | CLOSE       
 78 | MOVE_I16     dx=3     dy=148    → (565,123)
 83 | QUAD_I16     ctrl=(839,123) → (839,548)
 92 | QUAD_I16     ctrl=(839,962) → (569,962)
101 | QUAD_I16     ctrl=(299,962) → (299,543)
110 | QUAD_I16     ctrl=(299,123) → (565,123)
119 | CLOSE       
120 | END         
```

</details>

### p (U+0070, glyph 83)

**Left**: TTF-VM | **Right**: stb_truetype

![p comparison](compare/glyph_0070.png)

- **Bounding box**: (154, -395) → (1052, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 154 font units
- **Bytecode**: 130 bytes
- **Rendered**: 23×37 px → 184×296 (upscaled)
- **stb_truetype**: 19×32 px (offset 3,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=351   dy=-395   → (351,-395)
  5 | HLINE_I16    dx=-197            → (154,-395)
  8 | VLINE_I16    dy=1481            → (154,1086)
 11 | HLINE_I16    dx=197             → (351,1086)
 14 | VLINE_I16    dy=-204            → (351,882)
 17 | QUAD_I16     ctrl=(469,1110) → (675,1110)
 26 | QUAD_I16     ctrl=(845,1110) → (948,963)
 35 | QUAD_I16     ctrl=(1052,816) → (1052,574)
 44 | QUAD_I16     ctrl=(1052,287) → (918,131)
 53 | QUAD_I16     ctrl=(785,-25) → (540,-25)
 62 | QUAD_I16     ctrl=(445,-25) → (351,0)
 71 | VLINE_I16    dy=-395            → (351,-395)
 74 | CLOSE       
 75 | MOVE_I16     dx=0     dy=1098   → (351,703)
 80 | VLINE_I16    dy=-554            → (351,149)
 83 | QUAD_I16     ctrl=(487,123) → (556,123)
 92 | QUAD_I16     ctrl=(839,123) → (839,556)
101 | QUAD_I16     ctrl=(839,733) → (783,835)
110 | QUAD_I16     ctrl=(728,938) → (632,938)
119 | QUAD_I16     ctrl=(503,938) → (351,703)
128 | CLOSE       
129 | END         
```

</details>

### q (U+0071, glyph 84)

**Left**: TTF-VM | **Right**: stb_truetype

![q comparison](compare/glyph_0071.png)

- **Bounding box**: (86, -395) → (984, 1110) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 127 bytes
- **Rendered**: 23×37 px → 184×296 (upscaled)
- **stb_truetype**: 19×32 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=1086   → (787,1086)
  5 | HLINE_I16    dx=197             → (984,1086)
  8 | VLINE_I16    dy=-1481           → (984,-395)
 11 | HLINE_I16    dx=-197            → (787,-395)
 14 | VLINE_I16    dy=598             → (787,203)
 17 | QUAD_I16     ctrl=(669,-25) → (463,-25)
 26 | QUAD_I16     ctrl=(293,-25) → (189,122)
 35 | QUAD_I16     ctrl=(86,270) → (86,512)
 44 | QUAD_I16     ctrl=(86,798) → (219,954)
 53 | QUAD_I16     ctrl=(353,1110) → (598,1110)
 62 | QUAD_I16     ctrl=(693,1110) → (787,1086)
 71 | CLOSE       
 72 | MOVE_I16     dx=0     dy=-704   → (787,382)
 77 | VLINE_I16    dy=555             → (787,937)
 80 | QUAD_I16     ctrl=(651,962) → (583,962)
 89 | QUAD_I16     ctrl=(299,962) → (299,529)
 98 | QUAD_I16     ctrl=(299,353) → (354,250)
107 | QUAD_I16     ctrl=(410,148) → (506,148)
116 | QUAD_I16     ctrl=(635,148) → (787,382)
125 | CLOSE       
126 | END         
```

</details>

### r (U+0072, glyph 85)

**Left**: TTF-VM | **Right**: stb_truetype

![r comparison](compare/glyph_0072.png)

- **Bounding box**: (154, 0) → (668, 1110) font units
- **Advance**: 682 font units
- **LSB**: 154 font units
- **Bytecode**: 53 bytes
- **Rendered**: 14×28 px → 112×224 (upscaled)
- **stb_truetype**: 11×23 px (offset 3,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1086            → (154,1086)
  8 | HLINE_I16    dx=197             → (351,1086)
 11 | VLINE_I16    dy=-204            → (351,882)
 14 | QUAD_I16     ctrl=(441,1110) → (611,1110)
 23 | QUAD_I8      ctrl=(634,1110) → (668,1105)
 28 | VLINE_I16    dy=-184            → (668,921)
 31 | QUAD_I8      ctrl=(617,938) → (585,938)
 36 | QUAD_I16     ctrl=(471,938) → (351,716)
 45 | VLINE_I16    dy=-716            → (351,0)
 48 | HLINE_I16    dx=-197            → (154,0)
 51 | CLOSE       
 52 | END         
```

</details>

### s (U+0073, glyph 86)

**Left**: TTF-VM | **Right**: stb_truetype

![s comparison](compare/glyph_0073.png)

- **Bounding box**: (116, -25) → (908, 1110) font units
- **Advance**: 1024 font units
- **LSB**: 116 font units
- **Bytecode**: 138 bytes
- **Rendered**: 20×28 px → 160×224 (upscaled)
- **stb_truetype**: 17×24 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=116  dy=38     → (116,38)
  3 | VLINE_I16    dy=181             → (116,219)
  6 | QUAD_I16     ctrl=(310,123) → (481,123)
 15 | QUAD_I16     ctrl=(710,123) → (710,288)
 24 | QUAD_I16     ctrl=(710,392) → (551,445)
 33 | LINE_I16     dx=-176  dy=58     → (375,503)
 38 | QUAD_I16     ctrl=(122,587) → (122,805)
 47 | QUAD_I16     ctrl=(122,1110) → (539,1110)
 56 | QUAD_I16     ctrl=(659,1110) → (825,1078)
 65 | VLINE_I16    dy=-165            → (825,913)
 68 | QUAD_I16     ctrl=(680,962) → (518,962)
 77 | QUAD_I16     ctrl=(317,962) → (317,824)
 86 | QUAD_I16     ctrl=(317,730) → (458,683)
 95 | LINE_I16     dx=157   dy=-51    → (615,632)
100 | QUAD_I16     ctrl=(908,535) → (908,304)
109 | QUAD_I16     ctrl=(908,151) → (792,63)
118 | QUAD_I16     ctrl=(676,-25) → (474,-25)
127 | QUAD_I16     ctrl=(311,-25) → (116,38)
136 | CLOSE       
137 | END         
```

</details>

### t (U+0074, glyph 87)

**Left**: TTF-VM | **Right**: stb_truetype

![t comparison](compare/glyph_0074.png)

- **Bounding box**: (25, -25) → (589, 1332) font units
- **Advance**: 579 font units
- **LSB**: 25 font units
- **Bytecode**: 76 bytes
- **Rendered**: 15×33 px → 120×264 (upscaled)
- **stb_truetype**: 12×29 px (offset 0,-28)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=530   dy=-6     → (530,-6)
  5 | QUAD_I8      ctrl=(472,-25) → (420,-25)
 10 | QUAD_I16     ctrl=(152,-25) → (152,300)
 19 | VLINE_I16    dy=638             → (152,938)
 22 | HLINE_I8     dx=-127            → (25,938)
 24 | VLINE_I16    dy=148             → (25,1086)
 27 | HLINE_I8     dx=127             → (152,1086)
 29 | VLINE_I16    dy=227             → (152,1313)
 32 | LINE_I16     dx=197   dy=19     → (349,1332)
 37 | VLINE_I16    dy=-246            → (349,1086)
 40 | HLINE_I16    dx=240             → (589,1086)
 43 | VLINE_I16    dy=-148            → (589,938)
 46 | HLINE_I16    dx=-240            → (349,938)
 49 | VLINE_I16    dy=-602            → (349,336)
 52 | QUAD_I16     ctrl=(349,206) → (371,164)
 61 | QUAD_I8      ctrl=(393,123) → (462,123)
 66 | QUAD_I8      ctrl=(503,123) → (530,134)
 71 | VLINE_I16    dy=-140            → (530,-6)
 74 | CLOSE       
 75 | END         
```

</details>

### u (U+0075, glyph 88)

**Left**: TTF-VM | **Right**: stb_truetype

![u comparison](compare/glyph_0075.png)

- **Bounding box**: (142, -25) → (984, 1086) font units
- **Advance**: 1139 font units
- **LSB**: 142 font units
- **Bytecode**: 72 bytes
- **Rendered**: 21×28 px → 168×224 (upscaled)
- **stb_truetype**: 18×24 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=0      → (787,0)
  5 | VLINE_I16    dy=203             → (787,203)
  8 | QUAD_I16     ctrl=(631,-25) → (420,-25)
 17 | QUAD_I16     ctrl=(142,-25) → (142,306)
 26 | VLINE_I16    dy=780             → (142,1086)
 29 | HLINE_I16    dx=197             → (339,1086)
 32 | VLINE_I16    dy=-716            → (339,370)
 35 | QUAD_I16     ctrl=(339,239) → (366,192)
 44 | QUAD_I8      ctrl=(394,145) → (471,145)
 49 | QUAD_I16     ctrl=(638,145) → (787,382)
 58 | VLINE_I16    dy=704             → (787,1086)
 61 | HLINE_I16    dx=197             → (984,1086)
 64 | VLINE_I16    dy=-1086           → (984,0)
 67 | HLINE_I16    dx=-197            → (787,0)
 70 | CLOSE       
 71 | END         
```

</details>

### v (U+0076, glyph 89)

**Left**: TTF-VM | **Right**: stb_truetype

![v comparison](compare/glyph_0076.png)

- **Bounding box**: (19, 0) → (1012, 1086) font units
- **Advance**: 1024 font units
- **LSB**: 19 font units
- **Bytecode**: 36 bytes
- **Rendered**: 25×27 px → 200×216 (upscaled)
- **stb_truetype**: 21×23 px (offset 0,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=404   dy=0      → (404,0)
  5 | LINE_I16     dx=-385  dy=1086   → (19,1086)
 10 | HLINE_I16    dx=199             → (218,1086)
 13 | LINE_I16     dx=301   dy=-845   → (519,241)
 18 | LINE_I16     dx=318   dy=845    → (837,1086)
 23 | HLINE_I16    dx=175             → (1012,1086)
 26 | LINE_I16     dx=-411  dy=-1086  → (601,0)
 31 | HLINE_I16    dx=-197            → (404,0)
 34 | CLOSE       
 35 | END         
```

</details>

### w (U+0077, glyph 90)

**Left**: TTF-VM | **Right**: stb_truetype

![w comparison](compare/glyph_0077.png)

- **Bounding box**: (11, 0) → (1465, 1086) font units
- **Advance**: 1479 font units
- **LSB**: 11 font units
- **Bytecode**: 62 bytes
- **Rendered**: 36×27 px → 288×216 (upscaled)
- **stb_truetype**: 30×23 px (offset 0,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=273   dy=0      → (273,0)
  5 | LINE_I16     dx=-262  dy=1086   → (11,1086)
 10 | HLINE_I16    dx=193             → (204,1086)
 13 | LINE_I16     dx=196   dy=-818   → (400,268)
 18 | LINE_I16     dx=250   dy=818    → (650,1086)
 23 | HLINE_I16    dx=197             → (847,1086)
 26 | LINE_I16     dx=220   dy=-821   → (1067,265)
 31 | LINE_I16     dx=228   dy=821    → (1295,1086)
 36 | HLINE_I16    dx=170             → (1465,1086)
 39 | LINE_I16     dx=-305  dy=-1086  → (1160,0)
 44 | HLINE_I16    dx=-198            → (962,0)
 47 | LINE_I16     dx=-230  dy=841    → (732,841)
 52 | LINE_I16     dx=-260  dy=-841   → (472,0)
 57 | HLINE_I16    dx=-199            → (273,0)
 60 | CLOSE       
 61 | END         
```

</details>

### x (U+0078, glyph 91)

**Left**: TTF-VM | **Right**: stb_truetype

![x comparison](compare/glyph_0078.png)

- **Bounding box**: (28, 0) → (993, 1086) font units
- **Advance**: 1024 font units
- **LSB**: 28 font units
- **Bytecode**: 57 bytes
- **Rendered**: 24×27 px → 192×216 (upscaled)
- **stb_truetype**: 21×23 px (offset 0,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=28   dy=0      → (28,0)
  3 | LINE_I16     dx=353   dy=574    → (381,574)
  8 | LINE_I16     dx=-341  dy=512    → (40,1086)
 13 | HLINE_I16    dx=228             → (268,1086)
 16 | LINE_I16     dx=272   dy=-407   → (540,679)
 21 | LINE_I16     dx=244   dy=407    → (784,1086)
 26 | HLINE_I16    dx=182             → (966,1086)
 29 | LINE_I16     dx=-332  dy=-547   → (634,539)
 34 | LINE_I16     dx=359   dy=-539   → (993,0)
 39 | HLINE_I16    dx=-227            → (766,0)
 42 | LINE_I16     dx=-294  dy=436    → (472,436)
 47 | LINE_I16     dx=-262  dy=-436   → (210,0)
 52 | HLINE_I16    dx=-182            → (28,0)
 55 | CLOSE       
 56 | END         
```

</details>

### y (U+0079, glyph 92)

**Left**: TTF-VM | **Right**: stb_truetype

![y comparison](compare/glyph_0079.png)

- **Bounding box**: (19, -395) → (1012, 1086) font units
- **Advance**: 1024 font units
- **LSB**: 19 font units
- **Bytecode**: 41 bytes
- **Rendered**: 25×36 px → 200×288 (upscaled)
- **stb_truetype**: 21×32 px (offset 0,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=404   dy=0      → (404,0)
  5 | LINE_I16     dx=-385  dy=1086   → (19,1086)
 10 | HLINE_I16    dx=200             → (219,1086)
 13 | LINE_I16     dx=295   dy=-833   → (514,253)
 18 | LINE_I16     dx=324   dy=833    → (838,1086)
 23 | HLINE_I16    dx=174             → (1012,1086)
 26 | LINE_I16     dx=-574  dy=-1481  → (438,-395)
 31 | HLINE_I16    dx=-205            → (233,-395)
 34 | LINE_I16     dx=171   dy=395    → (404,0)
 39 | CLOSE       
 40 | END         
```

</details>

### z (U+007A, glyph 93)

**Left**: TTF-VM | **Right**: stb_truetype

![z comparison](compare/glyph_007A.png)

- **Bounding box**: (74, 0) → (950, 1086) font units
- **Advance**: 1024 font units
- **LSB**: 74 font units
- **Bytecode**: 39 bytes
- **Rendered**: 22×27 px → 176×216 (upscaled)
- **stb_truetype**: 19×23 px (offset 1,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=74   dy=0      → (74,0)
  3 | VLINE_I16    dy=148             → (74,148)
  6 | LINE_I16     dx=621   dy=790    → (695,938)
 11 | HLINE_I16    dx=-590            → (105,938)
 14 | VLINE_I16    dy=148             → (105,1086)
 17 | HLINE_I16    dx=833             → (938,1086)
 20 | VLINE_I16    dy=-148            → (938,938)
 23 | LINE_I16     dx=-621  dy=-790   → (317,148)
 28 | HLINE_I16    dx=633             → (950,148)
 31 | VLINE_I16    dy=-148            → (950,0)
 34 | HLINE_I16    dx=-876            → (74,0)
 37 | CLOSE       
 38 | END         
```

</details>

## Digits

### 0 (U+0030, glyph 19)

**Left**: TTF-VM | **Right**: stb_truetype

![0 comparison](compare/glyph_0030.png)

- **Bounding box**: (80, -37) → (1058, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 80 font units
- **Bytecode**: 121 bytes
- **Rendered**: 24×38 px → 192×304 (upscaled)
- **stb_truetype**: 21×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=569   dy=-37    → (569,-37)
  5 | QUAD_I16     ctrl=(80,-37) → (80,741)
 14 | QUAD_I16     ctrl=(80,1517) → (569,1517)
 23 | QUAD_I16     ctrl=(1052,1517) → (1058,741)
 32 | QUAD_I16     ctrl=(1058,-37) → (569,-37)
 41 | CLOSE       
 42 | MOVE_I16     dx=-250  dy=432    → (319,395)
 47 | QUAD_I16     ctrl=(379,111) → (569,111)
 56 | QUAD_I16     ctrl=(854,111) → (854,737)
 65 | QUAD_I8      ctrl=(854,795) → (851,851)
 70 | QUAD_I8      ctrl=(848,907) → (841,961)
 75 | LINE_I16     dx=-522  dy=-566   → (319,395)
 80 | CLOSE       
 81 | MOVE_I16     dx=501   dy=691    → (820,1086)
 86 | QUAD_I16     ctrl=(759,1369) → (569,1369)
 95 | QUAD_I16     ctrl=(285,1369) → (285,740)
104 | QUAD_I8      ctrl=(285,680) → (288,626)
109 | QUAD_I8      ctrl=(291,572) → (298,521)
114 | LINE_I16     dx=522   dy=565    → (820,1086)
119 | CLOSE       
120 | END         
```

</details>

### 1 (U+0031, glyph 20)

**Left**: TTF-VM | **Right**: stb_truetype

![1 comparison](compare/glyph_0031.png)

- **Bounding box**: (210, 0) → (1040, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 210 font units
- **Bytecode**: 41 bytes
- **Rendered**: 21×37 px → 168×296 (upscaled)
- **stb_truetype**: 18×31 px (offset 4,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=210   dy=0      → (210,0)
  5 | VLINE_I16    dy=148             → (210,148)
  8 | HLINE_I16    dx=316             → (526,148)
 11 | VLINE_I16    dy=1168            → (526,1316)
 14 | LINE_I16     dx=-316  dy=-79    → (210,1237)
 19 | VLINE_I16    dy=152             → (210,1389)
 22 | LINE_I16     dx=514   dy=128    → (724,1517)
 27 | VLINE_I16    dy=-1369           → (724,148)
 30 | HLINE_I16    dx=316             → (1040,148)
 33 | VLINE_I16    dy=-148            → (1040,0)
 36 | HLINE_I16    dx=-830            → (210,0)
 39 | CLOSE       
 40 | END         
```

</details>

### 2 (U+0032, glyph 21)

**Left**: TTF-VM | **Right**: stb_truetype

![2 comparison](compare/glyph_0032.png)

- **Bounding box**: (102, 0) → (941, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 102 font units
- **Bytecode**: 119 bytes
- **Rendered**: 21×37 px → 168×296 (upscaled)
- **stb_truetype**: 18×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=102  dy=0      → (102,0)
  3 | VLINE_I16    dy=173             → (102,173)
  6 | QUAD_I16     ctrl=(170,332) → (332,502)
 15 | LINE_I8      dx=108  dy=110    → (440,612)
 18 | LINE_I8      dx=98   dy=100    → (538,712)
 21 | QUAD_I16     ctrl=(731,910) → (731,1099)
 30 | QUAD_I16     ctrl=(731,1370) → (489,1370)
 39 | QUAD_I16     ctrl=(347,1370) → (139,1250)
 48 | VLINE_I16    dy=174             → (139,1424)
 51 | QUAD_I16     ctrl=(335,1517) → (518,1517)
 60 | QUAD_I16     ctrl=(711,1517) → (826,1404)
 69 | QUAD_I16     ctrl=(941,1292) → (941,1101)
 78 | QUAD_I16     ctrl=(941,971) → (882,870)
 87 | QUAD_I16     ctrl=(823,770) → (658,620)
 96 | LINE_I8      dx=-69  dy=-62    → (589,558)
 99 | QUAD_I16     ctrl=(381,369) → (340,173)
108 | HLINE_I16    dx=593             → (933,173)
111 | VLINE_I16    dy=-173            → (933,0)
114 | HLINE_I16    dx=-831            → (102,0)
117 | CLOSE       
118 | END         
```

</details>

### 3 (U+0033, glyph 22)

**Left**: TTF-VM | **Right**: stb_truetype

![3 comparison](compare/glyph_0033.png)

- **Bounding box**: (153, -37) → (966, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 153 font units
- **Bytecode**: 161 bytes
- **Rendered**: 21×38 px → 168×304 (upscaled)
- **stb_truetype**: 17×32 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=153   dy=11     → (153,11)
  5 | VLINE_I16    dy=184             → (153,195)
  8 | QUAD_I8      ctrl=(182,183) → (197,178)
 13 | QUAD_I16     ctrl=(364,111) → (454,111)
 22 | QUAD_I16     ctrl=(755,111) → (755,403)
 31 | QUAD_I16     ctrl=(755,555) → (654,637)
 40 | QUAD_I16     ctrl=(554,719) → (368,719)
 49 | HLINE_I8     dx=-78             → (290,719)
 51 | VLINE_I16    dy=133             → (290,852)
 54 | LINE_I8      dx=68   dy=1      → (358,853)
 57 | QUAD_I16     ctrl=(527,853) → (623,931)
 66 | QUAD_I16     ctrl=(720,1010) → (720,1147)
 75 | QUAD_I16     ctrl=(720,1369) → (477,1369)
 84 | QUAD_I16     ctrl=(353,1369) → (173,1286)
 93 | VLINE_I16    dy=172             → (173,1458)
 96 | QUAD_I16     ctrl=(349,1517) → (485,1517)
105 | QUAD_I16     ctrl=(917,1517) → (917,1172)
114 | QUAD_I16     ctrl=(917,913) → (609,802)
123 | QUAD_I16     ctrl=(966,720) → (966,410)
132 | QUAD_I16     ctrl=(966,206) → (833,84)
141 | QUAD_I16     ctrl=(701,-37) → (478,-37)
150 | QUAD_I16     ctrl=(365,-37) → (153,11)
159 | CLOSE       
160 | END         
```

</details>

### 4 (U+0034, glyph 23)

**Left**: TTF-VM | **Right**: stb_truetype

![4 comparison](compare/glyph_0034.png)

- **Bounding box**: (31, 0) → (1071, 1480) font units
- **Advance**: 1139 font units
- **LSB**: 31 font units
- **Bytecode**: 59 bytes
- **Rendered**: 26×36 px → 208×288 (upscaled)
- **stb_truetype**: 22×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=688   dy=0      → (688,0)
  5 | VLINE_I16    dy=419             → (688,419)
  8 | HLINE_I16    dx=-657            → (31,419)
 11 | VLINE_I16    dy=149             → (31,568)
 14 | LINE_I16     dx=657   dy=912    → (688,1480)
 19 | HLINE_I16    dx=185             → (873,1480)
 22 | VLINE_I16    dy=-900            → (873,580)
 25 | HLINE_I16    dx=198             → (1071,580)
 28 | VLINE_I16    dy=-161            → (1071,419)
 31 | HLINE_I16    dx=-198            → (873,419)
 34 | VLINE_I16    dy=-419            → (873,0)
 37 | HLINE_I16    dx=-185            → (688,0)
 40 | CLOSE       
 41 | MOVE_I16     dx=-464  dy=580    → (224,580)
 46 | HLINE_I16    dx=477             → (701,580)
 49 | VLINE_I16    dy=658             → (701,1238)
 52 | LINE_I16     dx=-477  dy=-658   → (224,580)
 57 | CLOSE       
 58 | END         
```

</details>

### 5 (U+0035, glyph 24)

**Left**: TTF-VM | **Right**: stb_truetype

![5 comparison](compare/glyph_0035.png)

- **Bounding box**: (163, -37) → (966, 1480) font units
- **Advance**: 1139 font units
- **LSB**: 163 font units
- **Bytecode**: 181 bytes
- **Rendered**: 20×37 px → 160×296 (upscaled)
- **stb_truetype**: 17×32 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=163   dy=-6     → (163,-6)
  5 | VLINE_I16    dy=176             → (163,170)
  8 | QUAD_I16     ctrl=(311,111) → (443,111)
 17 | QUAD_I16     ctrl=(525,111) → (584,135)
 26 | QUAD_I8      ctrl=(644,160) → (682,203)
 31 | QUAD_I8      ctrl=(720,247) → (738,306)
 36 | QUAD_I16     ctrl=(756,365) → (756,434)
 45 | QUAD_I16     ctrl=(756,506) → (734,563)
 54 | QUAD_I8      ctrl=(713,620) → (665,660)
 59 | QUAD_I8      ctrl=(618,700) → (542,721)
 64 | QUAD_I16     ctrl=(467,742) → (358,742)
 73 | HLINE_I16    dx=-170            → (188,742)
 76 | VLINE_I16    dy=738             → (188,1480)
 79 | HLINE_I16    dx=748             → (936,1480)
 82 | VLINE_I16    dy=-172            → (936,1308)
 85 | HLINE_I16    dx=-575            → (361,1308)
 88 | VLINE_I16    dy=-415            → (361,893)
 91 | HLINE_I8     dx=65              → (426,893)
 93 | QUAD_I16     ctrl=(555,893) → (655,863)
102 | QUAD_I16     ctrl=(756,833) → (825,775)
111 | QUAD_I16     ctrl=(894,717) → (930,631)
120 | QUAD_I16     ctrl=(966,546) → (966,434)
129 | QUAD_I16     ctrl=(966,308) → (921,218)
138 | QUAD_I16     ctrl=(877,129) → (801,72)
147 | QUAD_I16     ctrl=(726,15) → (626,-11)
156 | QUAD_I16     ctrl=(527,-37) → (417,-37)
165 | QUAD_I8      ctrl=(361,-37) → (298,-29)
170 | QUAD_I16     ctrl=(235,-22) → (163,-6)
179 | CLOSE       
180 | END         
```

</details>

### 6 (U+0036, glyph 25)

**Left**: TTF-VM | **Right**: stb_truetype

![6 comparison](compare/glyph_0036.png)

- **Bounding box**: (84, -37) → (1027, 1518) font units
- **Advance**: 1139 font units
- **LSB**: 84 font units
- **Bytecode**: 178 bytes
- **Rendered**: 24×38 px → 192×304 (upscaled)
- **stb_truetype**: 20×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=298   dy=778    → (298,778)
  5 | QUAD_I16     ctrl=(429,950) → (633,950)
 14 | QUAD_I16     ctrl=(817,950) → (922,826)
 23 | QUAD_I16     ctrl=(1027,703) → (1027,487)
 32 | QUAD_I16     ctrl=(1027,235) → (908,99)
 41 | QUAD_I16     ctrl=(790,-37) → (568,-37)
 50 | QUAD_I16     ctrl=(343,-37) → (213,157)
 59 | QUAD_I16     ctrl=(84,352) → (84,690)
 68 | QUAD_I16     ctrl=(84,1080) → (239,1299)
 77 | QUAD_I16     ctrl=(394,1518) → (670,1518)
 86 | QUAD_I16     ctrl=(800,1518) → (947,1462)
 95 | VLINE_I16    dy=-172            → (947,1290)
 98 | QUAD_I16     ctrl=(770,1370) → (670,1370)
107 | QUAD_I16     ctrl=(298,1370) → (298,778)
116 | CLOSE       
117 | MOVE_I16     dx=535   dy=-338   → (833,440)
122 | QUAD_I16     ctrl=(833,808) → (586,808)
131 | QUAD_I16     ctrl=(458,808) → (381,722)
140 | QUAD_I16     ctrl=(305,636) → (305,491)
149 | QUAD_I16     ctrl=(305,325) → (384,218)
158 | QUAD_I16     ctrl=(463,111) → (586,111)
167 | QUAD_I16     ctrl=(833,111) → (833,440)
176 | CLOSE       
177 | END         
```

</details>

### 7 (U+0037, glyph 26)

**Left**: TTF-VM | **Right**: stb_truetype

![7 comparison](compare/glyph_0037.png)

- **Bounding box**: (136, 0) → (1086, 1480) font units
- **Advance**: 1139 font units
- **LSB**: 136 font units
- **Bytecode**: 54 bytes
- **Rendered**: 24×36 px → 192×288 (upscaled)
- **stb_truetype**: 21×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=237   dy=0      → (237,0)
  5 | QUAD_I16     ctrl=(266,173) → (319,299)
 14 | QUAD_I16     ctrl=(373,425) → (494,645)
 23 | LINE_I16     dx=404   dy=650    → (898,1295)
 28 | HLINE_I16    dx=-762            → (136,1295)
 31 | VLINE_I16    dy=185             → (136,1480)
 34 | HLINE_I16    dx=950             → (1086,1480)
 37 | VLINE_I16    dy=-185            → (1086,1295)
 40 | QUAD_I16     ctrl=(516,455) → (449,0)
 49 | HLINE_I16    dx=-212            → (237,0)
 52 | CLOSE       
 53 | END         
```

</details>

### 8 (U+0038, glyph 27)

**Left**: TTF-VM | **Right**: stb_truetype

![8 comparison](compare/glyph_0038.png)

- **Bounding box**: (99, -37) → (1089, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 99 font units
- **Bytecode**: 267 bytes
- **Rendered**: 25×38 px → 200×304 (upscaled)
- **stb_truetype**: 21×32 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=393   dy=806    → (393,806)
  5 | QUAD_I16     ctrl=(176,957) → (176,1140)
 14 | QUAD_I16     ctrl=(176,1308) → (299,1412)
 23 | QUAD_I16     ctrl=(422,1517) → (620,1517)
 32 | QUAD_I16     ctrl=(804,1517) → (917,1428)
 41 | QUAD_I16     ctrl=(1030,1340) → (1030,1194)
 50 | QUAD_I16     ctrl=(1030,983) → (754,806)
 59 | QUAD_I16     ctrl=(1089,642) → (1089,383)
 68 | QUAD_I16     ctrl=(1089,197) → (948,80)
 77 | QUAD_I16     ctrl=(808,-37) → (586,-37)
 86 | QUAD_I16     ctrl=(366,-37) → (232,74)
 95 | QUAD_I16     ctrl=(99,185) → (99,370)
104 | QUAD_I16     ctrl=(99,631) → (393,806)
113 | CLOSE       
114 | MOVE_I16     dx=251   dy=62     → (644,868)
119 | QUAD_I16     ctrl=(851,1005) → (851,1163)
128 | QUAD_I16     ctrl=(851,1258) → (783,1313)
137 | QUAD_I16     ctrl=(715,1369) → (598,1369)
146 | QUAD_I16     ctrl=(488,1369) → (421,1316)
155 | QUAD_I16     ctrl=(355,1264) → (355,1176)
164 | QUAD_I16     ctrl=(355,1094) → (416,1028)
173 | QUAD_I16     ctrl=(478,962) → (644,868)
182 | CLOSE       
183 | MOVE_I16     dx=-144  dy=-142   → (500,726)
188 | QUAD_I16     ctrl=(381,634) → (338,565)
197 | QUAD_I16     ctrl=(296,497) → (296,396)
206 | QUAD_I16     ctrl=(296,268) → (378,189)
215 | QUAD_I16     ctrl=(460,111) → (594,111)
224 | QUAD_I16     ctrl=(723,111) → (804,178)
233 | QUAD_I16     ctrl=(886,245) → (886,352)
242 | QUAD_I16     ctrl=(886,438) → (836,497)
251 | QUAD_I16     ctrl=(786,557) → (640,643)
260 | LINE_I16     dx=-140  dy=83     → (500,726)
265 | CLOSE       
266 | END         
```

</details>

### 9 (U+0039, glyph 28)

**Left**: TTF-VM | **Right**: stb_truetype

![9 comparison](compare/glyph_0039.png)

- **Bounding box**: (84, -38) → (1027, 1518) font units
- **Advance**: 1139 font units
- **LSB**: 84 font units
- **Bytecode**: 178 bytes
- **Rendered**: 24×38 px → 192×304 (upscaled)
- **stb_truetype**: 20×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=813   dy=702    → (813,702)
  5 | QUAD_I16     ctrl=(682,530) → (478,530)
 14 | QUAD_I16     ctrl=(294,530) → (189,653)
 23 | QUAD_I16     ctrl=(84,777) → (84,994)
 32 | QUAD_I16     ctrl=(84,1245) → (202,1381)
 41 | QUAD_I16     ctrl=(321,1518) → (542,1518)
 50 | QUAD_I16     ctrl=(767,1518) → (897,1323)
 59 | QUAD_I16     ctrl=(1027,1128) → (1027,790)
 68 | QUAD_I16     ctrl=(1027,400) → (872,181)
 77 | QUAD_I16     ctrl=(717,-38) → (441,-38)
 86 | QUAD_I16     ctrl=(310,-38) → (163,18)
 95 | VLINE_I16    dy=172             → (163,190)
 98 | QUAD_I16     ctrl=(341,111) → (441,111)
107 | QUAD_I16     ctrl=(813,111) → (813,702)
116 | CLOSE       
117 | MOVE_I16     dx=-535  dy=338    → (278,1040)
122 | QUAD_I16     ctrl=(278,672) → (525,672)
131 | QUAD_I16     ctrl=(653,672) → (729,758)
140 | QUAD_I16     ctrl=(806,844) → (806,989)
149 | QUAD_I16     ctrl=(806,1155) → (726,1262)
158 | QUAD_I16     ctrl=(647,1369) → (524,1369)
167 | QUAD_I16     ctrl=(278,1369) → (278,1040)
176 | CLOSE       
177 | END         
```

</details>

## Punctuation

### ! (U+0021, glyph 4)

**Left**: TTF-VM | **Right**: stb_truetype

![! comparison](compare/glyph_0021.png)

- **Bounding box**: (200, 0) → (417, 1480) font units
- **Advance**: 569 font units
- **LSB**: 200 font units
- **Bytecode**: 45 bytes
- **Rendered**: 7×36 px → 56×288 (upscaled)
- **stb_truetype**: 5×31 px (offset 4,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=200   dy=0      → (200,0)
  5 | VLINE_I16    dy=207             → (200,207)
  8 | HLINE_I16    dx=217             → (417,207)
 11 | VLINE_I16    dy=-207            → (417,0)
 14 | HLINE_I16    dx=-217            → (200,0)
 17 | CLOSE       
 18 | MOVE_I16     dx=35    dy=407    → (235,407)
 23 | LINE_I8      dx=0    dy=0      → (235,407)
 26 | HLINE_I16    dx=148             → (383,407)
 29 | LINE_I16     dx=24    dy=777    → (407,1184)
 34 | VLINE_I16    dy=296             → (407,1480)
 37 | HLINE_I16    dx=-197            → (210,1480)
 40 | VLINE_I16    dy=-296            → (210,1184)
 43 | CLOSE       
 44 | END         
```

</details>

### . (U+002E, glyph 17)

**Left**: TTF-VM | **Right**: stb_truetype

![. comparison](compare/glyph_002E.png)

- **Bounding box**: (200, 0) → (457, 257) font units
- **Advance**: 648 font units
- **LSB**: 200 font units
- **Bytecode**: 19 bytes
- **Rendered**: 8×8 px → 64×64 (upscaled)
- **stb_truetype**: 6×6 px (offset 4,-6)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=200   dy=0      → (200,0)
  5 | VLINE_I16    dy=257             → (200,257)
  8 | HLINE_I16    dx=257             → (457,257)
 11 | VLINE_I16    dy=-257            → (457,0)
 14 | HLINE_I16    dx=-257            → (200,0)
 17 | CLOSE       
 18 | END         
```

</details>

### , (U+002C, glyph 15)

**Left**: TTF-VM | **Right**: stb_truetype

![, comparison](compare/glyph_002C.png)

- **Bounding box**: (200, -350) → (447, 247) font units
- **Advance**: 648 font units
- **LSB**: 200 font units
- **Bytecode**: 40 bytes
- **Rendered**: 7×15 px → 56×120 (upscaled)
- **stb_truetype**: 6×14 px (offset 4,-6)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=200   dy=-350   → (200,-350)
  5 | VLINE_I8     dy=74              → (200,-276)
  7 | QUAD_I16     ctrl=(296,-249) → (296,-20)
 16 | VLINE_I8     dy=20              → (296,0)
 18 | HLINE_I8     dx=-96             → (200,0)
 20 | VLINE_I16    dy=247             → (200,247)
 23 | HLINE_I16    dx=247             → (447,247)
 26 | VLINE_I16    dy=-214            → (447,33)
 29 | QUAD_I16     ctrl=(447,-350) → (200,-350)
 38 | CLOSE       
 39 | END         
```

</details>

### ; (U+003B, glyph 30)

**Left**: TTF-VM | **Right**: stb_truetype

![; comparison](compare/glyph_003B.png)

- **Bounding box**: (200, -350) → (447, 1098) font units
- **Advance**: 627 font units
- **LSB**: 200 font units
- **Bytecode**: 51 bytes
- **Rendered**: 7×35 px → 56×280 (upscaled)
- **stb_truetype**: 6×31 px (offset 4,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=200   dy=851    → (200,851)
  5 | VLINE_I16    dy=247             → (200,1098)
  8 | HLINE_I16    dx=247             → (447,1098)
 11 | VLINE_I16    dy=-247            → (447,851)
 14 | HLINE_I16    dx=-247            → (200,851)
 17 | CLOSE       
 18 | MOVE_I16     dx=0     dy=-1201  → (200,-350)
 23 | LINE_I8      dx=0    dy=0      → (200,-350)
 26 | LINE_I16     dx=247   dy=383    → (447,33)
 31 | VLINE_I16    dy=214             → (447,247)
 34 | HLINE_I16    dx=-247            → (200,247)
 37 | VLINE_I16    dy=-247            → (200,0)
 40 | HLINE_I8     dx=96              → (296,0)
 42 | VLINE_I8     dy=-20             → (296,-20)
 44 | LINE_I16     dx=-96   dy=-256   → (200,-276)
 49 | CLOSE       
 50 | END         
```

</details>

### : (U+003A, glyph 29)

**Left**: TTF-VM | **Right**: stb_truetype

![: comparison](compare/glyph_003A.png)

- **Bounding box**: (200, 0) → (447, 1098) font units
- **Advance**: 627 font units
- **LSB**: 200 font units
- **Bytecode**: 37 bytes
- **Rendered**: 7×27 px → 56×216 (upscaled)
- **stb_truetype**: 6×23 px (offset 4,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=200   dy=0      → (200,0)
  5 | VLINE_I16    dy=247             → (200,247)
  8 | HLINE_I16    dx=247             → (447,247)
 11 | VLINE_I16    dy=-247            → (447,0)
 14 | HLINE_I16    dx=-247            → (200,0)
 17 | CLOSE       
 18 | MOVE_I16     dx=0     dy=851    → (200,851)
 23 | LINE_I8      dx=0    dy=0      → (200,851)
 26 | HLINE_I16    dx=247             → (447,851)
 29 | VLINE_I16    dy=247             → (447,1098)
 32 | HLINE_I16    dx=-247            → (200,1098)
 35 | CLOSE       
 36 | END         
```

</details>

### ? (U+003F, glyph 34)

**Left**: TTF-VM | **Right**: stb_truetype

![? comparison](compare/glyph_003F.png)

- **Bounding box**: (170, 0) → (1014, 1517) font units
- **Advance**: 1139 font units
- **LSB**: 170 font units
- **Bytecode**: 87 bytes
- **Rendered**: 21×37 px → 168×296 (upscaled)
- **stb_truetype**: 18×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=396   dy=0      → (396,0)
  5 | VLINE_I16    dy=197             → (396,197)
  8 | HLINE_I16    dx=197             → (593,197)
 11 | VLINE_I16    dy=-197            → (593,0)
 14 | HLINE_I16    dx=-197            → (396,0)
 17 | CLOSE       
 18 | MOVE_I16     dx=0     dy=395    → (396,395)
 23 | LINE_I8      dx=0    dy=0      → (396,395)
 26 | HLINE_I16    dx=197             → (593,395)
 29 | VLINE_I8     dy=110             → (593,505)
 31 | LINE_I16     dx=30    dy=189    → (623,694)
 36 | LINE_I16     dx=129   dy=127    → (752,821)
 41 | LINE_I8      dx=71   dy=50     → (823,871)
 44 | LINE_I16     dx=191   dy=300    → (1014,1171)
 49 | LINE_I16     dx=-470  dy=346    → (544,1517)
 54 | LINE_I16     dx=-374  dy=-50    → (170,1467)
 59 | VLINE_I16    dy=-167            → (170,1300)
 62 | LINE_I16     dx=359   dy=69     → (529,1369)
 67 | LINE_I16     dx=275   dy=-197   → (804,1172)
 72 | LINE_I16     dx=-176  dy=-281   → (628,891)
 77 | LINE_I8      dx=-79  dy=-69    → (549,822)
 80 | LINE_I16     dx=-153  dy=-373   → (396,449)
 85 | CLOSE       
 86 | END         
```

</details>

### @ (U+0040, glyph 35)

**Left**: TTF-VM | **Right**: stb_truetype

![@ comparison](compare/glyph_0040.png)

- **Bounding box**: (253, -37) → (1844, 1517) font units
- **Advance**: 2079 font units
- **LSB**: 253 font units
- **Bytecode**: 311 bytes
- **Rendered**: 39×38 px → 312×304 (upscaled)
- **stb_truetype**: 33×32 px (offset 5,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1253  dy=44     → (1253,44)
  5 | QUAD_I16     ctrl=(1073,-37) → (900,-37)
 14 | QUAD_I16     ctrl=(619,-37) → (436,136)
 23 | QUAD_I16     ctrl=(253,310) → (253,576)
 32 | QUAD_I16     ctrl=(253,950) → (535,1233)
 41 | QUAD_I16     ctrl=(817,1517) → (1188,1517)
 50 | QUAD_I16     ctrl=(1468,1517) → (1656,1337)
 59 | QUAD_I16     ctrl=(1844,1157) → (1844,890)
 68 | QUAD_I16     ctrl=(1844,642) → (1693,469)
 77 | QUAD_I16     ctrl=(1542,296) → (1326,296)
 86 | QUAD_I16     ctrl=(1160,296) → (1160,411)
 95 | QUAD_I8      ctrl=(1160,452) → (1181,516)
100 | LINE_I8      dx=40   dy=126    → (1221,642)
103 | HLINE_I8     dx=-12             → (1209,642)
105 | QUAD_I16     ctrl=(1028,296) → (822,296)
114 | QUAD_I16     ctrl=(629,296) → (629,517)
123 | QUAD_I16     ctrl=(629,773) → (790,975)
132 | QUAD_I16     ctrl=(952,1178) → (1154,1178)
141 | QUAD_I8      ctrl=(1185,1178) → (1233,1175)
146 | QUAD_I8      ctrl=(1282,1172) → (1311,1172)
151 | HLINE_I16    dx=137             → (1448,1172)
154 | LINE_I16     dx=-126  dy=-636   → (1322,536)
159 | QUAD_I8      ctrl=(1316,504) → (1316,474)
164 | QUAD_I8      ctrl=(1316,407) → (1391,407)
169 | QUAD_I16     ctrl=(1525,407) → (1629,549)
178 | QUAD_I16     ctrl=(1733,691) → (1733,873)
187 | QUAD_I16     ctrl=(1733,1103) → (1574,1255)
196 | QUAD_I16     ctrl=(1415,1407) → (1173,1407)
205 | QUAD_I16     ctrl=(856,1407) → (610,1157)
214 | QUAD_I16     ctrl=(364,908) → (364,587)
223 | QUAD_I16     ctrl=(364,361) → (518,217)
232 | QUAD_I16     ctrl=(673,74) → (915,74)
241 | QUAD_I16     ctrl=(1073,74) → (1217,146)
250 | LINE_I8      dx=36   dy=-102   → (1253,44)
253 | CLOSE       
254 | MOVE_I16     dx=-20   dy=789    → (1233,833)
259 | LINE_I16     dx=39    dy=195    → (1272,1028)
264 | QUAD_I16     ctrl=(1180,1061) → (1112,1061)
273 | QUAD_I16     ctrl=(971,1061) → (877,918)
282 | QUAD_I16     ctrl=(783,775) → (783,561)
291 | QUAD_I16     ctrl=(783,419) → (865,419)
300 | QUAD_I16     ctrl=(1000,419) → (1233,833)
309 | CLOSE       
310 | END         
```

</details>

### # (U+0023, glyph 6)

**Left**: TTF-VM | **Right**: stb_truetype

![# comparison](compare/glyph_0023.png)

- **Bounding box**: (25, 0) → (1114, 1480) font units
- **Advance**: 1139 font units
- **LSB**: 25 font units
- **Bytecode**: 128 bytes
- **Rendered**: 27×36 px → 216×288 (upscaled)
- **stb_truetype**: 23×31 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I8      dx=125  dy=0      → (125,0)
  3 | LINE_I16     dx=111   dy=444    → (236,444)
  8 | HLINE_I16    dx=-211            → (25,444)
 11 | LINE_I8      dx=24   dy=124    → (49,568)
 14 | HLINE_I16    dx=218             → (267,568)
 17 | LINE_I16     dx=87    dy=345    → (354,913)
 22 | HLINE_I16    dx=-236            → (118,913)
 25 | LINE_I8      dx=25   dy=123    → (143,1036)
 28 | HLINE_I16    dx=241             → (384,1036)
 31 | LINE_I16     dx=112   dy=444    → (496,1480)
 36 | HLINE_I8     dx=127             → (623,1480)
 38 | LINE_I16     dx=-111  dy=-444   → (512,1036)
 43 | HLINE_I16    dx=263             → (775,1036)
 46 | LINE_I16     dx=111   dy=444    → (886,1480)
 51 | HLINE_I16    dx=128             → (1014,1480)
 54 | LINE_I16     dx=-111  dy=-444   → (903,1036)
 59 | HLINE_I16    dx=211             → (1114,1036)
 62 | LINE_I8      dx=-24  dy=-123   → (1090,913)
 65 | HLINE_I16    dx=-218            → (872,913)
 68 | LINE_I16     dx=-87   dy=-345   → (785,568)
 73 | HLINE_I16    dx=236             → (1021,568)
 76 | LINE_I8      dx=-24  dy=-124   → (997,444)
 79 | HLINE_I16    dx=-242            → (755,444)
 82 | LINE_I16     dx=-111  dy=-444   → (644,0)
 87 | HLINE_I8     dx=-128            → (516,0)
 89 | LINE_I16     dx=111   dy=444    → (627,444)
 94 | HLINE_I16    dx=-263            → (364,444)
 97 | LINE_I16     dx=-111  dy=-444   → (253,0)
102 | HLINE_I8     dx=-128            → (125,0)
104 | CLOSE       
105 | MOVE_I16     dx=269   dy=568    → (394,568)
110 | HLINE_I16    dx=264             → (658,568)
113 | LINE_I16     dx=87    dy=345    → (745,913)
118 | HLINE_I16    dx=-264            → (481,913)
121 | LINE_I16     dx=-87   dy=-345   → (394,568)
126 | CLOSE       
127 | END         
```

</details>

### $ (U+0024, glyph 7)

**Left**: TTF-VM | **Right**: stb_truetype

![$ comparison](compare/glyph_0024.png)

- **Bounding box**: (123, -123) → (989, 1604) font units
- **Advance**: 1139 font units
- **LSB**: 123 font units
- **Bytecode**: 203 bytes
- **Rendered**: 22×42 px → 176×336 (upscaled)
- **stb_truetype**: 19×36 px (offset 2,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=528   dy=-123   → (528,-123)
  5 | VLINE_I8     dy=123             → (528,0)
  7 | QUAD_I16     ctrl=(341,0) → (123,83)
 16 | VLINE_I16    dy=170             → (123,253)
 19 | QUAD_I16     ctrl=(348,148) → (528,148)
 28 | VLINE_I16    dy=531             → (528,679)
 31 | QUAD_I16     ctrl=(316,803) → (241,897)
 40 | QUAD_I16     ctrl=(167,992) → (167,1125)
 49 | QUAD_I16     ctrl=(167,1273) → (263,1370)
 58 | QUAD_I16     ctrl=(360,1468) → (528,1480)
 67 | VLINE_I8     dy=124             → (528,1604)
 69 | HLINE_I8     dx=99              → (627,1604)
 71 | VLINE_I8     dy=-124            → (627,1480)
 73 | QUAD_I16     ctrl=(781,1480) → (958,1413)
 82 | VLINE_I16    dy=-161            → (958,1252)
 85 | QUAD_I16     ctrl=(767,1335) → (627,1345)
 94 | VLINE_I16    dy=-527            → (627,818)
 97 | QUAD_I8      ctrl=(680,785) → (707,769)
102 | QUAD_I16     ctrl=(877,676) → (933,601)
111 | QUAD_I16     ctrl=(989,526) → (989,415)
120 | QUAD_I16     ctrl=(989,257) → (896,145)
129 | QUAD_I16     ctrl=(803,33) → (627,0)
138 | VLINE_I8     dy=-123            → (627,-123)
140 | HLINE_I8     dx=-99             → (528,-123)
142 | CLOSE       
143 | MOVE_I16     dx=99    dy=283    → (627,160)
148 | QUAD_I16     ctrl=(816,202) → (816,385)
157 | QUAD_I8      ctrl=(816,456) → (783,501)
162 | QUAD_I16     ctrl=(750,547) → (627,621)
171 | VLINE_I16    dy=-461            → (627,160)
174 | CLOSE       
175 | MOVE_I16     dx=-99   dy=723    → (528,883)
180 | VLINE_I16    dy=456             → (528,1339)
183 | QUAD_I16     ctrl=(339,1296) → (339,1129)
192 | QUAD_I16     ctrl=(339,998) → (528,883)
201 | CLOSE       
202 | END         
```

</details>

### % (U+0025, glyph 8)

**Left**: TTF-VM | **Right**: stb_truetype

![% comparison](compare/glyph_0025.png)

- **Bounding box**: (120, 0) → (1711, 1480) font units
- **Advance**: 1821 font units
- **LSB**: 120 font units
- **Bytecode**: 235 bytes
- **Rendered**: 39×36 px → 312×288 (upscaled)
- **stb_truetype**: 33×31 px (offset 2,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=250   dy=0      → (250,0)
  5 | LINE_I16     dx=1152  dy=1480   → (1402,1480)
 10 | HLINE_I16    dx=154             → (1556,1480)
 13 | LINE_I16     dx=-1151 dy=-1480  → (405,0)
 18 | HLINE_I16    dx=-155            → (250,0)
 21 | CLOSE       
 22 | MOVE_I16     dx=-130  dy=1116   → (120,1116)
 27 | LINE_I8      dx=0    dy=0      → (120,1116)
 30 | LINE_I16     dx=84    dy=-276   → (204,840)
 35 | LINE_I16     dx=244   dy=-100   → (448,740)
 40 | LINE_I16     dx=241   dy=99     → (689,839)
 45 | LINE_I16     dx=86    dy=271    → (775,1110)
 50 | LINE_I16     dx=-86   dy=271    → (689,1381)
 55 | LINE_I16     dx=-242  dy=99     → (447,1480)
 60 | LINE_I16     dx=-241  dy=-99    → (206,1381)
 65 | CLOSE       
 66 | MOVE_I16     dx=78    dy=-266   → (284,1115)
 71 | QUAD_I16     ctrl=(284,999) → (328,924)
 80 | QUAD_I8      ctrl=(373,849) → (447,849)
 85 | QUAD_I8      ctrl=(521,849) → (566,923)
 90 | QUAD_I16     ctrl=(611,998) → (611,1110)
 99 | QUAD_I16     ctrl=(611,1223) → (566,1297)
108 | QUAD_I8      ctrl=(521,1372) → (447,1372)
113 | QUAD_I8      ctrl=(374,1372) → (329,1298)
118 | QUAD_I16     ctrl=(284,1224) → (284,1115)
127 | CLOSE       
128 | MOVE_I16     dx=772   dy=-702   → (1056,413)
133 | LINE_I8      dx=0    dy=0      → (1056,413)
136 | LINE_I16     dx=84    dy=-276   → (1140,137)
141 | LINE_I16     dx=244   dy=-100   → (1384,37)
146 | LINE_I16     dx=242   dy=99     → (1626,136)
151 | LINE_I16     dx=85    dy=271    → (1711,407)
156 | LINE_I16     dx=-90   dy=270    → (1621,677)
161 | LINE_I16     dx=-237  dy=100    → (1384,777)
166 | LINE_I16     dx=-237  dy=-99    → (1147,678)
171 | CLOSE       
172 | MOVE_I16     dx=73    dy=-276   → (1220,402)
177 | QUAD_I16     ctrl=(1220,296) → (1264,221)
186 | QUAD_I8      ctrl=(1309,146) → (1384,146)
191 | QUAD_I8      ctrl=(1457,146) → (1502,220)
196 | QUAD_I16     ctrl=(1547,295) → (1547,397)
205 | QUAD_I16     ctrl=(1547,520) → (1502,594)
214 | QUAD_I8      ctrl=(1457,669) → (1384,669)
219 | QUAD_I8      ctrl=(1310,669) → (1265,595)
224 | QUAD_I16     ctrl=(1220,521) → (1220,402)
233 | CLOSE       
234 | END         
```

</details>

### & (U+0026, glyph 9)

**Left**: TTF-VM | **Right**: stb_truetype

![& comparison](compare/glyph_0026.png)

- **Bounding box**: (56, -37) → (1293, 1517) font units
- **Advance**: 1366 font units
- **LSB**: 56 font units
- **Bytecode**: 237 bytes
- **Rendered**: 30×38 px → 240×304 (upscaled)
- **stb_truetype**: 26×32 px (offset 1,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1025  dy=0      → (1025,0)
  5 | LINE_I8      dx=-73  dy=87     → (952,87)
  8 | QUAD_I16     ctrl=(758,-37) → (575,-37)
 17 | QUAD_I16     ctrl=(352,-37) → (204,99)
 26 | QUAD_I16     ctrl=(56,235) → (56,440)
 35 | QUAD_I16     ctrl=(56,780) → (405,904)
 44 | QUAD_I16     ctrl=(317,1063) → (317,1183)
 53 | QUAD_I16     ctrl=(317,1337) → (409,1427)
 62 | QUAD_I16     ctrl=(502,1517) → (659,1517)
 71 | QUAD_I16     ctrl=(808,1517) → (895,1436)
 80 | QUAD_I16     ctrl=(982,1355) → (982,1217)
 89 | QUAD_I16     ctrl=(982,970) → (661,832)
 98 | QUAD_I16     ctrl=(828,527) → (995,328)
107 | QUAD_I16     ctrl=(1094,454) → (1094,623)
116 | VLINE_I8     dy=80              → (1094,703)
118 | HLINE_I16    dx=195             → (1289,703)
121 | QUAD_I16     ctrl=(1289,441) → (1087,221)
130 | QUAD_I16     ctrl=(1175,109) → (1293,0)
139 | HLINE_I16    dx=-268            → (1025,0)
142 | CLOSE       
143 | MOVE_I16     dx=-159  dy=202    → (866,202)
148 | QUAD_I16     ctrl=(670,425) → (475,790)
157 | QUAD_I16     ctrl=(254,691) → (254,478)
166 | QUAD_I16     ctrl=(254,324) → (356,217)
175 | QUAD_I16     ctrl=(458,111) → (606,111)
184 | QUAD_I16     ctrl=(718,111) → (866,202)
193 | CLOSE       
194 | MOVE_I16     dx=-279  dy=754    → (587,956)
199 | QUAD_I16     ctrl=(797,1041) → (797,1213)
208 | QUAD_I16     ctrl=(797,1369) → (658,1369)
217 | QUAD_I16     ctrl=(509,1369) → (509,1205)
226 | QUAD_I16     ctrl=(509,1105) → (587,956)
235 | CLOSE       
236 | END         
```

</details>

### * (U+002A, glyph 13)

**Left**: TTF-VM | **Right**: stb_truetype

![* comparison](compare/glyph_002A.png)

- **Bounding box**: (141, 262) → (1055, 1125) font units
- **Advance**: 1196 font units
- **LSB**: 141 font units
- **Bytecode**: 142 bytes
- **Rendered**: 23×22 px → 184×176 (upscaled)
- **stb_truetype**: 20×18 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=495   dy=1125   → (495,1125)
  5 | HLINE_I16    dx=208             → (703,1125)
  8 | LINE_I16     dx=-48   dy=-360   → (655,765)
 13 | QUAD_I8      ctrl=(631,778) → (599,778)
 18 | QUAD_I8      ctrl=(569,779) → (546,765)
 23 | LINE_I16     dx=-51   dy=360    → (495,1125)
 28 | CLOSE       
 29 | MOVE_I16     dx=-354  dy=-403   → (141,722)
 34 | LINE_I8      dx=0    dy=0      → (141,722)
 37 | LINE_I16     dx=358   dy=-63    → (499,659)
 42 | LINE_I8      dx=5    dy=53     → (504,712)
 45 | LINE_I8      dx=29   dy=49     → (533,761)
 48 | LINE_I16     dx=-328  dy=158    → (205,919)
 53 | LINE_I8      dx=-32  dy=-100   → (173,819)
 56 | CLOSE       
 57 | MOVE_I16     dx=818   dy=99     → (991,918)
 62 | LINE_I8      dx=0    dy=0      → (991,918)
 65 | LINE_I16     dx=-326  dy=-161   → (665,757)
 70 | LINE_I8      dx=27   dy=-46    → (692,711)
 73 | LINE_I8      dx=6    dy=-57    → (698,654)
 76 | LINE_I16     dx=357   dy=66     → (1055,720)
 81 | LINE_I8      dx=-32  dy=98     → (1023,818)
 84 | CLOSE       
 85 | MOVE_I16     dx=-75   dy=-435   → (948,383)
 90 | LINE_I8      dx=0    dy=0      → (948,383)
 93 | LINE_I16     dx=-254  dy=261    → (694,644)
 98 | LINE_I8      dx=-35  dy=-40    → (659,604)
101 | LINE_I8      dx=-53  dy=-22    → (606,582)
104 | LINE_I16     dx=174   dy=-320   → (780,262)
109 | LINE_I8      dx=83   dy=59     → (863,321)
112 | CLOSE       
113 | MOVE_I16     dx=-441  dy=-59    → (422,262)
118 | LINE_I8      dx=0    dy=0      → (422,262)
121 | LINE_I16     dx=170   dy=321    → (592,583)
126 | LINE_I8      dx=-49  dy=21     → (543,604)
129 | LINE_I8      dx=-39  dy=42     → (504,646)
132 | LINE_I16     dx=-250  dy=-263   → (254,383)
137 | LINE_I8      dx=85   dy=-62    → (339,321)
140 | CLOSE       
141 | END         
```

</details>

### ( (U+0028, glyph 11)

**Left**: TTF-VM | **Right**: stb_truetype

![( comparison](compare/glyph_0028.png)

- **Bounding box**: (131, -296) → (600, 1579) font units
- **Advance**: 682 font units
- **LSB**: 131 font units
- **Bytecode**: 85 bytes
- **Rendered**: 13×45 px → 104×360 (upscaled)
- **stb_truetype**: 11×40 px (offset 2,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=600   dy=-160   → (600,-160)
  5 | VLINE_I16    dy=-136            → (600,-296)
  8 | QUAD_I16     ctrl=(384,-149) → (257,103)
 17 | QUAD_I16     ctrl=(131,356) → (131,642)
 26 | QUAD_I16     ctrl=(131,927) → (257,1179)
 35 | QUAD_I16     ctrl=(384,1432) → (600,1579)
 44 | VLINE_I16    dy=-136            → (600,1443)
 47 | QUAD_I16     ctrl=(453,1283) → (390,1099)
 56 | QUAD_I16     ctrl=(328,915) → (328,642)
 65 | QUAD_I16     ctrl=(328,368) → (390,184)
 74 | QUAD_I16     ctrl=(453,0) → (600,-160)
 83 | CLOSE       
 84 | END         
```

</details>

### ) (U+0029, glyph 12)

**Left**: TTF-VM | **Right**: stb_truetype

![) comparison](compare/glyph_0029.png)

- **Bounding box**: (82, -296) → (551, 1579) font units
- **Advance**: 682 font units
- **LSB**: 82 font units
- **Bytecode**: 85 bytes
- **Rendered**: 12×45 px → 96×360 (upscaled)
- **stb_truetype**: 11×40 px (offset 1,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=82    dy=1443   → (82,1443)
  5 | VLINE_I16    dy=136             → (82,1579)
  8 | QUAD_I16     ctrl=(298,1432) → (424,1179)
 17 | QUAD_I16     ctrl=(551,927) → (551,642)
 26 | QUAD_I16     ctrl=(551,356) → (424,103)
 35 | QUAD_I16     ctrl=(298,-149) → (82,-296)
 44 | VLINE_I16    dy=136             → (82,-160)
 47 | QUAD_I16     ctrl=(229,0) → (291,184)
 56 | QUAD_I16     ctrl=(353,369) → (353,642)
 65 | QUAD_I16     ctrl=(353,915) → (291,1099)
 74 | QUAD_I16     ctrl=(229,1283) → (82,1443)
 83 | CLOSE       
 84 | END         
```

</details>

### - (U+002D, glyph 16)

**Left**: TTF-VM | **Right**: stb_truetype

![- comparison](compare/glyph_002D.png)

- **Bounding box**: (104, 518) → (1092, 666) font units
- **Advance**: 1196 font units
- **LSB**: 104 font units
- **Bytecode**: 19 bytes
- **Rendered**: 25×5 px → 200×40 (upscaled)
- **stb_truetype**: 21×4 px (offset 2,-14)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=104   dy=518    → (104,518)
  5 | VLINE_I16    dy=148             → (104,666)
  8 | HLINE_I16    dx=988             → (1092,666)
 11 | VLINE_I16    dy=-148            → (1092,518)
 14 | HLINE_I16    dx=-988            → (104,518)
 17 | CLOSE       
 18 | END         
```

</details>

### _ (U+005F, glyph 66)

**Left**: TTF-VM | **Right**: stb_truetype

![_ comparison](compare/glyph_005F.png)

- **Bounding box**: (0, -148) → (1139, 0) font units
- **Advance**: 1139 font units
- **LSB**: 0 font units
- **Bytecode**: 19 bytes
- **Rendered**: 28×5 px → 224×40 (upscaled)
- **stb_truetype**: 24×4 px (offset 0,0)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=0     dy=-148   → (0,-148)
  5 | VLINE_I16    dy=148             → (0,0)
  8 | HLINE_I16    dx=1139            → (1139,0)
 11 | VLINE_I16    dy=-148            → (1139,-148)
 14 | HLINE_I16    dx=-1139           → (0,-148)
 17 | CLOSE       
 18 | END         
```

</details>

### + (U+002B, glyph 14)

**Left**: TTF-VM | **Right**: stb_truetype

![+ comparison](compare/glyph_002B.png)

- **Bounding box**: (104, 99) → (1091, 1086) font units
- **Advance**: 1196 font units
- **LSB**: 104 font units
- **Bytecode**: 43 bytes
- **Rendered**: 25×25 px → 200×200 (upscaled)
- **stb_truetype**: 21×21 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=523   dy=99     → (523,99)
  5 | VLINE_I16    dy=419             → (523,518)
  8 | HLINE_I16    dx=-419            → (104,518)
 11 | VLINE_I16    dy=148             → (104,666)
 14 | HLINE_I16    dx=419             → (523,666)
 17 | VLINE_I16    dy=420             → (523,1086)
 20 | HLINE_I16    dx=148             → (671,1086)
 23 | VLINE_I16    dy=-420            → (671,666)
 26 | HLINE_I16    dx=420             → (1091,666)
 29 | VLINE_I16    dy=-148            → (1091,518)
 32 | HLINE_I16    dx=-420            → (671,518)
 35 | VLINE_I16    dy=-419            → (671,99)
 38 | HLINE_I16    dx=-148            → (523,99)
 41 | CLOSE       
 42 | END         
```

</details>

### = (U+003D, glyph 32)

**Left**: TTF-VM | **Right**: stb_truetype

![= comparison](compare/glyph_003D.png)

- **Bounding box**: (30, 294) → (1166, 890) font units
- **Advance**: 1196 font units
- **LSB**: 30 font units
- **Bytecode**: 37 bytes
- **Rendered**: 28×15 px → 224×120 (upscaled)
- **stb_truetype**: 24×14 px (offset 0,-19)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=30    dy=294    → (30,294)
  5 | VLINE_I16    dy=170             → (30,464)
  8 | HLINE_I16    dx=1136            → (1166,464)
 11 | VLINE_I16    dy=-170            → (1166,294)
 14 | HLINE_I16    dx=-1136           → (30,294)
 17 | CLOSE       
 18 | MOVE_I16     dx=0     dy=426    → (30,720)
 23 | LINE_I8      dx=0    dy=0      → (30,720)
 26 | HLINE_I16    dx=1136            → (1166,720)
 29 | VLINE_I16    dy=170             → (1166,890)
 32 | HLINE_I16    dx=-1136           → (30,890)
 35 | CLOSE       
 36 | END         
```

</details>

### { (U+007B, glyph 94)

**Left**: TTF-VM | **Right**: stb_truetype

![{ comparison](compare/glyph_007B.png)

- **Bounding box**: (25, -296) → (568, 1579) font units
- **Advance**: 684 font units
- **LSB**: 25 font units
- **Bytecode**: 192 bytes
- **Rendered**: 14×45 px → 112×360 (upscaled)
- **stb_truetype**: 12×40 px (offset 0,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=25    dy=716    → (25,716)
  5 | HLINE_I8     dx=61              → (86,716)
  7 | QUAD_I16     ctrl=(239,716) → (239,877)
 16 | QUAD_I16     ctrl=(239,945) → (223,1017)
 25 | LINE_I8      dx=-19  dy=87     → (204,1104)
 28 | QUAD_I16     ctrl=(185,1190) → (185,1271)
 37 | QUAD_I16     ctrl=(185,1410) → (290,1494)
 46 | QUAD_I16     ctrl=(395,1579) → (568,1579)
 55 | VLINE_I16    dy=-148            → (568,1431)
 58 | HLINE_I8     dx=-53             → (515,1431)
 60 | QUAD_I8      ctrl=(447,1431) → (402,1395)
 65 | QUAD_I8      ctrl=(357,1360) → (357,1306)
 70 | QUAD_I8      ctrl=(357,1284) → (370,1212)
 75 | LINE_I8      dx=17   dy=-102   → (387,1110)
 78 | QUAD_I16     ctrl=(398,1044) → (398,955)
 87 | QUAD_I16     ctrl=(398,766) → (251,642)
 96 | QUAD_I16     ctrl=(398,517) → (398,328)
105 | QUAD_I16     ctrl=(398,239) → (387,173)
114 | LINE_I8      dx=-17  dy=-102   → (370,71)
117 | QUAD_I8      ctrl=(357,-1) → (357,-24)
122 | QUAD_I8      ctrl=(357,-77) → (402,-112)
127 | QUAD_I8      ctrl=(448,-148) → (515,-148)
132 | HLINE_I8     dx=53              → (568,-148)
134 | VLINE_I16    dy=-148            → (568,-296)
137 | QUAD_I16     ctrl=(395,-296) → (290,-211)
146 | QUAD_I16     ctrl=(185,-126) → (185,13)
155 | QUAD_I16     ctrl=(185,94) → (204,179)
164 | LINE_I8      dx=19   dy=87     → (223,266)
167 | QUAD_I16     ctrl=(239,338) → (239,408)
176 | QUAD_I16     ctrl=(239,568) → (86,568)
185 | HLINE_I8     dx=-61             → (25,568)
187 | VLINE_I16    dy=148             → (25,716)
190 | CLOSE       
191 | END         
```

</details>

### } (U+007D, glyph 96)

**Left**: TTF-VM | **Right**: stb_truetype

![} comparison](compare/glyph_007D.png)

- **Bounding box**: (116, -296) → (659, 1579) font units
- **Advance**: 684 font units
- **LSB**: 116 font units
- **Bytecode**: 192 bytes
- **Rendered**: 14×45 px → 112×360 (upscaled)
- **stb_truetype**: 12×40 px (offset 2,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=659   dy=568    → (659,568)
  5 | HLINE_I8     dx=-62             → (597,568)
  7 | QUAD_I16     ctrl=(445,568) → (445,406)
 16 | QUAD_I16     ctrl=(445,338) → (460,266)
 25 | LINE_I8      dx=20   dy=-87    → (480,179)
 28 | QUAD_I16     ctrl=(499,94) → (499,12)
 37 | QUAD_I16     ctrl=(499,-127) → (393,-211)
 46 | QUAD_I16     ctrl=(288,-296) → (116,-296)
 55 | VLINE_I16    dy=148             → (116,-148)
 58 | HLINE_I8     dx=52              → (168,-148)
 60 | QUAD_I8      ctrl=(236,-148) → (281,-112)
 65 | QUAD_I8      ctrl=(326,-77) → (326,-23)
 70 | QUAD_I8      ctrl=(326,-1) → (314,71)
 75 | LINE_I8      dx=-18  dy=102    → (296,173)
 78 | QUAD_I16     ctrl=(285,240) → (285,328)
 87 | QUAD_I16     ctrl=(285,517) → (432,642)
 96 | QUAD_I16     ctrl=(285,766) → (285,955)
105 | QUAD_I16     ctrl=(285,1044) → (296,1110)
114 | LINE_I8      dx=18   dy=102    → (314,1212)
117 | QUAD_I8      ctrl=(326,1284) → (326,1308)
122 | QUAD_I8      ctrl=(326,1360) → (280,1395)
127 | QUAD_I8      ctrl=(235,1431) → (168,1431)
132 | HLINE_I8     dx=-52             → (116,1431)
134 | VLINE_I16    dy=148             → (116,1579)
137 | QUAD_I16     ctrl=(288,1579) → (393,1494)
146 | QUAD_I16     ctrl=(499,1410) → (499,1270)
155 | QUAD_I16     ctrl=(499,1190) → (480,1104)
164 | LINE_I8      dx=-20  dy=-87    → (460,1017)
167 | QUAD_I16     ctrl=(445,945) → (445,876)
176 | QUAD_I16     ctrl=(445,716) → (597,716)
185 | HLINE_I8     dx=62              → (659,716)
187 | VLINE_I16    dy=-148            → (659,568)
190 | CLOSE       
191 | END         
```

</details>

### [ (U+005B, glyph 62)

**Left**: TTF-VM | **Right**: stb_truetype

![[ comparison](compare/glyph_005B.png)

- **Bounding box**: (110, -296) → (505, 1579) font units
- **Advance**: 569 font units
- **LSB**: 110 font units
- **Bytecode**: 31 bytes
- **Rendered**: 11×45 px → 88×360 (upscaled)
- **stb_truetype**: 9×40 px (offset 2,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=110   dy=-296   → (110,-296)
  5 | VLINE_I16    dy=1875            → (110,1579)
  8 | HLINE_I16    dx=395             → (505,1579)
 11 | VLINE_I16    dy=-148            → (505,1431)
 14 | HLINE_I16    dx=-222            → (283,1431)
 17 | VLINE_I16    dy=-1579           → (283,-148)
 20 | HLINE_I16    dx=222             → (505,-148)
 23 | VLINE_I16    dy=-148            → (505,-296)
 26 | HLINE_I16    dx=-395            → (110,-296)
 29 | CLOSE       
 30 | END         
```

</details>

### ] (U+005D, glyph 64)

**Left**: TTF-VM | **Right**: stb_truetype

![] comparison](compare/glyph_005D.png)

- **Bounding box**: (64, -296) → (459, 1579) font units
- **Advance**: 569 font units
- **LSB**: 64 font units
- **Bytecode**: 31 bytes
- **Rendered**: 11×45 px → 88×360 (upscaled)
- **stb_truetype**: 9×40 px (offset 1,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=459   dy=1579   → (459,1579)
  5 | VLINE_I16    dy=-1875           → (459,-296)
  8 | HLINE_I16    dx=-395            → (64,-296)
 11 | VLINE_I16    dy=148             → (64,-148)
 14 | HLINE_I16    dx=222             → (286,-148)
 17 | VLINE_I16    dy=1579            → (286,1431)
 20 | HLINE_I16    dx=-222            → (64,1431)
 23 | VLINE_I16    dy=148             → (64,1579)
 26 | HLINE_I16    dx=395             → (459,1579)
 29 | CLOSE       
 30 | END         
```

</details>

### | (U+007C, glyph 95)

**Left**: TTF-VM | **Right**: stb_truetype

![| comparison](compare/glyph_007C.png)

- **Bounding box**: (187, -296) → (345, 1579) font units
- **Advance**: 532 font units
- **LSB**: 187 font units
- **Bytecode**: 19 bytes
- **Rendered**: 5×45 px → 40×360 (upscaled)
- **stb_truetype**: 4×40 px (offset 3,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=187   dy=-296   → (187,-296)
  5 | VLINE_I16    dy=1875            → (187,1579)
  8 | HLINE_I16    dx=158             → (345,1579)
 11 | VLINE_I16    dy=-1875           → (345,-296)
 14 | HLINE_I16    dx=-158            → (187,-296)
 17 | CLOSE       
 18 | END         
```

</details>

### \ (U+005C, glyph 63)

**Left**: TTF-VM | **Right**: stb_truetype

![\ comparison](compare/glyph_005C.png)

- **Bounding box**: (0, -140) → (569, 1430) font units
- **Advance**: 569 font units
- **LSB**: 0 font units
- **Bytecode**: 23 bytes
- **Rendered**: 15×38 px → 120×304 (upscaled)
- **stb_truetype**: 12×32 px (offset 0,-29)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=569   dy=-140   → (569,-140)
  5 | HLINE_I16    dx=-155            → (414,-140)
  8 | LINE_I16     dx=-414  dy=1570   → (0,1430)
 13 | HLINE_I16    dx=155             → (155,1430)
 16 | LINE_I16     dx=414   dy=-1570  → (569,-140)
 21 | CLOSE       
 22 | END         
```

</details>

### / (U+002F, glyph 18)

**Left**: TTF-VM | **Right**: stb_truetype

![/ comparison](compare/glyph_002F.png)

- **Bounding box**: (0, -140) → (569, 1480) font units
- **Advance**: 569 font units
- **LSB**: 0 font units
- **Bytecode**: 23 bytes
- **Rendered**: 15×39 px → 120×312 (upscaled)
- **stb_truetype**: 12×34 px (offset 0,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=0     dy=-140   → (0,-140)
  5 | LINE_I16     dx=414   dy=1620   → (414,1480)
 10 | HLINE_I16    dx=155             → (569,1480)
 13 | LINE_I16     dx=-414  dy=-1620  → (155,-140)
 18 | HLINE_I16    dx=-155            → (0,-140)
 21 | CLOSE       
 22 | END         
```

</details>

### < (U+003C, glyph 31)

**Left**: TTF-VM | **Right**: stb_truetype

![< comparison](compare/glyph_003C.png)

- **Bounding box**: (104, 99) → (1091, 1086) font units
- **Advance**: 1196 font units
- **LSB**: 104 font units
- **Bytecode**: 35 bytes
- **Rendered**: 25×25 px → 200×200 (upscaled)
- **stb_truetype**: 21×21 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=1091  dy=99     → (1091,99)
  5 | LINE_I16     dx=-987  dy=493    → (104,592)
 10 | LINE_I16     dx=987   dy=494    → (1091,1086)
 15 | VLINE_I16    dy=-166            → (1091,920)
 18 | LINE_I16     dx=-654  dy=-327   → (437,593)
 23 | VLINE_I8     dy=-2              → (437,591)
 25 | LINE_I16     dx=654   dy=-327   → (1091,264)
 30 | VLINE_I16    dy=-165            → (1091,99)
 33 | CLOSE       
 34 | END         
```

</details>

### > (U+003E, glyph 33)

**Left**: TTF-VM | **Right**: stb_truetype

![> comparison](compare/glyph_003E.png)

- **Bounding box**: (104, 99) → (1091, 1086) font units
- **Advance**: 1196 font units
- **LSB**: 104 font units
- **Bytecode**: 35 bytes
- **Rendered**: 25×25 px → 200×200 (upscaled)
- **stb_truetype**: 21×21 px (offset 2,-23)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=104   dy=1086   → (104,1086)
  5 | LINE_I16     dx=987   dy=-494   → (1091,592)
 10 | LINE_I16     dx=-987  dy=-493   → (104,99)
 15 | VLINE_I16    dy=165             → (104,264)
 18 | LINE_I16     dx=654   dy=327    → (758,591)
 23 | VLINE_I8     dy=2               → (758,593)
 25 | LINE_I16     dx=-654  dy=327    → (104,920)
 30 | VLINE_I16    dy=166             → (104,1086)
 33 | CLOSE       
 34 | END         
```

</details>

## Compound / Accented Characters

### é (U+00E9, glyph 171)

**Left**: TTF-VM | **Right**: stb_truetype

![é comparison](compare/glyph_00E9.png)

- **Bounding box**: (86, -25) → (1019, 1604) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 137 bytes
- **Rendered**: 23×40 px → 184×320 (upscaled)
- **stb_truetype**: 20×34 px (offset 1,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=818   dy=660    → (818,660)
  5 | QUAD_I16     ctrl=(818,963) → (573,963)
 14 | QUAD_I16     ctrl=(320,963) → (296,660)
 23 | HLINE_I16    dx=522             → (818,660)
 26 | CLOSE       
 27 | MOVE_I16     dx=195   dy=-469   → (1013,191)
 32 | VLINE_I16    dy=-156            → (1013,35)
 35 | QUAD_I16     ctrl=(819,-25) → (636,-25)
 44 | QUAD_I16     ctrl=(385,-25) → (235,133)
 53 | QUAD_I16     ctrl=(86,291) → (86,556)
 62 | QUAD_I16     ctrl=(86,810) → (218,960)
 71 | QUAD_I16     ctrl=(351,1110) → (576,1110)
 80 | QUAD_I16     ctrl=(1019,1110) → (1019,573)
 89 | LINE_I8      dx=-1   dy=-61    → (1018,512)
 92 | HLINE_I16    dx=-725            → (293,512)
 95 | QUAD_I16     ctrl=(321,125) → (682,125)
104 | QUAD_I16     ctrl=(838,125) → (1013,191)
113 | CLOSE       
114 | MOVE_I16     dx=-591  dy=1092   → (422,1283)
119 | LINE_I16     dx=241   dy=321    → (663,1604)
124 | HLINE_I16    dx=228             → (891,1604)
127 | LINE_I16     dx=-321  dy=-321   → (570,1283)
132 | HLINE_I16    dx=-148            → (422,1283)
135 | CLOSE       
136 | END         
```

</details>

### è (U+00E8, glyph 170)

**Left**: TTF-VM | **Right**: stb_truetype

![è comparison](compare/glyph_00E8.png)

- **Bounding box**: (86, -25) → (1019, 1604) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 137 bytes
- **Rendered**: 23×40 px → 184×320 (upscaled)
- **stb_truetype**: 20×34 px (offset 1,-33)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=818   dy=660    → (818,660)
  5 | QUAD_I16     ctrl=(818,963) → (573,963)
 14 | QUAD_I16     ctrl=(320,963) → (296,660)
 23 | HLINE_I16    dx=522             → (818,660)
 26 | CLOSE       
 27 | MOVE_I16     dx=195   dy=-469   → (1013,191)
 32 | VLINE_I16    dy=-156            → (1013,35)
 35 | QUAD_I16     ctrl=(819,-25) → (636,-25)
 44 | QUAD_I16     ctrl=(385,-25) → (235,133)
 53 | QUAD_I16     ctrl=(86,291) → (86,556)
 62 | QUAD_I16     ctrl=(86,810) → (218,960)
 71 | QUAD_I16     ctrl=(351,1110) → (576,1110)
 80 | QUAD_I16     ctrl=(1019,1110) → (1019,573)
 89 | LINE_I8      dx=-1   dy=-61    → (1018,512)
 92 | HLINE_I16    dx=-725            → (293,512)
 95 | QUAD_I16     ctrl=(321,125) → (682,125)
104 | QUAD_I16     ctrl=(838,125) → (1013,191)
113 | CLOSE       
114 | MOVE_I16     dx=-295  dy=1092   → (718,1283)
119 | HLINE_I16    dx=-148            → (570,1283)
122 | LINE_I16     dx=-321  dy=321    → (249,1604)
127 | HLINE_I16    dx=228             → (477,1604)
130 | LINE_I16     dx=241   dy=-321   → (718,1283)
135 | CLOSE       
136 | END         
```

</details>

### ü (U+00FC, glyph 190)

**Left**: TTF-VM | **Right**: stb_truetype

![ü comparison](compare/glyph_00FC.png)

- **Bounding box**: (142, -25) → (984, 1466) font units
- **Advance**: 1139 font units
- **LSB**: 142 font units
- **Bytecode**: 108 bytes
- **Rendered**: 21×36 px → 168×288 (upscaled)
- **stb_truetype**: 18×31 px (offset 2,-30)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=0      → (787,0)
  5 | VLINE_I16    dy=203             → (787,203)
  8 | QUAD_I16     ctrl=(631,-25) → (420,-25)
 17 | QUAD_I16     ctrl=(142,-25) → (142,306)
 26 | VLINE_I16    dy=780             → (142,1086)
 29 | HLINE_I16    dx=197             → (339,1086)
 32 | VLINE_I16    dy=-716            → (339,370)
 35 | QUAD_I16     ctrl=(339,239) → (366,192)
 44 | QUAD_I8      ctrl=(394,145) → (471,145)
 49 | QUAD_I16     ctrl=(638,145) → (787,382)
 58 | VLINE_I16    dy=704             → (787,1086)
 61 | HLINE_I16    dx=197             → (984,1086)
 64 | VLINE_I16    dy=-1086           → (984,0)
 67 | HLINE_I16    dx=-197            → (787,0)
 70 | CLOSE       
 71 | MOVE_I16     dx=-508  dy=1293   → (279,1293)
 76 | LINE_I8      dx=0    dy=0      → (279,1293)
 79 | HLINE_I16    dx=173             → (452,1293)
 82 | VLINE_I16    dy=173             → (452,1466)
 85 | HLINE_I16    dx=-173            → (279,1466)
 88 | CLOSE       
 89 | MOVE_I16     dx=395   dy=-173   → (674,1293)
 94 | LINE_I8      dx=0    dy=0      → (674,1293)
 97 | HLINE_I16    dx=173             → (847,1293)
100 | VLINE_I16    dy=173             → (847,1466)
103 | HLINE_I16    dx=-173            → (674,1466)
106 | CLOSE       
107 | END         
```

</details>

### ö (U+00F6, glyph 184)

**Left**: TTF-VM | **Right**: stb_truetype

![ö comparison](compare/glyph_00F6.png)

- **Bounding box**: (86, -25) → (1052, 1466) font units
- **Advance**: 1139 font units
- **LSB**: 86 font units
- **Bytecode**: 157 bytes
- **Rendered**: 24×36 px → 192×288 (upscaled)
- **stb_truetype**: 21×31 px (offset 1,-30)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=562   dy=-25    → (562,-25)
  5 | QUAD_I16     ctrl=(343,-25) → (214,129)
 14 | QUAD_I16     ctrl=(86,283) → (86,543)
 23 | QUAD_I16     ctrl=(86,806) → (215,958)
 32 | QUAD_I16     ctrl=(345,1110) → (569,1110)
 41 | QUAD_I16     ctrl=(792,1110) → (922,958)
 50 | QUAD_I16     ctrl=(1052,807) → (1052,545)
 59 | QUAD_I16     ctrl=(1052,277) → (922,126)
 68 | QUAD_I16     ctrl=(792,-25) → (562,-25)
 77 | CLOSE       
 78 | MOVE_I16     dx=3     dy=148    → (565,123)
 83 | QUAD_I16     ctrl=(839,123) → (839,548)
 92 | QUAD_I16     ctrl=(839,962) → (569,962)
101 | QUAD_I16     ctrl=(299,962) → (299,543)
110 | QUAD_I16     ctrl=(299,123) → (565,123)
119 | CLOSE       
120 | MOVE_I16     dx=-280  dy=1170   → (285,1293)
125 | LINE_I8      dx=0    dy=0      → (285,1293)
128 | HLINE_I16    dx=173             → (458,1293)
131 | VLINE_I16    dy=173             → (458,1466)
134 | HLINE_I16    dx=-173            → (285,1466)
137 | CLOSE       
138 | MOVE_I16     dx=395   dy=-173   → (680,1293)
143 | LINE_I8      dx=0    dy=0      → (680,1293)
146 | HLINE_I16    dx=173             → (853,1293)
149 | VLINE_I16    dy=173             → (853,1466)
152 | HLINE_I16    dx=-173            → (680,1466)
155 | CLOSE       
156 | END         
```

</details>

### ä (U+00E4, glyph 166)

**Left**: TTF-VM | **Right**: stb_truetype

![ä comparison](compare/glyph_00E4.png)

- **Bounding box**: (95, -25) → (1098, 1466) font units
- **Advance**: 1139 font units
- **LSB**: 95 font units
- **Bytecode**: 207 bytes
- **Rendered**: 25×36 px → 200×288 (upscaled)
- **stb_truetype**: 22×31 px (offset 1,-30)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=774   dy=138    → (774,138)
  5 | QUAD_I16     ctrl=(596,-25) → (416,-25)
 14 | QUAD_I16     ctrl=(273,-25) → (184,58)
 23 | QUAD_I16     ctrl=(95,141) → (95,274)
 32 | QUAD_I16     ctrl=(95,642) → (699,642)
 41 | HLINE_I8     dx=46              → (745,642)
 43 | VLINE_I16    dy=131             → (745,773)
 46 | QUAD_I16     ctrl=(745,962) → (538,962)
 55 | QUAD_I16     ctrl=(369,962) → (189,866)
 64 | VLINE_I16    dy=163             → (189,1029)
 67 | QUAD_I16     ctrl=(388,1110) → (572,1110)
 76 | QUAD_I16     ctrl=(766,1110) → (854,1029)
 85 | QUAD_I16     ctrl=(942,949) → (942,773)
 94 | VLINE_I16    dy=-492            → (942,281)
 97 | QUAD_I16     ctrl=(942,112) → (1046,112)
106 | QUAD_I8      ctrl=(1059,112) → (1084,116)
111 | LINE_I8      dx=14   dy=-109   → (1098,7)
114 | QUAD_I16     ctrl=(1030,-25) → (949,-25)
123 | QUAD_I16     ctrl=(812,-25) → (774,138)
132 | CLOSE       
133 | MOVE_I8      dx=-29  dy=107    → (745,245)
136 | VLINE_I16    dy=281             → (745,526)
139 | LINE_I8      dx=-65  dy=2      → (680,528)
142 | QUAD_I16     ctrl=(299,528) → (299,308)
151 | QUAD_I16     ctrl=(299,136) → (482,136)
160 | QUAD_I16     ctrl=(611,136) → (745,245)
169 | CLOSE       
170 | MOVE_I16     dx=-469  dy=1048   → (276,1293)
175 | LINE_I8      dx=0    dy=0      → (276,1293)
178 | HLINE_I16    dx=173             → (449,1293)
181 | VLINE_I16    dy=173             → (449,1466)
184 | HLINE_I16    dx=-173            → (276,1466)
187 | CLOSE       
188 | MOVE_I16     dx=395   dy=-173   → (671,1293)
193 | LINE_I8      dx=0    dy=0      → (671,1293)
196 | HLINE_I16    dx=173             → (844,1293)
199 | VLINE_I16    dy=173             → (844,1466)
202 | HLINE_I16    dx=-173            → (671,1466)
205 | CLOSE       
206 | END         
```

</details>

### ñ (U+00F1, glyph 179)

**Left**: TTF-VM | **Right**: stb_truetype

![ñ comparison](compare/glyph_00F1.png)

- **Bounding box**: (154, 0) → (997, 1527) font units
- **Advance**: 1139 font units
- **LSB**: 154 font units
- **Bytecode**: 118 bytes
- **Rendered**: 21×37 px → 168×296 (upscaled)
- **stb_truetype**: 18×31 px (offset 3,-31)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=154   dy=0      → (154,0)
  5 | VLINE_I16    dy=1086            → (154,1086)
  8 | HLINE_I16    dx=197             → (351,1086)
 11 | VLINE_I16    dy=-204            → (351,882)
 14 | QUAD_I16     ctrl=(508,1110) → (718,1110)
 23 | QUAD_I16     ctrl=(997,1110) → (997,780)
 32 | VLINE_I16    dy=-780            → (997,0)
 35 | HLINE_I16    dx=-198            → (799,0)
 38 | VLINE_I16    dy=716             → (799,716)
 41 | QUAD_I16     ctrl=(799,847) → (771,894)
 50 | QUAD_I8      ctrl=(744,941) → (668,941)
 55 | QUAD_I16     ctrl=(501,941) → (351,703)
 64 | VLINE_I16    dy=-703            → (351,0)
 67 | HLINE_I16    dx=-197            → (154,0)
 70 | CLOSE       
 71 | MOVE_I16     dx=75    dy=1293   → (229,1293)
 76 | LINE_I8      dx=0    dy=0      → (229,1293)
 79 | HLINE_I8     dx=123             → (352,1293)
 81 | LINE_I8      dx=77   dy=110    → (429,1403)
 84 | LINE_I8      dx=86   dy=-34    → (515,1369)
 87 | LINE_I8      dx=60   dy=-37    → (575,1332)
 90 | LINE_I16     dx=135   dy=-39    → (710,1293)
 95 | LINE_I16     dx=185   dy=234    → (895,1527)
100 | HLINE_I8     dx=-123            → (772,1527)
102 | LINE_I8      dx=-77  dy=-110   → (695,1417)
105 | LINE_I8      dx=-86  dy=35     → (609,1452)
108 | LINE_I8      dx=-60  dy=37     → (549,1489)
111 | LINE_I16     dx=-135  dy=38     → (414,1527)
116 | CLOSE       
117 | END         
```

</details>

### É (U+00C9, glyph 139)

**Left**: TTF-VM | **Right**: stb_truetype

![É comparison](compare/glyph_00C9.png)

- **Bounding box**: (190, 0) → (1307, 1935) font units
- **Advance**: 1366 font units
- **LSB**: 190 font units
- **Bytecode**: 63 bytes
- **Rendered**: 28×47 px → 224×376 (upscaled)
- **stb_truetype**: 24×40 px (offset 3,-40)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=190   dy=0      → (190,0)
  5 | VLINE_I16    dy=1480            → (190,1480)
  8 | HLINE_I16    dx=1073            → (1263,1480)
 11 | VLINE_I16    dy=-157            → (1263,1323)
 14 | HLINE_I16    dx=-863            → (400,1323)
 17 | VLINE_I16    dy=-475            → (400,848)
 20 | HLINE_I16    dx=764             → (1164,848)
 23 | VLINE_I16    dy=-155            → (1164,693)
 26 | HLINE_I16    dx=-764            → (400,693)
 29 | VLINE_I16    dy=-536            → (400,157)
 32 | HLINE_I16    dx=907             → (1307,157)
 35 | VLINE_I16    dy=-157            → (1307,0)
 38 | HLINE_I16    dx=-1117           → (190,0)
 41 | CLOSE       
 42 | MOVE_I16     dx=407   dy=1614   → (597,1614)
 47 | LINE_I8      dx=0    dy=0      → (597,1614)
 50 | HLINE_I16    dx=148             → (745,1614)
 53 | LINE_I16     dx=321   dy=321    → (1066,1935)
 58 | HLINE_I16    dx=-228            → (838,1935)
 61 | CLOSE       
 62 | END         
```

</details>

### Ö (U+00D6, glyph 152)

**Left**: TTF-VM | **Right**: stb_truetype

![Ö comparison](compare/glyph_00D6.png)

- **Bounding box**: (93, -37) → (1501, 1807) font units
- **Advance**: 1593 font units
- **LSB**: 93 font units
- **Bytecode**: 193 bytes
- **Rendered**: 35×45 px → 280×360 (upscaled)
- **stb_truetype**: 30×38 px (offset 1,-37)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=787   dy=-37    → (787,-37)
  5 | QUAD_I16     ctrl=(474,-37) → (283,176)
 14 | QUAD_I16     ctrl=(93,389) → (93,740)
 23 | QUAD_I16     ctrl=(93,1095) → (284,1306)
 32 | QUAD_I16     ctrl=(476,1517) → (797,1517)
 41 | QUAD_I16     ctrl=(1117,1517) → (1309,1306)
 50 | QUAD_I16     ctrl=(1501,1095) → (1501,743)
 59 | QUAD_I16     ctrl=(1501,383) → (1309,173)
 68 | QUAD_I16     ctrl=(1117,-37) → (787,-37)
 77 | CLOSE       
 78 | MOVE_I16     dx=3     dy=157    → (790,120)
 83 | QUAD_I16     ctrl=(1023,120) → (1149,282)
 92 | QUAD_I16     ctrl=(1276,445) → (1276,743)
101 | QUAD_I16     ctrl=(1276,1034) → (1149,1197)
110 | QUAD_I16     ctrl=(1023,1360) → (797,1360)
119 | QUAD_I16     ctrl=(570,1360) → (444,1197)
128 | QUAD_I16     ctrl=(318,1034) → (318,740)
137 | QUAD_I16     ctrl=(318,450) → (443,285)
146 | QUAD_I16     ctrl=(569,120) → (790,120)
155 | CLOSE       
156 | MOVE_I16     dx=-278  dy=1514   → (512,1634)
161 | LINE_I8      dx=0    dy=0      → (512,1634)
164 | HLINE_I16    dx=173             → (685,1634)
167 | VLINE_I16    dy=173             → (685,1807)
170 | HLINE_I16    dx=-173            → (512,1807)
173 | CLOSE       
174 | MOVE_I16     dx=395   dy=-173   → (907,1634)
179 | LINE_I8      dx=0    dy=0      → (907,1634)
182 | HLINE_I16    dx=173             → (1080,1634)
185 | VLINE_I16    dy=173             → (1080,1807)
188 | HLINE_I16    dx=-173            → (907,1807)
191 | CLOSE       
192 | END         
```

</details>

### Ü (U+00DC, glyph 158)

**Left**: TTF-VM | **Right**: stb_truetype

![Ü comparison](compare/glyph_00DC.png)

- **Bounding box**: (166, -37) → (1312, 1807) font units
- **Advance**: 1479 font units
- **LSB**: 166 font units
- **Bytecode**: 147 bytes
- **Rendered**: 28×45 px → 224×360 (upscaled)
- **stb_truetype**: 24×38 px (offset 3,-37)

<details><summary>VM Bytecode Disassembly</summary>

```
  0 | MOVE_I16     dx=166   dy=1480   → (166,1480)
  5 | HLINE_I16    dx=210             → (376,1480)
  8 | VLINE_I16    dy=-934            → (376,546)
 11 | QUAD_I16     ctrl=(376,388) → (401,314)
 20 | QUAD_I8      ctrl=(427,241) → (499,190)
 25 | QUAD_I16     ctrl=(597,120) → (767,120)
 34 | QUAD_I16     ctrl=(967,120) → (1047,213)
 43 | QUAD_I16     ctrl=(1128,307) → (1128,539)
 52 | VLINE_I16    dy=941             → (1128,1480)
 55 | HLINE_I16    dx=184             → (1312,1480)
 58 | VLINE_I16    dy=-938            → (1312,542)
 61 | QUAD_I16     ctrl=(1312,344) → (1273,242)
 70 | QUAD_I16     ctrl=(1234,140) → (1129,64)
 79 | QUAD_I16     ctrl=(989,-37) → (755,-37)
 88 | QUAD_I16     ctrl=(448,-37) → (307,103)
 97 | QUAD_I16     ctrl=(166,243) → (166,548)
106 | VLINE_I16    dy=932             → (166,1480)
109 | CLOSE       
110 | MOVE_I16     dx=302   dy=154    → (468,1634)
115 | LINE_I8      dx=0    dy=0      → (468,1634)
118 | HLINE_I16    dx=173             → (641,1634)
121 | VLINE_I16    dy=173             → (641,1807)
124 | HLINE_I16    dx=-173            → (468,1807)
127 | CLOSE       
128 | MOVE_I16     dx=395   dy=-173   → (863,1634)
133 | LINE_I8      dx=0    dy=0      → (863,1634)
136 | HLINE_I16    dx=173             → (1036,1634)
139 | VLINE_I16    dy=173             → (1036,1807)
142 | HLINE_I16    dx=-173            → (863,1807)
145 | CLOSE       
146 | END         
```

</details>

## Rendering Comparison Summary

| Metric | Value |
|--------|------|
| Total compared pixels | 146681 |
| Differing pixels (>20 gray diff) | 58395 |
| Difference ratio | 39.81% |

> Note: pixel difference includes subpixel positioning differences between our renderer and stb_truetype. The two renderers use different scanline rasterization algorithms and may differ by ±1 pixel in edge placement. A difference ratio under 5% is considered acceptable for a v1 renderer.

