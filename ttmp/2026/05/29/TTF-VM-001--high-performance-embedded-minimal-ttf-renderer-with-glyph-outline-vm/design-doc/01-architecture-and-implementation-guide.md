---
Title: ""
Ticket: ""
Status: ""
Topics: []
DocType: ""
Intent: ""
Owners: []
RelatedFiles:
    - Path: src/main.cpp
      Note: Implementation source file
    - Path: src/rasterize.h
      Note: Implementation source file
    - Path: src/render.h
      Note: Implementation source file
    - Path: src/ttf_cmap.h
      Note: Implementation source file
    - Path: src/ttf_decode.h
      Note: Implementation source file
    - Path: src/ttf_parse.h
      Note: Implementation source file
    - Path: src/vm_compile.h
      Note: Implementation source file
    - Path: src/vm_exec.h
      Note: Implementation source file
    - Path: src/vm_ops.h
      Note: Implementation source file
    - Path: src/vm_quad.h
      Note: Implementation source file
    - Path: src/vm_types.h
      Note: Implementation source file
    - Path: ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/design-doc/01-architecture-and-implementation-guide.md
      Note: Primary design document with full architecture
ExternalSources: []
Summary: ""
LastUpdated: 0001-01-01T00:00:00Z
WhatFor: ""
WhenToUse: ""
---













# High-Performance Embedded Minimal TTF Renderer — Architecture & Implementation Guide

## Executive Summary

This document specifies the complete architecture for a minimal, high-performance TrueType font renderer that uses a **domain-specific glyph-outline virtual machine** to decode, compile, and execute glyph outlines into rasterizer-ready edge lists. Unlike general-purpose TrueType hinting VMs, this VM is purpose-built for one task: transforming glyph contour data into a compact edge buffer that a C rasterizer consumes to produce coverage masks.

The system is designed for embedded environments, game engines, and any context where you need fast glyph rendering without the complexity of FreeType or the generality of stb_truetype. The entire pipeline — from raw TTF bytes to coverage bitmap — uses fixed-point integer arithmetic on the hot path, with no floating-point in the renderer inner loop.

Key design decisions:

- **Edge-emitting VM, not pixel-drawing VM**: The VM does not rasterize. It emits edge records (`{x0, y0, x1, y1, winding}`) that the rasterizer consumes.
- **Domain-specific bytecode, not a stack machine**: No `PUSH/ADD/MUL/DUP` general arithmetic. Compact geometry opcodes with delta-encoded relative coordinates.
- **Fixed-point throughout**: 26.6 fixed-point for scaled coordinates, integer arithmetic for coverage and edge math.
- **Compile-time optimization**: Glyph outlines are compiled once into VM bytecode with optimization passes (collinear merge, I8/I16 encoding selection, compound inlining).
- **Quadratic Béziers only**: TrueType uses quadratic Bézier curves exclusively. No cubic support needed.

---

## Problem Statement and Scope

### The problem

Rendering text from TrueType fonts is surprisingly complex. A production renderer must:

1. Parse the binary TTF file format (offset tables, table directories, binary-encoded glyph data).
2. Map Unicode codepoints to glyph indices via the `cmap` table.
3. Decode glyph outlines from the `glyf` table (simple glyphs with on-curve and off-curve points, compound glyphs with transforms and component references).
4. Scale outlines from font units (typically 1000–2048 units per em) to pixel coordinates.
5. Flatten quadratic Bézier curves into line segments suitable for scan conversion.
6. Compute pixel coverage (anti-aliased alpha values) using a scanline rasterizer.
7. Handle compound glyphs (accented characters, ligature components) with 2×2 affine transforms.

Existing solutions carry significant baggage:

- **FreeType**: ~100K lines of code, full hinting VM, multiple renderer backends, callback-driven architecture. Overkill for embedded use.
- **stb_truetype.h**: Single-file, but uses floating-point on the hot path, no compile-time optimization, no VM abstraction, limited compound glyph support.
- **Direct TTF interpretation**: Parsing `glyf` data at render time is slow. The binary format is not designed for direct execution — it requires point decoding, flag parsing, and implicit on-curve point interpolation every time a glyph is drawn.

### What we build

A **two-phase** renderer:

- **Compile phase** (run once per font, per size): Parse TTF → decode outlines → normalize → optimize → emit compact VM bytecode.
- **Render phase** (run per frame, per glyph): VM executes bytecode → emits edges → rasterizer fills coverage mask.

The compile phase does the expensive work once. The render phase is a tight loop of `switch` dispatch + edge emission + scanline fill.

### Scope

**In scope:**

- TTF `glyf`/`loca`/`cmap`/`head`/`hhea`/`hmtx`/`maxp` table parsing.
- Simple glyph outline decoding (on-curve, off-curve, implicit on-curve points).
- Compound glyph decoding with 2×2 affine transforms and component offsets.
- Compilation to domain-specific VM bytecode with optimization passes.
- VM interpreter that emits edges.
- Scanline rasterizer with non-zero winding fill and 4× or 8× subpixel anti-aliasing.
- Single-threaded C implementation, no external dependencies.

**Out of scope (for v1):**

- TrueType hinting instruction execution.
- CFF/OTF outline support.
- Kerning, ligature substitution, or OpenType layout.
- Subpixel rendering (ClearType-style).
- Multi-threaded rendering.

---

## Current-State Analysis: TrueType Glyph Data

### How TTF stores glyph outlines

A TrueType font file is a collection of binary tables. For glyph rendering, the critical tables are:

| Table | Purpose | Key fields |
|-------|---------|------------|
| `head` | Font header | `unitsPerEm`, `indexToLocFormat` |
| `maxp` | Maximum profile | `numGlyphs` |
| `loca` | Glyph location index | Offsets into `glyf` (short or long format) |
| `glyf` | Glyph outline data | Contour endpoints, point flags, coordinates |
| `cmap` | Character-to-glyph mapping | Format 4 (Unicode BMP), Format 12 (full Unicode) |
| `hhea` | Horizontal header | `numberOfHMetrics` |
| `hmtx` | Horizontal metrics | Advance widths, left side bearings |

#### The `glyf` table structure

Each simple glyph in `glyf` has this binary layout:

```
int16  numberOfContours    // >0 for simple glyphs
int16  xMin, yMin          // bounding box
int16  xMax, yMax
uint16 endPtsOfContours[]  // [numberOfContours] endpoint indices
uint16 instructionLength
uint8  instructions[]      // hinting bytecode (we skip this)
uint8  flags[]             // per-point flags (packed)
int16  xCoordinates[]      // delta-encoded, sign from flags
int16  yCoordinates[]      // delta-encoded, sign from flags
```

**Point flags** are packed with a run-length scheme:

| Bit | Meaning |
|-----|---------|
| 0 | On-curve point (1) vs off-curve control point (0) |
| 1 | x-coordinate is 1 byte (1) vs 2 bytes (0) |
| 2 | y-coordinate is 1 byte (1) vs 2 bytes (0) |
| 3 | x-coordinate is positive delta (1) or matches flag bit 4 |
| 4 | x-coordinate is same as previous (1) or negative delta |
| 5 | y-coordinate is positive delta (1) or matches flag bit 6 |
| 6 | y-coordinate is same as previous (1) or negative delta |
| 7 | Repeat count follows (next byte = N-1 repeats of this flag) |

This encoding is compact but expensive to decode at render time. Every time you draw a glyph, you must re-parse flags, reconstruct deltas, and resolve the coordinate array. This is the primary motivation for our compile-once approach.

#### Implicit on-curve points

TrueType quadratic Bézier contours have a subtle rule: **when two consecutive off-curve points appear, the midpoint between them is an implicit on-curve point**. This means the actual sequence of on-curve and control points in the contour may differ from what the binary data literally stores.

Example: If the flag array reads `[off, off, on, off, off]`, the interpreted contour has the points:

```
off, (implicit on), off, on, off, (implicit on), off
```

The compiler must resolve these implicit points during the compile phase.

#### Compound glyphs

When `numberOfContours` is negative (typically −1), the glyph is compound:

```
int16  numberOfContours = -1
int16  xMin, yMin, xMax, yMax
Component {
  uint16 flags
  uint16 glyphIndex
  (args based on flags: int16 or uint16 dx, dy)
  (optional: int16 a, b, c, d transform matrix)
}
... more components until flag HAS_MORE is clear
```

Component flags:

| Bit | Name | Meaning |
|-----|------|---------|
| 0 | ARG_1_AND_2_ARE_WORDS | Args are 16-bit (else 8-bit) |
| 1 | ARGS_ARE_XY_VALUES | Args are X/Y offsets (else point-match) |
| 2 | ROUND_XY_TO_GRID | Round component offset |
| 3 | HAS_SCALE | 1 scale value follows |
| 6 | HAS_XY_SCALE | Separate X and Y scale |
| 7 | HAS_TWO_BY_TWO | Full 2×2 matrix follows |
| 10 | MORE_COMPONENTS | Another component follows |
| 12 | USE_MY_METRICS | Use this component's metrics |
| 13 | OVERLAP_COMPOUND | Components may overlap |

The transform matrix for each component is:

```
| a  b |   | x |   | dx |
| c  d | × | y | + | dy |
```

This is critical for the VM's compound glyph handling.

---

## Gap Analysis

