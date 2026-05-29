---
Title: ""
Ticket: ""
Status: ""
Topics: []
DocType: ""
Intent: ""
Owners: []
RelatedFiles:
    - Path: ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/reference/01-investigation-diary.md
      Note: Chronological investigation diary capturing design decisions
ExternalSources: []
Summary: ""
LastUpdated: 0001-01-01T00:00:00Z
WhatFor: ""
WhenToUse: ""
---


# Diary

## Goal

Capture the design and documentation journey for the high-performance embedded minimal TTF renderer with glyph-outline VM (ticket TTF-VM-001).

## Step 1: Ticket creation and initial design document

Created the docmgr ticket TTF-VM-001 and wrote a comprehensive architecture and implementation guide based on the user's ChatGPT design specs. The document covers the full pipeline from TTF binary parsing through VM execution to rasterization, with fixed-point arithmetic throughout.

### Prompt Context

**User prompt (verbatim):** "Create a new docmgr ticket to create a high performance embedded minimal TTF renderer. I'm attaching preliminary design and specs from chatgpt. Use the VM as a **glyph-outline VM**, not as a clone of TrueType's hinting VM. ... Create a detailed analysis / design / implementation guide that is for a new intern, explaining all the parts of the system needed to understand what it is, with prose paragraphs and bullet points and pseudocode and diagrams and api references and file references. It should be very clear and technical. Store in the ticket and then upload to remarkable. Keep a diary as you work."

**Assistant interpretation:** Create a docmgr ticket and write an exhaustive, intern-ready design/implementation guide for a TTF renderer using a domain-specific glyph-outline VM, then upload to reMarkable.

**Inferred user intent:** Produce a complete, self-contained technical document that a new engineer could read and implement the system from, covering all layers (TTF parsing, glyph decoding, VM compilation, VM execution, edge emission, rasterization) with concrete pseudocode and API contracts.

**Commit (code):** e8ed589 — "TTF-VM-001: Add architecture and implementation guide + diary"

### What I did

- Created docmgr ticket TTF-VM-001 with topics `ttf,vm,rasterizer,embedded,typography`.
- Created design doc "Architecture and Implementation Guide" and reference doc "Investigation diary".
- Researched TTF glyf/cmap/loca table specifications via web search.
- Researched stb_truetype, FreeType rasterizer, and coverage mask approaches.
- Wrote the full design document (~70KB) covering:
  - Executive summary
  - Problem statement and scope
  - Current-state analysis of TrueType glyph data (binary formats, flag encoding, implicit on-curve points, compound glyph structure)
  - Gap analysis vs FreeType/stb_truetype
  - Proposed architecture (two-phase: compile + render)
  - Core VM design (domain-specific bytecode, not general stack machine)
  - Complete opcode specification (15 opcodes for v1)
  - VM primitive functions with pseudocode (vm_move, vm_line, vm_hline, vm_vline, vm_quad, vm_close, vm_call*)
  - Quadratic Bézier flattening algorithm (adaptive recursive midpoint subdivision)
  - Edge buffer and rasterizer design (active edge table, non-zero winding, subpixel AA)
  - Compile phase: TTF parser, glyph decoder, cmap lookup (all with pseudocode)
  - Optimization passes (7 passes with pseudocode)
  - Bytecode emitter with pseudocode
  - Full pipeline walkthrough (letter "V" traced from raw TTF through VM to coverage mask)
  - Implementation plan (5 phases, ~3000 lines total, file breakdown)
  - Test strategy (unit, integration, regression)
  - Risks, alternatives, open questions
  - Complete API reference
  - File reference table

### Why

The user needs a single, comprehensive document that serves as both a design specification and an implementation guide. Writing it upfront ensures all design decisions are documented before any code is written, and provides a reference for the diary as implementation proceeds.

### What worked

- Using the user's ChatGPT specs as a starting point and expanding them with concrete TTF format details from the OpenType specification.
- The edge-emitting VM approach (Option B) produces a clean architecture where the VM is a thin interpreter that directly feeds the rasterizer.
- Fixed-point 26.6 arithmetic throughout avoids platform-specific float behavior.
- The full pipeline walkthrough (letter "V") concretizes the abstract architecture.

