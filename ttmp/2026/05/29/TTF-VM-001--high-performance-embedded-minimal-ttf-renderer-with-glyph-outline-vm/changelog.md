# Changelog

## 2026-05-29

- Initial workspace created
- Step 1: Wrote comprehensive architecture and implementation guide (~70KB). Covers full pipeline (TTF parse → decode → normalize → compile → VM execute → edge emit → rasterize), 15-opcode v1 spec, all VM primitives with pseudocode, Bézier flattener, scanline rasterizer, 7 optimization passes, 5-phase implementation plan, API reference, test strategy, risks/alternatives/open questions.


## 2026-05-29

Step 2: Phase 1 C++ implementation complete (commit f4d4f46). 12 source files, ~2320 lines. End-to-end pipeline working: TTF parse → decode → compile → VM execute → edge emit → rasterize. Fixed 3 critical bugs (flag bytes, Y-flip, winding). Renders I/n/O/o/V correctly.

### Related Files

- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/rasterize.h — Scanline rasterizer with winding fix
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/render.h — Top-level API and Y-flip logic
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/ttf_decode.h — Glyph decoder with flag byte fix
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/vm_exec.h — VM interpreter and primitives


## 2026-05-29

Step 5: Batch glyph atlas with 98 rendered PNGs + VM disassembly report (commit b643c5c)

### Related Files

- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/batch_render.cpp — New batch renderer tool
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/glyph-atlas/glyph-atlas.md — Glyph atlas report


## 2026-05-29

Step 6: Glyph atlas v2 with 8x upscale, black-on-white, stb_truetype comparison (commit 31a1ce5)

### Related Files

- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/batch_render.cpp — Rewritten with stb_truetype comparison + PNG output


## 2026-05-29

Step 7: Fixed gray counter lines — winding negation on swap + disabled normalization (commit 2455df6)

### Related Files

- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/rasterize.h — Winding negation on swap + crossing merge + edge filter
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/render.h — Cell-relative out_y from ascender
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/ttf_parse.h — Added ascender/descender from hhea
- /home/manuel/code/wesen/2026-05-29--ttf-vm-render/src/vm_compile.h — Disabled opt_normalize_winding