| Capability | FreeType | stb_truetype | This system |
|------------|----------|--------------|-------------|
| Binary TTF parsing | ✅ Full | ✅ Partial | ✅ Minimal needed |
| Glyph outline decode | ✅ Full | ✅ Full | ✅ Full (simple + compound) |
| Hinting VM | ✅ Full | ❌ Skipped | ❌ Skipped (by design) |
| Compile-time optimization | ❌ Runtime only | ❌ None | ✅ Key feature |
| Fixed-point hot path | ✅ | ❌ Uses float | ✅ 26.6 / 16.16 |
| Domain-specific bytecode | ❌ Generic hinting | ❌ None | ✅ Purpose-built |
| Edge-buffer output | ❌ Spans | ❌ Spans | ✅ Edge list |
| Anti-aliasing | ✅ 5-level to full | ✅ Subpixel | ✅ 4×/8× coverage mask |
| Embedded-friendly | Partial | ✅ | ✅ Zero deps, minimal code |
| Compound glyph transforms | ✅ Full | ⚠️ Limited | ✅ Full with inlining |

The gap this system fills: **a renderer that compiles glyph outlines into optimizable domain-specific bytecode, executes that bytecode into edge lists, and rasterizes with pure fixed-point integer math — all in a few thousand lines of C with zero dependencies.**

---

## Proposed Architecture

### System overview

```
┌─────────────────────────────────────────────────────────┐
│                    COMPILE PHASE                         │
│                   (run once per font/size)               │
│                                                         │
│  TTF binary                                             │
│     │                                                   │
│     ▼                                                   │
│  ┌──────────────┐    ┌──────────────┐                   │
│  │ Table Parser  │───▶│ Glyph Decode │                   │
│  │ (head/loca/   │    │ (glyf/cmap)  │                   │
│  │  glyf/cmap/   │    └──────┬───────┘                   │
│  │  hhea/hmtx)   │           │                           │
│  └──────────────┘           ▼                           │
│                     ┌──────────────┐                    │
│                     │ Path         │                    │
│                     │ Normalizer   │                    │
│                     │ (resolve     │                    │
│                     │  implicit pt │                    │
│                     │  wind order) │                    │
│                     └──────┬───────┘                    │
│                            │                            │
│                            ▼                            │
│                     ┌──────────────┐                    │
│                     │ Compound     │                    │
│                     │ Resolver     │                    │
│                     │ (inline or   │                    │
│                     │  mark calls) │                    │
│                     └──────┬───────┘                    │
│                            │                            │
│                            ▼                            │
│                     ┌──────────────┐                    │
│                     │ Optimization │                    │
│                     │ Passes       │                    │
│                     │ (collinear   │                    │
│                     │  merge, I8/  │                    │
│                     │  I16 select, │                    │
│                     │  zero-delta  │                    │
│                     │  removal)    │                    │
│                     └──────┬───────┘                    │
│                            │                            │
│                            ▼                            │
│                     ┌──────────────┐                    │
│                     │ Bytecode     │                    │
│                     │ Emitter      │                    │
│                     └──────┬───────┘                    │
│                            │                            │
│                    ┌───────▼───────┐                    │
│                    │ VM Bytecode   │                    │
│                    │ (per glyph)   │                    │
│                    └───────────────┘                    │
└─────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────┐
│                    RENDER PHASE                          │
│                 (run per frame, per glyph)               │
│                                                         │
│  VM Bytecode                                            │
│     │                                                   │
│     ▼                                                   │
│  ┌──────────────┐                                       │
│  │ VM           │    For each path op:                  │
│  │ Interpreter  │    LINE → emit_edge(buf, x0,y0,x1,y1) │
│  │              │    QUAD → flatten_quad_to_edges(...)   │
│  │              │    CLOSE → emit closing edge           │
│  │              │    CALL  → recurse into sub-glyph      │
│  └──────┬───────┘                                       │
│         │                                               │
│         ▼                                               │
│  ┌──────────────┐                                       │
│  │ Edge Buffer  │   [{x0,y0,x1,y1, winding}, ...]       │
│  └──────┬───────┘                                       │
│         │                                               │
│         ▼                                               │
│  ┌──────────────┐                                       │
│  │ Scanline     │   Sort edges by y, sweep x,           │
│  │ Rasterizer   │   accumulate winding, output          │
│  │              │   coverage mask (uint8 per pixel)     │
│  └──────┬───────┘                                       │
│         │                                               │
│         ▼                                               │
│  Coverage Mask (alpha bitmap)                           │
└─────────────────────────────────────────────────────────┘
```

### Data flow summary

1. **Parse**: Read `head`, `maxp`, `loca`, `cmap`, `hhea`, `hmtx`, `glyf` tables from the TTF binary.
2. **Decode**: For each glyph, read the `glyf` entry pointed to by `loca`. Decode point flags, reconstruct absolute coordinates, resolve implicit on-curve points.
3. **Normalize**: Ensure contours follow a consistent winding order. Remove degenerate contours (zero-area, coincident points).
4. **Resolve compounds**: For compound glyphs, either inline component glyph paths (applying transforms) or emit `CALL`/`CALL_XY`/`CALL_MAT` opcodes.
5. **Optimize**: Apply optimization passes on the intermediate path representation.
6. **Emit bytecode**: Select the most compact opcode encoding for each path segment and emit binary bytecode.
7. **Execute**: At render time, the VM interpreter walks the bytecode, directly emitting edges into an edge buffer.
8. **Rasterize**: The scanline rasterizer sorts edges by Y, sweeps across scanlines, accumulates winding, and writes coverage values.

---

## Core VM Design

### Design philosophy: domain-specific, not general-purpose

The VM is **not** a general-purpose stack machine. There is no `ADD`, `MUL`, `DUP`, `SWAP`, or arbitrary `CALL`. The VM has one job: walk glyph contours and emit edges. Every opcode is a geometry primitive. Operands are coordinates, always relative to the current point, always in fixed-point.

This makes the interpreter loop extremely fast:

```c
// Pseudocode for the hot interpreter loop
while (1) {
    uint8_t op = *pc++;
    switch (op) {
    case OP_MOVE_I16:  vm_move(vm, read_i16(pc), read_i16(pc+2)); pc+=4; break;
    case OP_LINE_I16:  vm_line(vm, read_i16(pc), read_i16(pc+2)); pc+=4; break;
    case OP_QUAD_I16:  vm_quad(vm, read_i16(pc), read_i16(pc+2),
                               read_i16(pc+4), read_i16(pc+6)); pc+=8; break;
    case OP_HLINE_I16: vm_hline(vm, read_i16(pc)); pc+=2; break;
    case OP_VLINE_I16: vm_vline(vm, read_i16(pc)); pc+=2; break;
    case OP_MOVE_I8:   vm_move(vm, read_i8(pc), read_i8(pc+1)); pc+=2; break;
    case OP_LINE_I8:   vm_line(vm, read_i8(pc), read_i8(pc+1)); pc+=2; break;
    case OP_QUAD_I8:   vm_quad(vm, read_i8(pc), read_i8(pc+1),
                               read_i8(pc+2), read_i8(pc+3)); pc+=4; break;
    case OP_HLINE_I8:  vm_hline(vm, read_i8(pc)); pc+=1; break;
    case OP_VLINE_I8:  vm_vline(vm, read_i8(pc)); pc+=1; break;
    case OP_CLOSE:     vm_close(vm); break;
    case OP_CALL:      vm_call(vm, read_u16(pc)); pc+=2; break;
    case OP_CALL_XY:   vm_call_xy(vm, read_u16(pc),
                           read_i16(pc+2), read_i16(pc+4)); pc+=6; break;
    case OP_CALL_MAT:  vm_call_mat(vm, read_u16(pc),
                           read_i16(pc+2), read_i16(pc+4),
                           read_i16(pc+6), read_i16(pc+8),
                           read_i16(pc+10), read_i16(pc+12)); pc+=14; break;
    case OP_END:        return;
    }
}
```

The entire loop is a `switch` on byte opcodes with immediate operand reads. No stack indirection, no function pointer dispatch, no instruction decoding overhead beyond the switch.

### VM state structure

```c
// Fixed-point format: 26.6
// Value V in 26.6 represents  V / 64.0  in pixels
// Range with int32: approximately -33554432.0 .. 33554431.98

#define FRAC_BITS 6
#define FIXED_ONE (1 << FRAC_BITS)  // 64
#define FIXED_HALF (1 << (FRAC_BITS - 1))  // 32

typedef int32_t fixed_t;  // 26.6 fixed-point

typedef struct {
    int32_t a, b, c, d;   // 2×2 matrix in 16.16
    int32_t tx, ty;        // translation in 26.6
} Transform;

typedef struct {
    fixed_t x, y;         // current pen position (26.6)
    fixed_t sx, sy;       // contour start position (26.6)
} PenState;

typedef struct {
    int32_t x0, y0;       // start point (26.6)
    int32_t x1, y1;       // end point (26.6)
    int     winding;      // +1 or -1 (derived from y-direction)
} Edge;

typedef struct {
    Edge   *items;
    int     count;
    int     capacity;
} EdgeBuffer;

typedef struct GlyphVM GlyphVM;
struct GlyphVM {
    PenState      pen;         // current + start pen
    fixed_t       scale;       // font-units → 26.6 scale factor
    Transform     xform;       // active transform (compound glyphs)
    Transform     xform_stack[8]; // transform stack for nested calls
    int           xform_depth;
    EdgeBuffer    edges;       // output: emitted edges
    const uint8_t *bytecode;   // bytecode base for current font
    const GlyphEntry *glyphs;  // glyph table (for CALL ops)
};
```