### What didn't work

- N/A (first step, no failures yet)

### What I learned

- The TrueType glyf table flag encoding is more complex than it appears: the repeat-count mechanism, the dual-use of bits 3/4 and 5/6 for x/y same/different sign, and the delta encoding all interact. The decoder must handle all combinations correctly.
- Implicit on-curve point resolution is the trickiest part of the decoder. The contour-walking logic must handle all-off-curve starts, wrap-around at contour boundaries, and the transition from the end of a contour back to the first point.
- The F2Dot14 fixed-point format used in compound glyph transforms (2 integer bits + 14 fractional bits) needs careful conversion to 16.16 for the VM's internal use.

### What was tricky to build

- Getting the implicit on-curve point logic right in pseudocode. The original spec is ambiguous about what happens when the first point is off-curve and the contour wraps around. The solution is to start the contour walk at the first on-curve point, and if all points are off-curve, use the midpoint of the first and last points as the implicit start.
- Choosing between font-unit operands (size-independent bytecode, reusable cache) vs pre-scaled operands (faster execution but per-size compilation). The tradeoff hinges on whether the per-coordinate multiply is significant relative to total rendering cost. Analysis suggests it's <5% of total, so font-unit wins for caching.

### What warrants a second pair of eyes

- The quadratic Bézier flattening tolerance calculation. The cross-product squared vs length-squared comparison avoids a division but the threshold value (1024 for 0.5px tolerance in 26.6) should be verified with test fonts.
- The contour-walking algorithm for implicit on-curve points. This is the most error-prone part of the entire pipeline and should be tested against ttx-extracted coordinates for every glyph in at least 3 test fonts.
- The edge normalization (ensuring y0 ≤ y1) and winding sign derivation. If this is wrong, the rasterizer will produce inverted or missing fills.

### What should be done in the future

- Implement Phase 1 of the implementation plan and test against FreeType reference rendering.
- Measure actual bytecode sizes for a full Latin font to validate the 50–100 bytes/glyph estimate.
- Benchmark the VM interpreter against direct glyf interpretation to quantify the compilation speedup.

### Code review instructions

- Start with `design-doc/01-architecture-and-implementation-guide.md`.
- Focus on the "VM Primitive Functions" section and the "Quadratic Bézier flattening" subsection — these contain the most complex logic.
- Verify the glyph decoder pseudocode against the OpenType glyf spec.
- Check the edge emission / rasterizer pseudocode for off-by-one errors in the coverage calculation.

### Technical details

- TTF file used for design: generic (no specific font required for design phase).
- Key specs referenced: OpenType 1.9.1 glyf/cmap/ttch01, Apple TrueType Reference Manual.
- Fixed-point format: 26.6 (range ±33M pixels, 1/64 subpixel precision).
- Transform format: 2×2 matrix in 16.16, translation in 26.6.
- v1 opcode count: 15 (END, MOVE/LINE/QUAD I8+I16, HLINE/VLINE I8+I16, CLOSE, CALL/CALL_XY/CALL_MAT).

## Step 2: Phase 1 implementation in C++

Implemented the complete end-to-end pipeline in C++ with embedded-friendly static allocation. The system compiles TTF glyphs into domain-specific bytecode and executes it through a VM that emits edges into a rasterizer. All rendering uses fixed-point 26.6 arithmetic with no floating-point on the hot path.

### Prompt Context

**User prompt (verbatim):** (see Step 1)

**Assistant interpretation:** Implement Phase 1 of the design in C++, using embedded-friendly patterns (static allocation, no heap on hot path, no exceptions, no RTTI). Keep diary, commit at intervals.

**Inferred user intent:** Get a working end-to-end renderer that can take a TTF file, compile glyphs to VM bytecode, execute the VM, and produce coverage mask output — all in C++ suitable for embedded use.

