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