### Why fixed-point and not floating-point?

1. **Determinism**: Integer arithmetic is bitwise reproducible across platforms. Float rounding varies by FPU mode, compiler flags, and hardware.
2. **Performance**: On many embedded targets (Cortex-M, RISC-V without FPU), floating-point is emulated in software and 10×–100× slower than integer.
3. **Coverage math**: Computing pixel coverage requires exact comparisons against scanline positions. Fixed-point makes these exact; floating-point introduces edge cases near pixel boundaries.
4. **No <math.h> dependency**: The entire renderer can be built without linking the math library.

The 26.6 format is standard in font rendering (FreeType uses it). It gives sub-pixel precision of 1/64th of a pixel, which is more than sufficient for anti-aliased text. The integer part uses 26 bits, giving a coordinate range of ±67 million pixels — far beyond any practical display.

---

## Opcode Specification

### Complete opcode table (v1)

| Opcode | Value | Operands | Description |
|--------|-------|----------|-------------|
| `OP_END` | 0x00 | — | Stop execution |
| `OP_MOVE_I16` | 0x01 | `dx:i16, dy:i16` | Move pen by (dx,dy), start new contour |
| `OP_LINE_I16` | 0x02 | `dx:i16, dy:i16` | Line from current to current+(dx,dy) |
| `OP_QUAD_I16` | 0x03 | `dcx:i16, dcy:i16, dx:i16, dy:i16` | Quadratic Bézier, control at current+(dcx,dcy), end at current+(dx,dy) |
| `OP_HLINE_I16` | 0x04 | `dx:i16` | Horizontal line (dy=0) |
| `OP_VLINE_I16` | 0x05 | `dy:i16` | Vertical line (dx=0) |
| `OP_MOVE_I8` | 0x06 | `dx:i8, dy:i8` | Move pen by (dx,dy), compact |
| `OP_LINE_I8` | 0x07 | `dx:i8, dy:i8` | Line, compact |
| `OP_QUAD_I8` | 0x08 | `dcx:i8, dcy:i8, dx:i8, dy:i8` | Quadratic Bézier, compact |
| `OP_HLINE_I8` | 0x09 | `dx:i8` | Horizontal line, compact |
| `OP_VLINE_I8` | 0x0A | `dy:i8` | Vertical line, compact |
| `OP_CLOSE` | 0x0B | — | Close current contour (line to start) |
| `OP_CALL` | 0x0C | `glyph_id:u16` | Execute sub-glyph (no transform) |
| `OP_CALL_XY` | 0x0D | `glyph_id:u16, dx:i16, dy:i16` | Execute sub-glyph with offset |
| `OP_CALL_MAT` | 0x0E | `glyph_id:u16, a:i16, b:i16, c:i16, d:i16, dx:i16, dy:i16` | Execute sub-glyph with 2×2 transform + offset |

### Operand encoding

- `i8`: signed 8-bit, range −128..127, in font units (pre-scale).
- `i16`: signed 16-bit, range −32768..32767, in font units.
- `u16`: unsigned 16-bit, glyph ID (0..65535).

All operands are in **font units** (before scaling). The VM multiplies by `scale` when updating the pen position. This means the same bytecode can be reused at different sizes by changing the `scale` factor — a significant optimization for caching.

**Wait — should operands be pre-scaled or in font units?** This is a critical design choice:

- **Font units (preferred for caching)**: Bytecode is size-independent. One compilation per font, re-execute at any size by changing `scale`. The VM applies scale at pen-update time. Cost: one multiply per coordinate.
- **Pre-scaled (faster execution)**: Bytecode is size-specific. Must recompile when size changes. No multiply in the hot loop.

**Recommendation**: Use font-unit operands for v1. The multiply cost is negligible compared to the branch prediction and memory access costs in the interpreter. Caching one bytecode blob per font (not per size) saves significant memory and compilation time.

### Future opcodes (v2+)

| Opcode | Description |
|--------|-------------|
| `OP_LINE_N_I8` | Batch: `count:u8, [dx:i8, dy:i8]×count` |
| `OP_QUAD_N_I8` | Batch: `count:u8, [dcx:i8, dcy:i8, dx:i8, dy:i8]×count` |
| `OP_HINT_STEM` | Stem hint for future grid-fitting |
| `OP_HINT_ALIGN` | Alignment hint |
| `OP_SET_WINDING` | Explicit winding rule |
| `OP_SET_ADVANCE` | Set advance width |
| `OP_SET_BBOX` | Set precomputed bounding box |
| `OP_RLINE_I16` | Relative line with I16 (alias for LINE_I16) |
| `OP_RQUAD_I16` | Relative quad with I16 (alias for QUAD_I16) |

---

## VM Primitive Functions

### `vm_move` — Start a new contour

```c
void vm_move(GlyphVM *vm, int dx, int dy) {
    // Scale from font units to 26.6 fixed-point
    vm->pen.x = vm->xform.tx + apply_scale(dx, vm->scale);
    vm->pen.y = vm->xform.ty + apply_scale(dy, vm->scale);
    vm->pen.sx = vm->pen.x;  // remember contour start
    vm->pen.sy = vm->pen.y;
}
```

`MOVE` does **not** emit an edge. It sets the pen position and remembers the contour start for `CLOSE`.

### `vm_line` — Draw a straight line, emit edge

```c
void vm_line(GlyphVM *vm, int dx, int dy) {
    fixed_t x1 = vm->pen.x + apply_scale_xform(dx, &vm->xform, vm->scale);
    fixed_t y1 = vm->pen.y + apply_scale_xform(dy, &vm->xform, vm->scale);
    
    // Only emit if the line has vertical extent (horizontal lines
    // don't contribute to scanline coverage)
    if (y1 != vm->pen.y) {
        emit_edge(&vm->edges, vm->pen.x, vm->pen.y, x1, y1);
    }
    
    vm->pen.x = x1;
    vm->pen.y = y1;
}
```

The winding direction is implicit in the Y direction: if `y1 > y0`, winding is +1 (downward); if `y1 < y0`, winding is −1 (upward). The rasterizer uses this to accumulate coverage.

### `vm_hline` — Horizontal line (optimized)

```c
void vm_hline(GlyphVM *vm, int dx) {
    // Horizontal line: no vertical extent, no edge to emit
    // Just update pen X
    vm->pen.x += apply_scale_xform(dx, &vm->xform, vm->scale);
}
```

Horizontal lines **never produce edges** because they don't cross scanlines. Skipping them entirely is a significant optimization — many glyph segments are horizontal stems or crossbars.

### `vm_vline` — Vertical line (optimized)

```c
void vm_vline(GlyphVM *vm, int dy) {
    fixed_t x0 = vm->pen.x;
    fixed_t y0 = vm->pen.y;
    fixed_t y1 = y0 + apply_scale_xform(dy, &vm->xform, vm->scale);
    
    emit_edge(&vm->edges, x0, y0, x0, y1);
    
    vm->pen.y = y1;
}
```

Vertical lines produce edges with constant X. These are the fastest edges for the rasterizer to process (no slope computation needed).

### `vm_quad` — Quadratic Bézier, flattened to edges

```c
void vm_quad(GlyphVM *vm, int dcx, int dcy, int dx, int dy) {
    fixed_t cx = vm->pen.x + apply_scale_xform(dcx, &vm->xform, vm->scale);
    fixed_t cy = vm->pen.y + apply_scale_xform(dcy, &vm->xform, vm->scale);
    fixed_t ex = vm->pen.x + apply_scale_xform(dx, &vm->xform, vm->scale);
    fixed_t ey = vm->pen.y + apply_scale_xform(dy, &vm->xform, vm->scale);
    
    flatten_quad_to_edges(&vm->edges, vm->pen.x, vm->pen.y,
                          cx, cy, ex, ey);
    
    vm->pen.x = ex;
    vm->pen.y = ey;
}
```

`flatten_quad_to_edges` subdivides the quadratic Bézier into straight-line segments and emits edges for each. The subdivision must be **adaptive**: coarse for nearly-straight curves, fine for tightly-curved segments.

### Quadratic Bézier flattening

A quadratic Bézier curve defined by points P0, P1 (control), P2 can be evaluated at parameter t as:

```
B(t) = (1-t)²·P0 + 2·(1-t)·t·P1 + t²·P2
```

The standard approach for fixed-precision flattening is **recursive midpoint subdivision**:

