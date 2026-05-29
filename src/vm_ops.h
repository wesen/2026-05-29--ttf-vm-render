// vm_ops.h — Opcode definitions for the glyph-outline VM
#pragma once

#include <cstdint>

namespace ttfvm {

// v1 opcodes — domain-specific geometry bytecode
// All operands are delta-encoded (relative to current point), in font units.
enum Op : uint8_t {
    OP_END        = 0x00,  // —                       Stop execution

    OP_MOVE_I16   = 0x01,  // dx:i16, dy:i16          Move pen, start contour
    OP_LINE_I16   = 0x02,  // dx:i16, dy:i16          Line to
    OP_QUAD_I16   = 0x03,  // dcx:i16, dcy:i16,       Quadratic Bézier to
                           // dx:i16, dy:i16
    OP_HLINE_I16  = 0x04,  // dx:i16                  Horizontal line
    OP_VLINE_I16  = 0x05,  // dy:i16                  Vertical line

    OP_MOVE_I8    = 0x06,  // dx:i8, dy:i8            Move pen (compact)
    OP_LINE_I8    = 0x07,  // dx:i8, dy:i8            Line (compact)
    OP_QUAD_I8    = 0x08,  // dcx:i8, dcy:i8,         Quadratic Bézier (compact)
                           // dx:i8, dy:i8
    OP_HLINE_I8   = 0x09,  // dx:i8                   Horizontal line (compact)
    OP_VLINE_I8   = 0x0A,  // dy:i8                   Vertical line (compact)

    OP_CLOSE      = 0x0B,  // —                       Close current contour
    OP_CALL       = 0x0C,  // glyph_id:u16            Execute sub-glyph (no xform)
    OP_CALL_XY    = 0x0D,  // glyph_id:u16,           Execute sub-glyph with offset
                           // dx:i16, dy:i16
    OP_CALL_MAT   = 0x0E,  // glyph_id:u16,           Execute sub-glyph with 2×2 xform
                           // a:i16, b:i16,
                           // c:i16, d:i16,
                           // dx:i16, dy:i16

    OP_COUNT_     = 0x0F   // number of opcodes
};

// Bytecode reader helper — reads operands from a byte stream
class BytecodeReader {
public:
    explicit BytecodeReader(const uint8_t *pc) : pc_(pc) {}

    uint8_t  read_u8()  { return *pc_++; }
    int8_t   read_i8()  { return static_cast<int8_t>(*pc_++); }
    uint16_t read_u16() { uint16_t v = (uint16_t(pc_[0]) << 8) | pc_[1]; pc_ += 2; return v; }
    int16_t  read_i16() { return static_cast<int16_t>(read_u16()); }

    const uint8_t *ptr() const { return pc_; }

private:
    const uint8_t *pc_;
};

// Bytecode writer helper — emits opcodes + operands
template<size_t MAX_BYTES = 4096>
class BytecodeWriter {
public:
    void op(uint8_t opcode) { buf_[len_++] = opcode; }
    void i8(int8_t v)       { buf_[len_++] = static_cast<uint8_t>(v); }
    void u8(uint8_t v)      { buf_[len_++] = v; }

    void i16(int16_t v) {
        buf_[len_++] = static_cast<uint8_t>((v >> 8) & 0xFF);
        buf_[len_++] = static_cast<uint8_t>(v & 0xFF);
    }
    void u16(uint16_t v) {
        buf_[len_++] = static_cast<uint8_t>((v >> 8) & 0xFF);
        buf_[len_++] = static_cast<uint8_t>(v & 0xFF);
    }

    const uint8_t *data() const { return buf_; }
    size_t size() const { return len_; }
    void reset() { len_ = 0; }

    bool fits_i8(int32_t v) const {
        return v >= -128 && v <= 127;
    }

private:
    uint8_t buf_[MAX_BYTES];
    size_t  len_ = 0;
};

} // namespace ttfvm