**Commit (code):** f4d4f46 — "Phase 1: Implement TTF glyph-outline VM renderer in C++"

### What I did

- Created 12 source files implementing the full pipeline (vm_types.h, vm_ops.h, ttf_parse.h, ttf_cmap.h, ttf_decode.h, vm_compile.h, vm_exec.h, vm_quad.h, rasterize.h, render.h, main.cpp, Makefile).
- Debugged and fixed three critical bugs: TTF flag byte interpretation, Y-axis flip with winding negation, edge winding normalization interaction.
- Successfully renders glyphs I, n, O, o, V from Go-Regular.ttf at 32px.

### Why

C++ with embedded-friendly patterns. Static allocation via template parameters. No exceptions/RTTI for binary size.

### What worked

- Domain-specific bytecode VM: clean switch dispatch, fast execution.
- Template-parameterized buffer sizes for memory tuning.
- Adaptive Bézier flattening with tolerance-based subdivision.
- Contour winding normalization via shoelace formula.
- PGM output for visual debugging.

### What didn't work

1. Signed byte interpretation for TTF deltas (double-applied sign).
2. Y-flip without winding negation (filled everything).
3. Edge normalization in emit_edge (broke non-zero winding).
4. CompiledFont on stack (256MB → stack overflow).

### What I learned

- TTF flag encoding is tricky (repeat mechanism, dual-interpretation bits).
- Y-axis conventions are a consistent source of bugs.
- Non-zero winding requires winding values to represent contour direction, not geometric direction.
- TTF contour winding direction is not always consistent across fonts.

### What was tricky to build

Y-flip + winding interaction. After flipping Y, edge directions reverse. Negating winding at flip time, then normalizing without touching winding, preserves semantic meaning across the coordinate transformation.

### What warrants a second pair of eyes

- decode_simple_glyph implicit on-curve point resolution (edge cases).
- Contour winding normalization (currently converts QUAD→LINE on reversal).
- Rasterizer coverage computation at pixel boundaries.

### What should be done in the future

- Fix remaining rasterizer artifacts on A, e glyphs.
- Add compound glyph CALL/CALL_MAT runtime and test with accented characters.
- Benchmark against stb_truetype.
- Add batch opcodes (LINE_N_I8, QUAD_N_I8).
- Test with CJK fonts.
- Add zero-allocation API variant.
- Consider even-odd fill as fallback.

### Code review instructions

- Start with src/render.h → vm_exec.h → vm_quad.h.
- Trace Y-flip + winding in render.h::execute_and_rasterize().
- Check flag interpretation in ttf_decode.h.
- Verify rasterizer crossing computation in rasterize.h.

### Technical details

- Compiled: g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
- 12 headers + 1 .cpp, ~2320 lines total
- Test font: Go-Regular.ttf (666 glyphs, unitsPerEm=2048)
- Bytecode sizes: I=41B, V=36B, A=56B, O=157B, n=72B
- Renders to PGM (8-bit grayscale coverage mask)
DIARY_EOF

## Step 3: Debugging session — identified TTF decoder coordinate bug

Spent time debugging why glyph 'l' (U+006C) renders empty while most other glyphs work. Traced the issue to the TTF flag/coordinate parser: for certain flag byte patterns, the decoded coordinates are completely wrong (e.g., X=5165 instead of 351 for glyph 'l'). The issue is that the flag byte parsing or the subsequent coordinate data reading is consuming bytes at the wrong offsets, causing all downstream coordinates to be garbage. The bytecode compiled from these wrong coordinates produces edges that are off-screen.

**Known working glyphs**: I, H, V, O, o, n (simple stems + curves)
**Known broken glyphs**: l (empty), A (crossbar artifacts), e (counter artifacts)

### What should be done next

1. Debug the TTF decoder's flag/coordinate parsing for glyph 'l' by comparing byte-by-byte against a known-correct parser (fonttools).
2. The core VM + rasterizer architecture is sound — the issue is entirely in the TTF input parsing.
3. After fixing the decoder, re-verify all glyphs and test compound glyphs.