```c
void flatten_quad_to_edges(EdgeBuffer *buf,
                            fixed_t x0, fixed_t y0,
                            fixed_t cx, fixed_t cy,
                            fixed_t x2, fixed_t y2)
{
    // Calculate deviation: distance from control point to the
    // line P0→P2, in fixed-point.
    // If deviation < tolerance (e.g., 0.5 pixel = 32 in 26.6),
    // approximate as a single line.
    
    fixed_t dx = x2 - x0;
    fixed_t dy = y2 - y0;
    
    // Perpendicular distance from (cx,cy) to line through (x0,y0)-(x2,y2)
    // Using cross product: |(P1-P0) × (P2-P0)| / |P2-P0|
    // In fixed-point, we approximate: skip division, just check
    // if the cross product magnitude is below threshold × length.
    
    int64_t cross = (int64_t)(cx - x0) * dy - (int64_t)(cy - y0) * dx;
    int64_t len_sq = (int64_t)dx * dx + (int64_t)dy * dy;
    
    // Tolerance: 0.5 pixel in 26.6 = 32
    // cross² / len_sq < tolerance²
    // cross² < len_sq * tolerance²
    // tolerance² = 32² = 1024
    if (cross * cross < len_sq * 1024) {
        // Nearly straight: emit single edge
        if (y2 != y0) {
            emit_edge(buf, x0, y0, x2, y2);
        }
        return;
    }
    
    // Subdivide at t=0.5
    // Midpoints:
    //   m01 = (P0 + P1) / 2
    //   m12 = (P1 + P2) / 2
    //   m   = (m01 + m12) / 2  = midpoint on curve
    fixed_t m01x = (x0 + cx) >> 1;
    fixed_t m01y = (y0 + cy) >> 1;
    fixed_t m12x = (cx + x2) >> 1;
    fixed_t m12y = (cy + y2) >> 1;
    fixed_t mmx  = (m01x + m12x) >> 1;
    fixed_t mmy  = (m01y + m12y) >> 1;
    
    // Recurse on left and right halves
    flatten_quad_to_edges(buf, x0, y0, m01x, m01y, mmx, mmy);
    flatten_quad_to_edges(buf, mmx, mmy, m12x, m12y, x2, y2);
}
```

**Key properties of this algorithm:**

- Uses only integer shifts and additions (division by 2 = right shift).
- No floating-point anywhere.
- Adaptive: straight curves produce 1 edge, curved curves produce 2–8 edges depending on curvature.
- The tolerance threshold (0.5 pixel) can be tuned. Lower = more edges, more accuracy. Higher = fewer edges, slight visual artifacts on tight curves.

**Recursion depth limit**: Add a max-depth guard (e.g., 8 levels) to prevent pathological curves from blowing the stack. In practice, 4–6 levels is sufficient for any reasonable glyph at typical sizes.

### `vm_close` — Close the current contour

```c
void vm_close(GlyphVM *vm) {
    // Line from current position back to contour start
    if (vm->pen.x != vm->pen.sx || vm->pen.y != vm->pen.sy) {
        if (vm->pen.sy != vm->pen.y) {
            emit_edge(&vm->edges, vm->pen.x, vm->pen.y,
                      vm->pen.sx, vm->pen.sy);
        }
    }
    vm->pen.x = vm->pen.sx;
    vm->pen.y = vm->pen.sy;
}
```

### `vm_call` / `vm_call_xy` / `vm_call_mat` — Compound glyph support

```c
void vm_call(GlyphVM *vm, uint16_t glyph_id) {
    // Push current transform, set new one (identity for CALL)
    vm->xform_stack[vm->xform_depth++] = vm->xform;
    // xform stays the same (no offset, no transform)
    
    // Execute the sub-glyph's bytecode
    const uint8_t *saved_pc = vm->pc;
    vm->pc = vm->glyphs[glyph_id].bytecode;
    vm_execute(vm);  // recursive execution
    vm->pc = saved_pc;
    
    // Pop transform
    vm->xform = vm->xform_stack[--vm->xform_depth];
}

void vm_call_xy(GlyphVM *vm, uint16_t glyph_id, int dx, int dy) {
    vm->xform_stack[vm->xform_depth++] = vm->xform;
    vm->xform.tx += apply_scale(dx, vm->scale);
    vm->xform.ty += apply_scale(dy, vm->scale);
    
    const uint8_t *saved_pc = vm->pc;
    vm->pc = vm->glyphs[glyph_id].bytecode;
    vm_execute(vm);
    vm->pc = saved_pc;
    
    vm->xform = vm->xform_stack[--vm->xform_depth];
}

void vm_call_mat(GlyphVM *vm, uint16_t glyph_id,
                  int a, int b, int c, int d, int dx, int dy) {
    vm->xform_stack[vm->xform_depth++] = vm->xform;
    // Compose transforms: new = parent × component
    Transform comp = {
        .a = a << 16, .b = b << 16,  // 16.16
        .c = c << 16, .d = d << 16,
        .tx = apply_scale(dx, vm->scale),
        .ty = apply_scale(dy, vm->scale)
    };
    vm->xform = compose_transforms(&vm->xform, &comp);
    
    const uint8_t *saved_pc = vm->pc;
    vm->pc = vm->glyphs[glyph_id].bytecode;
    vm_execute(vm);
    vm->pc = saved_pc;
    
    vm->xform = vm->xform_stack[--vm->xform_depth];
}
```

**Inlining vs. runtime CALL**: For v1, simple compound glyphs (offset-only, no transform) should be **inlined** at compile time. This eliminates the CALL overhead and allows the optimizer to see the full path. Only compound glyphs with 2×2 transforms need runtime `CALL_MAT`, because the transform must be applied relative to the parent's current transform state.

---

## Edge Buffer and Rasterizer

### Edge record

```c
typedef struct {
    int32_t x0, y0;    // start point (26.6 fixed-point)
    int32_t x1, y1;    // end point (26.6 fixed-point)
    int     winding;   // +1 (downward) or -1 (upward)
} Edge;
```

**Winding convention**: An edge going from top to bottom (y1 > y0) has winding +1. An edge going from bottom to top has winding −1. This is the standard non-zero winding fill convention.

### Edge buffer management

```c
void emit_edge(EdgeBuffer *buf, int32_t x0, int32_t y0,
               int32_t x1, int32_t y1)
{
    if (buf->count >= buf->capacity) {
        buf->capacity = buf->capacity ? buf->capacity * 2 : 64;
        buf->items = realloc(buf->items, buf->capacity * sizeof(Edge));
    }
    Edge *e = &buf->items[buf->count++];
    e->x0 = x0;
    e->y0 = y0;
    e->x1 = x1;
    e->y1 = y1;
    e->winding = (y1 > y0) ? 1 : -1;
}
```

**Note**: Always normalize edges so that `y0 ≤ y1`. If `y1 < y0`, swap the endpoints and negate the winding. This simplifies the rasterizer.

```c
// After emitting, normalize:
if (e->y0 > e->y1) {
    int32_t tmp;
    tmp = e->x0; e->x0 = e->x1; e->x1 = tmp;
    tmp = e->y0; e->y0 = e->y1; e->y1 = tmp;
    e->winding = -e->winding;
}
```

### Scanline rasterizer

The rasterizer converts the edge list into a coverage mask (alpha bitmap). It uses the **active edge table** algorithm:

```
1. Sort all edges by y0 (ascending).
2. For each scanline y (in pixel units):
   a. Add edges whose y0 ≤ y to the active list.
   b. Remove edges whose y1 ≤ y from the active list.
   c. Sort active edges by their x-intersection at this scanline.
   d. Walk across scanline in pairs, accumulating winding.
   e. Where winding ≠ 0, compute coverage and write to mask.
3. For anti-aliasing, subdivide each pixel row into N sub-rows
   and average the coverage values.
```

**Pseudocode for single-scanline coverage:**

```c
void rasterize_scanline(Edge **active, int n_active,
                         uint8_t *row, int width,
                         int y_sub /* sub-pixel y in 26.6 */)
{
    // Compute x-intersections for all active edges at this y
    struct { int32_t x; int winding; } crossings[n_active];
    
    for (int i = 0; i < n_active; i++) {
        Edge *e = active[i];
        // Linear interpolation: x = x0 + (y - y0) * (x1 - x0) / (y1 - y0)
        // In 26.6: avoid division by precomputing slope
        int32_t dy = e->y1 - e->y0;
        int32_t dx = e->x1 - e->x0;
        // x_intersect = e->x0 + ((y_sub - e->y0) * dx) / dy
        crossings[i].x = e->x0 + (int32_t)(
            ((int64_t)(y_sub - e->y0) * dx) / dy
        );
        crossings[i].winding = e->winding;
    }
    
    // Sort crossings by x
    sort_crossings_by_x(crossings, n_active);
    
    // Walk across, accumulate winding, fill coverage
    int winding = 0;
    int32_t prev_x = 0;
    
    for (int i = 0; i < n_active; i++) {
        if (winding != 0) {
            // Inside the fill region from prev_x to crossings[i].x
            int px0 = prev_x >> FRAC_BITS;
            int px1 = crossings[i].x >> FRAC_BITS;
            for (int px = max(px0, 0); px < min(px1, width); px++) {
                // Compute sub-pixel coverage for this pixel
                // (simplified: full coverage for interior pixels,
                //  partial for boundary pixels)
                int32_t frac_start = (px == px0) ?
                    (prev_x & (FIXED_ONE - 1)) : 0;
                int32_t frac_end = (px == px1 - 1) ?
                    (FIXED_ONE - (crossings[i].x & (FIXED_ONE - 1))) : FIXED_ONE;
                int32_t coverage = frac_end - frac_start;
                // Accumulate for multi-sample AA
                row[px] += (uint8_t)(coverage >> (FRAC_BITS - AA_SHIFT));
            }
        }
        winding += crossings[i].winding;
        prev_x = crossings[i].x;
    }
}
```

**Anti-aliasing via subpixel rows**: For 4× vertical AA, rasterize 4 sub-rows per pixel row (at y, y+0.25, y+0.5, y+0.75 in fixed-point) and average the coverage. This gives 5 levels of alpha (0, 64, 128, 192, 255) which is sufficient for most text rendering. For 8× AA, rasterize 8 sub-rows.

### Memory layout for the coverage mask

```c
typedef struct {
    uint8_t *pixels;    // coverage values, 0..255
    int      width;     // in pixels
    int      height;    // in pixels
    int      stride;    // bytes per row (>= width)
} CoverageMask;
```

The caller allocates the mask. The rasterizer fills it. This avoids internal allocation and makes the renderer usable in environments with custom memory managers.

---

## Compile Phase: TTF to Bytecode

### Table parser

The parser reads the raw TTF binary and extracts the tables needed for rendering. It does minimal validation — we assume the font file is well-formed.

```c
typedef struct {
    const uint8_t *data;      // pointer to full font file
    size_t         data_len;  // total file size
    
    // Table offsets (direct pointers into data)
    const uint8_t *head;
    const uint8_t *maxp;
    const uint8_t *loca;
    const uint8_t *glyf;
    const uint8_t *cmap;
    const uint8_t *hhea;
    const uint8_t *hmtx;
    
    // Parsed header values
    uint16_t num_glyphs;
    uint16_t units_per_em;
    int      loca_long_format;  // 0=short, 1=long
    uint16_t num_hmetrics;
} TTFont;
```

**Parsing the offset table:**

```c
int ttf_parse(TTFont *font, const uint8_t *data, size_t len) {
    font->data = data;
    font->data_len = len;
    
    // Offset table: sfVersion(4) + numTables(2) + ...
    uint16_t num_tables = read_u16(data + 4);
    
    // Table directory: 16 bytes per entry
    for (int i = 0; i < num_tables; i++) {
        const uint8_t *entry = data + 12 + i * 16;
        uint32_t tag = read_u32(entry);
        uint32_t offset = read_u32(entry + 8);
        // uint32_t length = read_u32(entry + 12);
        
        switch (tag) {
        case TAG('h','e','a','d'): font->head = data + offset; break;
        case TAG('m','a','x','p'): font->maxp = data + offset; break;
        case TAG('l','o','c','a'): font->loca = data + offset; break;
        case TAG('g','l','y','f'): font->glyf = data + offset; break;
        case TAG('c','m','a','p'): font->cmap = data + offset; break;
        case TAG('h','h','e','a'): font->hhea = data + offset; break;
        case TAG('h','m','t','x'): font->hmtx = data + offset; break;
        }
    }
    
    // Parse essential header fields
    font->units_per_em = read_u16(font->head + 18);
    font->num_glyphs = read_u16(font->maxp + 4);
    font->loca_long_format = read_i16(font->head + 50);
    font->num_hmetrics = read_u16(font->hhea + 34);
    
    return 0;
}
```

### Glyph outline decoder

The decoder reads a single glyph from `glyf` and produces an intermediate path representation:

```c
typedef enum { PATH_MOVE, PATH_LINE, PATH_QUAD } PathOp;

typedef struct {
    PathOp  op;
    int32_t x, y;        // endpoint (absolute, font units)
    int32_t cx, cy;      // control point (QUAD only)
} PathCmd;

typedef struct {
    PathCmd *cmds;
    int      count;
    int      capacity;
    
    int32_t  advance;     // advance width in font units
    int32_t  lsb;         // left side bearing
    
    // Bounding box in font units
    int32_t  x_min, y_min, x_max, y_max;
} GlyphPath;
```

**Decoding a simple glyph:**

```c
int decode_simple_glyph(TTFont *font, const uint8_t *glyf_entry,
                         GlyphPath *path)
{
    int16_t n_contours = read_i16(glyf_entry);
    // Skip bounding box
    const uint8_t *p = glyf_entry + 10;
    
    // Read contour endpoints
    uint16_t end_pts[n_contours];
    int total_points = 0;
    for (int i = 0; i < n_contours; i++) {
        end_pts[i] = read_u16(p); p += 2;
        if (end_pts[i] + 1 > total_points)
            total_points = end_pts[i] + 1;
    }
    
    // Skip instructions
    uint16_t instr_len = read_u16(p); p += 2;
    p += instr_len;
    
    // Read flags
    uint8_t flags[total_points];
    int fi = 0;
    while (fi < total_points) {
        uint8_t f = *p++;
        flags[fi++] = f;
        if (f & 0x80) {  // repeat
            uint8_t rep = *p++;
            while (rep-- > 0 && fi < total_points)
                flags[fi++] = f;
        }
    }
    
    // Read X coordinates (delta-encoded)
    int32_t x[total_points];
    int32_t cx = 0;
    for (int i = 0; i < total_points; i++) {
        if (flags[i] & 0x02) {       // 1-byte
            int8_t d = (int8_t)*p++;
            cx += (flags[i] & 0x10) ? d : -d;
        } else {
            if (flags[i] & 0x10) {
                // same as previous (delta = 0)
            } else {
                cx += read_i16(p); p += 2;
            }
        }
        x[i] = cx;
    }
    
    // Read Y coordinates (same pattern)
    int32_t y[total_points];
    int32_t cy = 0;
    for (int i = 0; i < total_points; i++) {
        if (flags[i] & 0x04) {
            int8_t d = (int8_t)*p++;
            cy += (flags[i] & 0x20) ? d : -d;
        } else {
            if (flags[i] & 0x20) {
                // same as previous
            } else {
                cy += read_i16(p); p += 2;
            }
        }
        y[i] = cy;
    }
    
    // Convert to path commands, resolving implicit on-curve points
    int start = 0;
    for (int c = 0; c < n_contours; c++) {
        int end = end_pts[c];
        
        // MOVE to first on-curve point (or implicit on-curve midpoint)
        int first_on = -1;
        for (int i = start; i <= end; i++) {
            if (flags[i] & 0x01) { first_on = i; break; }
        }
        
        if (first_on == -1) {
            // All points are off-curve; start at midpoint of first two
            add_move(path, (x[start] + x[end]) / 2,
                            (y[start] + y[end]) / 2);
        } else {
            add_move(path, x[first_on], y[first_on]);
        }
        
        // Walk through points, resolving implicit on-curve midpoints
        int prev = first_on >= 0 ? first_on : end;
        for (int i = first_on >= 0 ? first_on + 1 : start;
             /* */) {
            int cur = (i > end) ? start + (i - end - 1) : i;
            
            if (flags[cur] & 0x01) {
                // On-curve: LINE_TO
                add_line(path, x[cur], y[cur]);
                prev = cur;
            } else {
                // Off-curve: quadratic control point
                int next = cur + 1;
                if (next > end) next = start;
                
                if (flags[next] & 0x01) {
                    // Next is on-curve: standard QUAD
                    add_quad(path, x[cur], y[cur], x[next], y[next]);
                    prev = next;
                    i = next + 1;
                } else {
                    // Two consecutive off-curve: implicit on-curve midpoint
                    int mx = (x[cur] + x[next]) / 2;
                    int my = (y[cur] + y[next]) / 2;
                    add_quad(path, x[cur], y[cur], mx, my);
                    prev = cur;  // implicit on-curve at (mx,my)
                    i = next;
                }
                continue;
            }
            
            if (i > end) break;
            i++;
        }
        
        add_close(path);
        start = end + 1;
    }
    
    return 0;
}
```

This is the most complex part of the compile phase. The key difficulty is correctly handling the TrueType convention where consecutive off-curve points imply an on-curve midpoint. Getting this wrong produces visible rendering artifacts (spikes, missing curves).

### Compound glyph decoder

```c
int decode_compound_glyph(TTFont *font, const uint8_t *glyf_entry,
                           GlyphPath *path)
{
    const uint8_t *p = glyf_entry + 10;  // skip header
    
    int has_more = 1;
    while (has_more) {
        uint16_t flags = read_u16(p); p += 2;
        uint16_t glyph_id = read_u16(p); p += 2;
        
        int32_t dx, dy;
        if (flags & 0x0001) {  // ARG_1_AND_2_ARE_WORDS
            if (flags & 0x0002) {  // ARGS_ARE_XY_VALUES
                dx = read_i16(p); dy = read_i16(p); p += 4;
            } else {
                // point-match: we use the point positions as offsets
                // For simplicity, read as unsigned and treat as offsets
                dx = read_u16(p); dy = read_u16(p); p += 4;
            }
        } else {
            if (flags & 0x0002) {
                dx = (int8_t)*p++; dy = (int8_t)*p++;
            } else {
                dx = *p++; dy = *p++;
            }
        }
        
        Transform xform = { .a = 1 << 16, .b = 0, .c = 0, .d = 1 << 16,
                           .tx = 0, .ty = 0 };
        xform.tx = dx;
        xform.ty = dy;
        
        if (flags & 0x0008) {        // HAS_SCALE
            // Single F2Dot14 scale value
            int16_t s = read_i16(p); p += 2;
            xform.a = xform.d = (int32_t)s << 2;  // F2Dot14 → 16.16
        } else if (flags & 0x0040) { // HAS_XY_SCALE
            int16_t sx = read_i16(p); p += 2;
            int16_t sy = read_i16(p); p += 2;
            xform.a = (int32_t)sx << 2;
            xform.d = (int32_t)sy << 2;
        } else if (flags & 0x0080) { // HAS_TWO_BY_TWO
            xform.a = (int32_t)read_i16(p) << 2; p += 2;
            xform.b = (int32_t)read_i16(p) << 2; p += 2;
            xform.c = (int32_t)read_i16(p) << 2; p += 2;
            xform.d = (int32_t)read_i16(p) << 2; p += 2;
        }
        
        // Record this component for later compilation
        add_compound_ref(path, glyph_id, &xform);
        
        has_more = flags & 0x0020;  // MORE_COMPONENTS
    }
    
    return 0;
}
```

### cmap lookup

The `cmap` table maps Unicode codepoints to glyph indices. For most Western fonts, format 4 (segment mapping) is used. For fonts with characters beyond the BMP, format 12 (segmented coverage) is needed.

```c
uint16_t cmap_lookup(TTFont *font, uint32_t codepoint) {
    // Walk cmap table to find a suitable subtable
    const uint8_t *cmap = font->cmap;
    uint16_t num_subtables = read_u16(cmap + 2);
    
    // Prefer format 4 (BMP) or format 12 (full Unicode)
    for (int i = 0; i < num_subtables; i++) {
        const uint8_t *st_entry = cmap + 4 + i * 8;
        uint16_t platform = read_u16(st_entry);
        uint16_t encoding = read_u16(st_entry + 2);
        uint32_t offset = read_u32(st_entry + 4);
        
        const uint8_t *subtable = cmap + offset;
        uint16_t format = read_u16(subtable);
        
        // Prefer Windows Unicode (platform 3, encoding 1)
        // or Unicode platform (platform 0)
        if (platform == 3 && encoding == 1) {
            if (format == 4)
                return cmap_format4_lookup(subtable, codepoint);
            if (format == 12)
                return cmap_format12_lookup(subtable, codepoint);
        }
    }
    
    return 0;  // .notdef
}
```

Format 4 lookup is the most common and also the most complex (binary search through segments). This is well-documented in the OpenType specification and straightforward to implement.

---

## Optimization Passes

Once a glyph is decoded into the intermediate `GlyphPath` representation, several optimization passes can reduce bytecode size and improve execution speed.

### Pass 1: Remove zero-length segments

```c
// Remove MOVE/LINE where start == end
for (int i = path->count - 1; i >= 0; i--) {
    if (path->cmds[i].op == PATH_LINE &&
        path->cmds[i].x == prev_x && path->cmds[i].y == prev_y) {
        remove_cmd(path, i);
    }
}
```

Zero-length lines produce no edges and waste bytecode space. They're common in auto-hinted or auto-traced fonts.

### Pass 2: Merge consecutive collinear lines

```c
// If two consecutive LINE segments are collinear (same slope),
// merge into one LINE from start to end.
for (int i = 0; i < path->count - 1; i++) {
    if (path->cmds[i].op == PATH_LINE && path->cmds[i+1].op == PATH_LINE) {
        // Check if cross product of direction vectors is zero
        int64_t dx1 = path->cmds[i].x - prev_x1;
        int64_t dy1 = path->cmds[i].y - prev_y1;
        int64_t dx2 = path->cmds[i+1].x - path->cmds[i].x;
        int64_t dy2 = path->cmds[i+1].y - path->cmds[i].y;
        if (dx1 * dy2 == dy1 * dx2) {
            // Collinear: merge
            path->cmds[i].x = path->cmds[i+1].x;
            path->cmds[i].y = path->cmds[i+1].y;
            remove_cmd(path, i + 1);
            i--;  // re-check
        }
    }
}
```

### Pass 3: Convert to HLINE/VLINE

```c
// If a LINE has dy=0, convert to HLINE; if dx=0, convert to VLINE
for (int i = 0; i < path->count; i++) {
    if (path->cmds[i].op == PATH_LINE) {
        if (path->cmds[i].dy == 0) path->cmds[i].op = PATH_HLINE;
        else if (path->cmds[i].dx == 0) path->cmds[i].op = PATH_VLINE;
    }
}
```

HLINE and VLINE opcodes save one operand byte each compared to LINE. In typical Latin fonts, 20–40% of segments are horizontal or vertical.

### Pass 4: Select I8 vs I16 encoding

```c
// For each segment's delta values, check if they fit in int8 (-128..127)
// If all deltas fit, use I8 variant; otherwise I16.
for (int i = 0; i < path->count; i++) {
    int dx = path->cmds[i].dx;
    int dy = path->cmds[i].dy;
    int dcx = path->cmds[i].cx;  // for QUAD
    int dcy = path->cmds[i].cy;
    
    if (fits_i8(dx) && fits_i8(dy) &&
        (path->cmds[i].op != PATH_QUAD ||
         (fits_i8(dcx) && fits_i8(dcy)))) {
        path->cmds[i].compact = true;
    }
}
```

The I8 variants save 50% (LINE) or 50% (QUAD) on operand bytes. For small glyphs (most of the ASCII range), deltas are well within −128..127.

### Pass 5: Inline simple compound glyphs

```c
// For compound glyphs that only use offset (no transform),
// inline the component's path directly with applied offset.
// This avoids CALL overhead and allows further optimization
// across component boundaries.
```

Inlining is particularly effective for accented characters (é = e + acute) where the component offset is just a vertical shift. After inlining, the optimizer can merge collinear segments across component boundaries.

### Pass 6: Precompute bounding boxes

```c
// Compute and store bounding box in the glyph's header.
// This allows the renderer to skip off-screen glyphs without
// executing the VM.
path->x_min = ...; path->y_min = ...;
path->x_max = ...; path->y_max = ...;
```

### Pass 7: Normalize contour winding

```c
// Ensure all simple contours have consistent winding direction
// (e.g., outer contours clockwise, inner counterclockwise, or
// vice versa depending on your convention).
// This is important for the rasterizer's winding rule.
```

TrueType spec doesn't mandate a winding direction, and some fonts have inconsistent winding. Normalizing ensures the rasterizer produces correct fills.

---

## Bytecode Emitter

The emitter converts the optimized path into binary bytecode:

```c
typedef struct {
    uint8_t *code;
    int      len;
    int      cap;
} BytecodeBuf;

void emit_op(BytecodeBuf *buf, uint8_t op) {
    if (buf->len >= buf->cap) { /* grow */ }
    buf->code[buf->len++] = op;
}

void emit_i8(BytecodeBuf *buf, int8_t v) {
    buf->code[buf->len++] = (uint8_t)v;
}

void emit_i16(BytecodeBuf *buf, int16_t v) {
    buf->code[buf->len++] = (v >> 8) & 0xFF;
    buf->code[buf->len++] = v & 0xFF;
}

void emit_u16(BytecodeBuf *buf, uint16_t v) {
    buf->code[buf->len++] = (v >> 8) & 0xFF;
    buf->code[buf->len++] = v & 0xFF;
}

// Compile a single glyph path to bytecode
int compile_glyph(GlyphPath *path, BytecodeBuf *buf) {
    int32_t cur_x = 0, cur_y = 0;  // current point in font units
    
    for (int i = 0; i < path->count; i++) {
        PathCmd *cmd = &path->cmds[i];
        int32_t dx, dy, dcx, dcy;
        
        switch (cmd->op) {
        case PATH_MOVE:
            dx = cmd->x - cur_x;
            dy = cmd->y - cur_y;
            if (fits_i8(dx) && fits_i8(dy)) {
                emit_op(buf, OP_MOVE_I8);
                emit_i8(buf, (int8_t)dx);
                emit_i8(buf, (int8_t)dy);
            } else {
                emit_op(buf, OP_MOVE_I16);
                emit_i16(buf, (int16_t)dx);
                emit_i16(buf, (int16_t)dy);
            }
            cur_x = cmd->x; cur_y = cmd->y;
            break;
            
        case PATH_LINE:
            dx = cmd->x - cur_x;
            dy = cmd->y - cur_y;
            if (fits_i8(dx) && fits_i8(dy)) {
                emit_op(buf, OP_LINE_I8);
                emit_i8(buf, (int8_t)dx);
                emit_i8(buf, (int8_t)dy);
            } else {
                emit_op(buf, OP_LINE_I16);
                emit_i16(buf, (int16_t)dx);
                emit_i16(buf, (int16_t)dy);
            }
            cur_x = cmd->x; cur_y = cmd->y;
            break;
            
        case PATH_QUAD:
            dcx = cmd->cx - cur_x;
            dcy = cmd->cy - cur_y;
            dx = cmd->x - cur_x;
            dy = cmd->y - cur_y;
            if (fits_i8(dcx) && fits_i8(dcy) &&
                fits_i8(dx) && fits_i8(dy)) {
                emit_op(buf, OP_QUAD_I8);
                emit_i8(buf, (int8_t)dcx);
                emit_i8(buf, (int8_t)dcy);
                emit_i8(buf, (int8_t)dx);
                emit_i8(buf, (int8_t)dy);
            } else {
                emit_op(buf, OP_QUAD_I16);
                emit_i16(buf, (int16_t)dcx);
                emit_i16(buf, (int16_t)dcy);
                emit_i16(buf, (int16_t)dx);
                emit_i16(buf, (int16_t)dy);
            }
            cur_x = cmd->x; cur_y = cmd->y;
            break;
            
        case PATH_HLINE:
            dx = cmd->x - cur_x;
            if (fits_i8(dx)) {
                emit_op(buf, OP_HLINE_I8);
                emit_i8(buf, (int8_t)dx);
            } else {
                emit_op(buf, OP_HLINE_I16);
                emit_i16(buf, (int16_t)dx);
            }
            cur_x = cmd->x;
            break;
            
        case PATH_VLINE:
            dy = cmd->y - cur_y;
            if (fits_i8(dy)) {
                emit_op(buf, OP_VLINE_I8);
                emit_i8(buf, (int8_t)dy);
            } else {
                emit_op(buf, OP_VLINE_I16);
                emit_i16(buf, (int16_t)dy);
            }
            cur_y = cmd->y;
            break;
            
        case PATH_CLOSE:
            emit_op(buf, OP_CLOSE);
            break;
            
        case PATH_COMPOUND_REF:
            // Emit CALL/CALL_XY/CALL_MAT depending on transform
            if (cmd->xform.is_identity()) {
                emit_op(buf, OP_CALL);
                emit_u16(buf, cmd->glyph_id);
            } else if (cmd->xform.is_offset_only()) {
                emit_op(buf, OP_CALL_XY);
                emit_u16(buf, cmd->glyph_id);
                emit_i16(buf, (int16_t)cmd->xform.tx);
                emit_i16(buf, (int16_t)cmd->xform.ty);
            } else {
                emit_op(buf, OP_CALL_MAT);
                emit_u16(buf, cmd->glyph_id);
                emit_i16(buf, (int16_t)cmd->xform.a);
                emit_i16(buf, (int16_t)cmd->xform.b);
                emit_i16(buf, (int16_t)cmd->xform.c);
                emit_i16(buf, (int16_t)cmd->xform.d);
                emit_i16(buf, (int16_t)cmd->xform.tx);
                emit_i16(buf, (int16_t)cmd->xform.ty);
            }
            break;
        }
    }
    
    emit_op(buf, OP_END);
    return 0;
}
```

---

## Example: Full Pipeline Walkthrough

Let's trace a complete glyph through the system. Consider the letter "V" in a hypothetical font:

### Raw TTF data

Contour 0: 4 points, endpoints at index 3

| Index | On-curve | X | Y |
|-------|----------|---|---|
| 0 | yes | 100 | 0 |
| 1 | yes | 500 | 700 |
| 2 | yes | 300 | 700 |
| 3 | yes | 700 | 0 |

### After decode + implicit point resolution

```
MOVE (100, 0)
LINE (500, 700)
LINE (300, 700)
LINE (700, 0)
CLOSE
```

### After optimization passes

Pass 3 (HLINE/VLINE): No horizontal or vertical segments here.

Pass 4 (I8/I16 selection): Delta values:
- MOVE: dx=100, dy=0 → I8
- LINE: dx=400, dy=700 → I16
- LINE: dx=-200, dy=0 → I8 (dx fits), but dy=0 so VLINE? No, dx≠0.
  Actually this is a horizontal-ish line but not pure H/V. Keep LINE.
  Wait: dy=0, dx=-200 → this IS an HLINE.
- LINE: dx=400, dy=-700 → I16

After Pass 3:
```
MOVE_I8 (100, 0)       → 3 bytes (op + 2×i8)
LINE_I16 (400, 700)    → 5 bytes (op + 2×i16)
HLINE_I16 (-200)       → 3 bytes (op + i16)
LINE_I16 (400, -700)   → 5 bytes (op + 2×i16)
CLOSE                  → 1 byte
END                    → 1 byte
```

Total: **18 bytes** for the "V" glyph.

### Without optimization (all LINE_I16)

```
MOVE_I16 (100, 0)      → 5 bytes
LINE_I16 (400, 700)    → 5 bytes
LINE_I16 (-200, 0)     → 5 bytes
LINE_I16 (400, -700)   → 5 bytes
CLOSE                  → 1 byte
END                    → 1 byte
```

Total: **22 bytes**. Savings: 18%.

### VM execution

At render time (say at 16px, scale = 16.0/2048 × 64 = 0.5 in 26.6):

```
VM starts at (0, 0)

MOVE_I8 100, 0:
  pen.x = 0 + (100 * 0.5) = 50  (26.6: 0.78px)
  pen.y = 0
  pen.sx = 50, pen.sy = 0

LINE_I16 400, 700:
  new_x = 50 + (400 * 0.5) = 250  (26.6: 3.9px)
  new_y = 0 + (700 * 0.5) = 350  (26.6: 5.47px)
  emit_edge(50, 0, 250, 350, winding=+1)
  pen = (250, 350)

HLINE_I16 -200:
  pen.x = 250 + (-200 * 0.5) = 150  (26.6: 2.34px)
  no edge emitted (horizontal)

LINE_I16 400, -700:
  new_x = 150 + (400 * 0.5) = 350  (26.6: 5.47px)
  new_y = 350 + (-700 * 0.5) = 0
  emit_edge(150, 350, 350, 0, winding=-1)
  pen = (350, 0)

CLOSE:
  line from (350, 0) back to (50, 0) — horizontal, no edge
```

Edge buffer after execution:
```
Edge 0: (50, 0) → (250, 350), winding +1
Edge 1: (150, 350) → (350, 0), winding -1
```

(Edge 1 is normalized to `(150, 0) → (350, 350)` with winding +1 after the y-swap normalization, but conceptually it's the same.)

### Rasterization

The rasterizer sorts edges by y, then sweeps across each scanline. For each pixel row, it computes the winding at each x position and writes coverage where winding ≠ 0.

For the "V" at this small size, the result is a 6×6 pixel bitmap with anti-aliased coverage values forming the V shape.

---

## Implementation Plan

### Phase 1: Minimal end-to-end pipeline (≈1500 lines of C)

**Goal**: Render a single simple glyph from a TTF file to a coverage mask.

Files:

| File | Purpose | Est. Lines |
|------|---------|-----------|
| `ttf_parse.c/h` | Binary table parser | 200 |
| `ttf_decode.c/h` | Glyph outline decoder (simple + compound) | 400 |
| `ttf_cmap.c/h` | Character-to-glyph mapping | 150 |
| `vm_ops.h` | Opcode enum and operand format | 50 |
| `vm_compile.c/h` | Path → bytecode compiler + optimizer | 300 |
| `vm_exec.c/h` | VM interpreter + edge emission | 200 |
| `vm_quad.c/h` | Quadratic Bézier flattener | 80 |
| `rasterize.c/h` | Scanline rasterizer | 250 |
| `render.c/h` | Top-level API tying everything together | 70 |

**Milestones:**

1. Parse `head`, `maxp`, `loca`, `glyf` from a TTF file.
2. Decode simple glyph outlines with implicit on-curve point resolution.
3. Compile to bytecode (MOVE/LINE/QUAD/CLOSE/END, I16 only).
4. Execute bytecode, emit edges.
5. Rasterize edge buffer to coverage mask.
6. Write a simple `main()` that renders a glyph to a PGM file.

**Testing:**

- Use a known font (e.g., DejaVu Sans or a purpose-built test font).
- Compare output against stb_truetype or FreeType reference rendering.
- Test glyphs: "I" (all straight lines), "O" (all curves), "V" (mixed), "é" (compound).

### Phase 2: Compact encodings + optimizations (≈500 additional lines)

1. Add I8 opcode variants.
2. Add HLINE/VLINE detection and emission.
3. Add optimization passes (zero-length removal, collinear merge).
4. Add advance width / LSB from `hmtx`.
5. Add compound glyph support with `CALL`/`CALL_XY`.
6. Add glyph caching (bytecode + coverage mask per glyph per size).

### Phase 3: Compound transform support (≈300 additional lines)

1. Add `CALL_MAT` with 2×2 affine transform.
2. Add transform stack in VM.
3. Add compound inlining at compile time for offset-only compounds.
4. Add bounding box precomputation and culling.

### Phase 4: Anti-aliasing and quality (≈400 additional lines)

1. Implement 4× subpixel anti-aliasing.
2. Implement 8× subpixel anti-aliasing.
3. Subpixel positioning (fractional X offset).
4. Tuning: flattening tolerance, coverage blending.

### Phase 5: Performance and integration (≈300 additional lines)

1. Batch opcodes (`LINE_N_I8`, `QUAD_N_I8`).
2. Aligned memory allocation for edge buffer.
3. SIMD-optimized rasterizer inner loop (optional, SSE2/NEON).
4. API for embedding: `ttf_render_glyph()`, `ttf_render_text()`.
5. Zero-allocation mode (caller provides all buffers).

---

## Test Strategy

### Unit tests

1. **TTF parser**: Test against known font files. Verify table offsets and header values.
2. **Glyph decoder**: Decode specific glyphs and compare point counts, contour counts, and coordinates against font inspection tools (ttx from fonttools).
3. **Implicit on-curve**: Test with glyphs that have consecutive off-curve points. Verify midpoint insertion.
4. **Bytecode round-trip**: Compile → execute → verify same path.
5. **Edge emission**: For known paths, verify exact edge list (coordinates and winding).
6. **Rasterizer**: For known edge lists, verify exact coverage mask values.

### Integration tests

1. **Visual comparison**: Render a full ASCII character set and compare against FreeType output. Accept ≤1 level difference per pixel in coverage.
2. **Compound glyphs**: Render accented characters (é, ñ, ö) and verify correct positioning.
3. **Transform compounds**: Render characters with scaled/rotated components (if such glyphs exist in the test font).
4. **Size scaling**: Render the same glyph at sizes 8, 12, 16, 24, 32, 48, 72 and verify reasonable output at each size.
5. **Performance**: Benchmark against stb_truetype. Target: ≥2× throughput for the render phase (after compilation).

### Regression tests

1. **Fuzz testing**: Feed random bytes as "TTF files" and verify no crashes, hangs, or memory corruption.
2. **Edge cases**: Zero-point glyphs, single-point contours, overlapping contours, extremely large coordinates, deeply nested compound glyphs.

---

## Risks, Alternatives, and Open Questions

### Risks

1. **Implicit on-curve point resolution**: Getting this wrong produces visible spikes or missing curves. The contour-walking logic is the most error-prone part of the decoder. **Mitigation**: Extensive testing against ttx-extracted coordinates; compare rendered output against FreeType for every glyph in the test fonts.

2. **Compound glyph transform composition**: Nested compound glyphs with transforms require correct matrix multiplication in fixed-point. Accumulated rounding errors can shift components by a pixel. **Mitigation**: Use 16.16 for transform matrix values; only round to 26.6 at the final pen-update step.

3. **Bézier flattening tolerance**: Too aggressive produces visible faceting on curves; too conservative produces excessive edges and slows the rasterizer. **Mitigation**: Start with 0.5-pixel tolerance; make it configurable; test with CJK fonts that have many large curves.

4. **cmap format 4 complexity**: Format 4 uses a binary search structure that's easy to get wrong. **Mitigation**: Implement format 4 carefully following the spec; test with fonts that use the full range of segment tricks.

5. **Memory allocation in embedded contexts**: The edge buffer and coverage mask require dynamic allocation. Some embedded environments prohibit `malloc`. **Mitigation**: Provide a zero-allocation API where the caller pre-allocates all buffers.

### Alternatives considered

1. **Interpret glyf directly at render time** (no compilation step): Simpler implementation but 3–5× slower because of flag parsing, delta reconstruction, and implicit point resolution on every render. Rejected for performance reasons.

2. **Float-based VM**: Simpler to implement (no fixed-point conversion) but non-deterministic across platforms, slower on FPU-less hardware, and introduces coverage edge cases. Rejected for portability and determinism.

3. **General stack-based VM (like TrueType hinting)**: More flexible but much slower (every coordinate goes through push/pop/add). Rejected because glyph outlines don't need general arithmetic.

4. **Path-emitting VM (Option A) vs Edge-emitting VM (Option B)**: Option A emits path segments that must be separately flattened and converted to edges. Option B flattens inline during VM execution. Chose Option B for performance: one pass instead of two, no intermediate path storage.

5. **Pre-scaled bytecode vs font-unit bytecode**: Pre-scaled eliminates the per-coordinate multiply but requires recompilation for every size. Font-unit bytecode is re-usable across sizes. Chose font-unit for v1 because the multiply cost is small relative to total rendering cost and the caching benefit is significant.

### Open questions

1. **Should we support CFF outlines (OTF fonts)?** CFF uses cubic Béziers and a completely different encoding. Adding support would roughly double the decoder complexity. Recommend deferring to a separate project.

2. **What is the practical bytecode size for a full Latin font?** Need to measure. Estimate: ~50–100 bytes per glyph average, so ~15–30KB for a 300-glyph Latin font. Much smaller than the raw glyf table.

3. **Should compound glyphs be fully inlined or use runtime calls?** Inlining is faster but uses more bytecode (duplicated sub-glyph paths). For frequently-referenced sub-glyphs (like the dot in i/j), the duplication is wasteful. Recommend: inline offset-only compounds; use `CALL` for transform compounds; add a `CALL` optimization in Phase 5 that shares common sub-glyphs.

4. **Subpixel rendering (ClearType-style)?** This requires separate R/G/B coverage computation and depends on display technology. Recommend leaving this as a future extension point — the API should accept a subpixel X offset, but the implementation for ClearType-style rendering is out of scope.

5. **Thread safety?** The compile phase should be reentrant (const input, separate output buffers). The render phase uses per-call VM state. The font data itself is read-only after parsing. So the design is inherently thread-safe as long as each thread has its own VM state. No mutexes needed.

---

## API Reference

### Top-level API (render.h)

```c
// Initialize a font from raw TTF data (does not copy the data;
// caller must keep it alive for the lifetime of the font).
int ttf_font_init(TTFFont *font, const void *ttf_data, size_t ttf_data_len);

// Compile all glyphs into bytecode. Call once after init.
// Optionally pass a desired pixel size for pre-scaling.
int ttf_font_compile(TTFFont *font);

// Render a single glyph to a coverage mask.
// Caller provides the output buffer.
int ttf_render_glyph(const TTFFont *font,
                      uint16_t glyph_id,
                      int pixel_size,
                      CoverageMask *out_mask);

// Render a character by Unicode codepoint.
// Looks up glyph via cmap, then renders.
int ttf_render_char(const TTFFont *font,
                     uint32_t codepoint,
                     int pixel_size,
                     CoverageMask *out_mask);

// Get glyph metrics (advance width, bounding box).
int ttf_glyph_metrics(const TTFFont *font,
                       uint16_t glyph_id,
                       int pixel_size,
                       int *advance, int *x_min, int *y_min,
                       int *width, int *height);

// Clean up.
void ttf_font_free(TTFFont *font);
```

### Zero-allocation API (for embedded)

```c
// Pre-allocate all buffers. After this, render calls never malloc.
typedef struct {
    uint8_t  *edge_buf_mem;
    size_t    edge_buf_size;
    uint8_t  *mask_buf_mem;
    size_t    mask_buf_size;
} TTFRenderBuffers;

int ttf_render_glyph_static(const TTFFont *font,
                              uint16_t glyph_id,
                              int pixel_size,
                              const TTFRenderBuffers *bufs,
                              CoverageMask *out_mask);
```

### VM execution API (vm_exec.h)

```c
// Execute bytecode for a glyph, producing an edge buffer.
int vm_execute(const TTFFont *font,
                uint16_t glyph_id,
                int pixel_size,
                EdgeBuffer *edges);

// Execute with explicit scale (for non-integer pixel sizes).
int vm_execute_scaled(const TTFFont *font,
                       uint16_t glyph_id,
                       fixed_t scale_x,
                       fixed_t scale_y,
                       EdgeBuffer *edges);
```

### Rasterizer API (rasterize.h)

```c
// Rasterize an edge buffer into a coverage mask.
int rasterize(const EdgeBuffer *edges,
               int width, int height,
               int aa_level,    // 1=aliased, 4=4xAA, 8=8xAA
               CoverageMask *out);

// Rasterize with subpixel offset.
int rasterize_subpixel(const EdgeBuffer *edges,
                        int width, int height,
                        int aa_level,
                        fixed_t subpixel_x,
                        fixed_t subpixel_y,
                        CoverageMask *out);
```

---

## File Reference

| File | Layer | Responsibility |
|------|-------|---------------|
| `ttf_parse.c` | Compile | Binary table parsing, table directory lookup |
| `ttf_parse.h` | Compile | Data structures: `TTFont`, read helpers |
| `ttf_decode.c` | Compile | Simple + compound glyph outline decoding |
| `ttf_decode.h` | Compile | Data structures: `GlyphPath`, `PathCmd` |
| `ttf_cmap.c` | Compile | Character-to-glyph mapping (format 4, format 12) |
| `ttf_cmap.h` | Compile | `cmap_lookup()` API |
| `vm_ops.h` | Both | Opcode enum, operand format constants |
| `vm_compile.c` | Compile | Path optimization + bytecode emission |
| `vm_compile.h` | Compile | `compile_glyph()`, optimization pass APIs |
| `vm_exec.c` | Render | VM interpreter loop, edge emission |
| `vm_exec.h` | Render | `vm_execute()`, `GlyphVM` state |
| `vm_quad.c` | Render | Quadratic Bézier flattening to edges |
| `vm_quad.h` | Render | `flatten_quad_to_edges()` |
| `rasterize.c` | Render | Scanline rasterizer, coverage computation |
| `rasterize.h` | Render | `rasterize()`, `CoverageMask`, `Edge` |
| `render.c` | Both | Top-level API, compile + render orchestration |
| `render.h` | Both | Public API: `ttf_font_init`, `ttf_render_glyph`, etc. |

---

## References

1. [OpenType Specification: glyf table](https://learn.microsoft.com/en-us/typography/opentype/spec/glyf) — Binary format for simple and compound glyph outlines.
2. [OpenType Specification: cmap table](https://learn.microsoft.com/en-us/typography/opentype/spec/cmap) — Character-to-glyph mapping formats.
3. [TrueType Reference Manual: glyf](https://developer.apple.com/fonts/TrueType-Reference-Manual/RM06/Chap6glyf.html) — Apple's definitive reference for the glyf table.
4. [TrueType Fundamentals](https://learn.microsoft.com/en-us/typography/opentype/spec/ttch01) — Quadratic Bézier outlines, contour conventions, implicit on-curve points.
5. [stb_truetype.h](https://github.com/nothings/stb/blob/master/stb_truetype.h) — Reference implementation for single-file TTF rendering. Useful for comparison but uses float.
6. [FreeType Scanline Converter](https://freetype.org/freetype2/docs/reference/ft2-raster.html) — Production scanline rasterizer API documentation.
7. [16x AA Font Rendering Using Coverage Masks](https://superluminal.eu/16x-aa-font-rendering-using-coverage-masks-part-iii/) — Coverage mask approach for high-quality anti-aliased text.
