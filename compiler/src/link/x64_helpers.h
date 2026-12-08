// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Lightweight x86-64 machine-code assembler for native PE/ELF runtime helpers
// (file I/O, CLI args, etc.).

#pragma once

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace ulang::link::x64 {

struct X64Asm {
    std::vector<uint8_t>& buf;
    uint32_t textRVA{0x1000};

    explicit X64Asm(std::vector<uint8_t>& b, uint32_t baseRva = 0x1000)
        : buf(b), textRVA(baseRva) {}

    static constexpr uint8_t RAX = 0, RCX = 1, RDX = 2, RBX = 3;
    static constexpr uint8_t RSP = 4, RBP = 5, RSI = 6, RDI = 7;
    static constexpr uint8_t R8 = 8, R9 = 9, R10 = 10, R11 = 11;
    static constexpr uint8_t R12 = 12, R13 = 13, R14 = 14, R15 = 15;

    static constexpr uint8_t CC_O  = 0x0;
    static constexpr uint8_t CC_NO = 0x1;
    static constexpr uint8_t CC_B  = 0x2;
    static constexpr uint8_t CC_AE = 0x3;
    static constexpr uint8_t CC_E  = 0x4;
    static constexpr uint8_t CC_NE = 0x5;
    static constexpr uint8_t CC_BE = 0x6;
    static constexpr uint8_t CC_A  = 0x7;
    static constexpr uint8_t CC_S  = 0x8;
    static constexpr uint8_t CC_NS = 0x9;
    static constexpr uint8_t CC_P  = 0xA;
    static constexpr uint8_t CC_NP = 0xB;
    static constexpr uint8_t CC_L  = 0xC;
    static constexpr uint8_t CC_GE = 0xD;
    static constexpr uint8_t CC_LE = 0xE;
    static constexpr uint8_t CC_G  = 0xF;

    size_t pos() const { return buf.size(); }
    uint32_t curRva() const { return textRVA + static_cast<uint32_t>(buf.size()); }

    void e8(uint8_t v) { buf.push_back(v); }
    void e32(uint32_t v) {
        for (int i = 0; i < 4; ++i) buf.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    void e64(uint64_t v) {
        for (int i = 0; i < 8; ++i) buf.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    void align16() {
        while (buf.size() % 16 != 0) buf.push_back(0x90);
    }

    uint8_t rexByte(bool w, uint8_t r, uint8_t x, uint8_t b) {
        return static_cast<uint8_t>(0x40 | (w ? 8 : 0) | ((r >> 3) ? 4 : 0) |
                                    ((x >> 3) ? 2 : 0) | ((b >> 3) ? 1 : 0));
    }

    void push(uint8_t r) {
        if (r >= 8) e8(0x41);
        e8(static_cast<uint8_t>(0x50 | (r & 7)));
    }
    void pop(uint8_t r) {
        if (r >= 8) e8(0x41);
        e8(static_cast<uint8_t>(0x58 | (r & 7)));
    }
    void ret() { e8(0xC3); }
    void syscall() { e8(0x0F); e8(0x05); }

    void movRR(uint8_t dst, uint8_t src) {
        e8(rexByte(true, src, 0, dst));
        e8(0x89);
        e8(static_cast<uint8_t>(0xC0 | ((src & 7) << 3) | (dst & 7)));
    }
    void movImm32(uint8_t dst, uint32_t imm) {
        if (dst >= 8) e8(0x41);
        e8(static_cast<uint8_t>(0xB8 | (dst & 7)));
        e32(imm);
    }
    void movImm64(uint8_t dst, uint64_t imm) {
        e8(rexByte(true, 0, 0, dst));
        e8(static_cast<uint8_t>(0xB8 | (dst & 7)));
        e64(imm);
    }

    void aluRR(uint8_t op, uint8_t dst, uint8_t src) {
        e8(rexByte(true, src, 0, dst));
        e8(op);
        e8(static_cast<uint8_t>(0xC0 | ((src & 7) << 3) | (dst & 7)));
    }
    void addRR(uint8_t dst, uint8_t src) { aluRR(0x01, dst, src); }
    void subRR(uint8_t dst, uint8_t src) { aluRR(0x29, dst, src); }
    void cmpRR(uint8_t dst, uint8_t src) { aluRR(0x39, dst, src); }
    void testRR(uint8_t dst, uint8_t src) { aluRR(0x85, dst, src); }
    void xorRR(uint8_t dst, uint8_t src) { aluRR(0x31, dst, src); }
    void imulRR(uint8_t dst, uint8_t src) {
        e8(rexByte(true, dst, 0, src));
        e8(0x0F); e8(0xAF);
        e8(static_cast<uint8_t>(0xC0 | ((dst & 7) << 3) | (src & 7)));
    }
    void divR(uint8_t divisor) {
        e8(rexByte(true, 0, 0, divisor));
        e8(0xF7);
        e8(static_cast<uint8_t>(0xF0 | (divisor & 7)));
    }
    void testImm32(uint8_t dst, uint32_t imm) {
        if (dst >= 8) e8(0x41);
        e8(0xF7);
        e8(static_cast<uint8_t>(0xC0 | (dst & 7)));
        e32(imm);
    }

    void aluRI(uint8_t subop, uint8_t dst, int32_t imm) {
        e8(rexByte(true, 0, 0, dst));
        e8(0x81);
        e8(static_cast<uint8_t>(0xC0 | ((subop & 7) << 3) | (dst & 7)));
        e32(static_cast<uint32_t>(imm));
    }
    void addRI(uint8_t dst, int32_t imm) { aluRI(0, dst, imm); }
    void subRI(uint8_t dst, int32_t imm) { aluRI(5, dst, imm); }
    void cmpRI(uint8_t dst, int32_t imm) { aluRI(7, dst, imm); }

    void cmp32RI(uint8_t dst, int32_t imm) {
        if (dst >= 8) e8(0x41);
        e8(0x81);
        e8(static_cast<uint8_t>(0xF8 | (dst & 7)));
        e32(static_cast<uint32_t>(imm));
    }
    void test32RR(uint8_t dst, uint8_t src) {
        if (dst >= 8 || src >= 8) e8(rexByte(false, src, 0, dst));
        e8(0x85);
        e8(static_cast<uint8_t>(0xC0 | ((src & 7) << 3) | (dst & 7)));
    }

    void shlRI(uint8_t dst, uint8_t cnt) {
        e8(rexByte(true, 0, 0, dst));
        e8(0xC1);
        e8(static_cast<uint8_t>(0xE0 | (dst & 7)));
        e8(cnt);
    }

    void emitMemDisp32(uint8_t regField, uint8_t base, int32_t disp) {
        if ((base & 7) == RSP) {
            e8(static_cast<uint8_t>(0x84 | ((regField & 7) << 3)));
            e8(0x24);
        } else {
            e8(static_cast<uint8_t>(0x80 | ((regField & 7) << 3) | (base & 7)));
        }
        e32(static_cast<uint32_t>(disp));
    }

    void movLoad(uint8_t dst, uint8_t base, int32_t disp = 0) {
        e8(rexByte(true, dst, 0, base));
        e8(0x8B);
        emitMemDisp32(dst, base, disp);
    }
    void movLoad32(uint8_t dst, uint8_t base, int32_t disp = 0) {
        if (dst >= 8 || base >= 8) e8(rexByte(false, dst, 0, base));
        e8(0x8B);
        emitMemDisp32(dst, base, disp);
    }
    void movStore(uint8_t base, int32_t disp, uint8_t src) {
        e8(rexByte(true, src, 0, base));
        e8(0x89);
        emitMemDisp32(src, base, disp);
    }
    void movStoreImm64ToMem(uint8_t base, int32_t disp, int32_t imm32) {
        e8(rexByte(true, 0, 0, base));
        e8(0xC7);
        emitMemDisp32(0, base, disp);
        e32(static_cast<uint32_t>(imm32));
    }
    void leaMem(uint8_t dst, uint8_t base, int32_t disp) {
        e8(rexByte(true, dst, 0, base));
        e8(0x8D);
        emitMemDisp32(dst, base, disp);
    }
    void movzxByte(uint8_t dst, uint8_t base, int32_t disp = 0) {
        if (dst >= 8 || base >= 8) e8(rexByte(false, dst, 0, base));
        e8(0x0F); e8(0xB6);
        emitMemDisp32(dst, base, disp);
    }
    void movStoreByte(uint8_t base, int32_t disp, uint8_t src) {
        if (src >= 4 || base >= 8) e8(rexByte(false, src, 0, base));
        e8(0x88);
        emitMemDisp32(src, base, disp);
    }
    void movStoreByteImm(uint8_t base, int32_t disp, uint8_t imm) {
        if (base >= 8) e8(rexByte(false, 0, 0, base));
        e8(0xC6);
        emitMemDisp32(0, base, disp);
        e8(imm);
    }

    // RIP-relative helpers (when `targetRva` is known relative to `textRVA`)
    void leaRip(uint8_t dst, uint32_t targetRva) {
        e8(rexByte(true, dst, 0, 0));
        e8(0x8D);
        e8(static_cast<uint8_t>(0x05 | ((dst & 7) << 3)));
        int32_t disp = static_cast<int32_t>(targetRva) - static_cast<int32_t>(curRva() + 4);
        e32(static_cast<uint32_t>(disp));
    }
    void callRipMem(uint32_t iatRva) {
        e8(0xFF); e8(0x15);
        int32_t disp = static_cast<int32_t>(iatRva) - static_cast<int32_t>(curRva() + 4);
        e32(static_cast<uint32_t>(disp));
    }
    void movStoreRip(uint32_t memRva, uint8_t src) {
        e8(rexByte(true, src, 0, 0));
        e8(0x89);
        e8(static_cast<uint8_t>(0x05 | ((src & 7) << 3)));
        int32_t disp = static_cast<int32_t>(memRva) - static_cast<int32_t>(curRva() + 4);
        e32(static_cast<uint32_t>(disp));
    }
    void movLoadRip(uint8_t dst, uint32_t memRva) {
        e8(rexByte(true, dst, 0, 0));
        e8(0x8B);
        e8(static_cast<uint8_t>(0x05 | ((dst & 7) << 3)));
        int32_t disp = static_cast<int32_t>(memRva) - static_cast<int32_t>(curRva() + 4);
        e32(static_cast<uint32_t>(disp));
    }

    void callTo(uint32_t targetOff) {
        e8(0xE8);
        int32_t rel = static_cast<int32_t>(targetOff) - static_cast<int32_t>(pos() + 4);
        e32(static_cast<uint32_t>(rel));
    }
    size_t jmpPlaceholder() { e8(0xE9); size_t p = pos(); e32(0); return p; }
    size_t jccPlaceholder(uint8_t cc) { e8(0x0F); e8(static_cast<uint8_t>(0x80 | cc)); size_t p = pos(); e32(0); return p; }
    void jmpTo(size_t targetOff) {
        e8(0xE9);
        int32_t rel = static_cast<int32_t>(targetOff) - static_cast<int32_t>(pos() + 4);
        e32(static_cast<uint32_t>(rel));
    }
    void patchRel32(size_t at, size_t targetOff) {
        int32_t rel = static_cast<int32_t>(targetOff) - static_cast<int32_t>(at + 4);
        std::memcpy(&buf[at], &rel, 4);
    }
};

// Emits `ulang_float_to_str`: XMM0 = double, returns RAX = ULang string.
//
// The value is scaled by 1e6, rounded to the nearest integer and rendered with
// up to six fractional digits (trailing zeros are trimmed).  Rendering happens
// into a small stack buffer first so the result can be allocated with the
// program's own allocator.  `allocArgReg` selects the register used by the
// target's allocator (RCX on Win64, RDI on SysV).
inline uint32_t emitFloatToStrHelper(X64Asm& a, uint32_t allocOff,
                                     uint8_t allocArgReg = X64Asm::RDI) {
    a.align16();
    const uint32_t helperOff = static_cast<uint32_t>(a.pos());

    auto raw = [&](std::initializer_list<uint8_t> bytes) {
        for (uint8_t b : bytes) a.e8(b);
    };

    // Prologue: preserve callee-saved registers, reserve a 96-byte buffer.
    a.push(X64Asm::RBX);
    a.push(X64Asm::R12);
    a.push(X64Asm::R13);
    a.push(X64Asm::R14);
    a.push(X64Asm::R15);
    a.subRI(X64Asm::RSP, 96);

    // Detect the sign and take the absolute value.
    a.xorRR(X64Asm::R12, X64Asm::R12);
    raw({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
    a.testRR(X64Asm::RAX, X64Asm::RAX);
    size_t jNotNeg = a.jccPlaceholder(X64Asm::CC_NS);
    a.movImm32(X64Asm::R12, 1);
    a.movImm64(X64Asm::RCX, 0x7FFFFFFFFFFFFFFFull);
    a.aluRR(0x21, X64Asm::RAX, X64Asm::RCX);            // and rax, rcx
    raw({0x66, 0x48, 0x0F, 0x6E, 0xC0});               // movq xmm0, rax
    a.patchRel32(jNotNeg, a.pos());

    // scaled = (uint64)(abs(x) * 1e6 + 0.5)
    a.movImm64(X64Asm::RAX, 0x412E848000000000ull);      // 1e6
    raw({0x66, 0x48, 0x0F, 0x6E, 0xC8});               // movq xmm1, rax
    raw({0xF2, 0x0F, 0x59, 0xC1});                     // mulsd xmm0, xmm1
    a.movImm64(X64Asm::RAX, 0x3FE0000000000000ull);      // 0.5
    raw({0x66, 0x48, 0x0F, 0x6E, 0xC8});               // movq xmm1, rax
    raw({0xF2, 0x0F, 0x58, 0xC1});                     // addsd xmm0, xmm1
    raw({0xF2, 0x48, 0x0F, 0x2C, 0xC0});               // cvttsd2si rax, xmm0

    // rbx = end of the backwards-writing stack buffer.
    a.leaMem(X64Asm::RBX, X64Asm::RSP, 95);

    // intPart = scaled / 1e6 (r15), fracPart = scaled % 1e6 (r14).
    a.xorRR(X64Asm::RDX, X64Asm::RDX);
    a.movImm64(X64Asm::RCX, 1000000ull);
    a.divR(X64Asm::RCX);
    a.movRR(X64Asm::R15, X64Asm::RAX);
    a.movRR(X64Asm::R14, X64Asm::RDX);

    // Count significant fractional digits (r13): 6, minus trailing zeros.
    a.xorRR(X64Asm::R13, X64Asm::R13);
    a.testRR(X64Asm::R14, X64Asm::R14);
    size_t jNoFrac = a.jccPlaceholder(X64Asm::CC_E);
    a.movImm32(X64Asm::R13, 6);
    size_t trimLoop = a.pos();
    a.movRR(X64Asm::RAX, X64Asm::R14);
    a.xorRR(X64Asm::RDX, X64Asm::RDX);
    a.movImm32(X64Asm::RCX, 10);
    a.divR(X64Asm::RCX);
    a.testRR(X64Asm::RDX, X64Asm::RDX);
    size_t jTrimDone = a.jccPlaceholder(X64Asm::CC_NE);
    a.movRR(X64Asm::R14, X64Asm::RAX);
    a.subRI(X64Asm::R13, 1);
    a.jmpTo(trimLoop);
    a.patchRel32(jTrimDone, a.pos());
    a.patchRel32(jNoFrac, a.pos());

    // Emit exactly r13 fractional digits (zero padded), then '.'.
    a.testRR(X64Asm::R13, X64Asm::R13);
    size_t jSkipFracDigits = a.jccPlaceholder(X64Asm::CC_E);
    a.movRR(X64Asm::RCX, X64Asm::R13);
    a.movRR(X64Asm::RAX, X64Asm::R14);
    size_t fracLoop = a.pos();
    a.xorRR(X64Asm::RDX, X64Asm::RDX);
    a.movImm32(X64Asm::R9, 10);
    a.divR(X64Asm::R9);
    a.addRI(X64Asm::RDX, '0');
    a.subRI(X64Asm::RBX, 1);
    a.movStoreByte(X64Asm::RBX, 0, X64Asm::RDX);
    a.subRI(X64Asm::RCX, 1);
    size_t jFracMore = a.jccPlaceholder(X64Asm::CC_NE);
    a.patchRel32(jFracMore, fracLoop);
    a.subRI(X64Asm::RBX, 1);
    a.movStoreByteImm(X64Asm::RBX, 0, '.');
    a.patchRel32(jSkipFracDigits, a.pos());

    // Emit integer digits (at least one).
    a.movRR(X64Asm::RAX, X64Asm::R15);
    size_t intLoop = a.pos();
    a.xorRR(X64Asm::RDX, X64Asm::RDX);
    a.movImm32(X64Asm::R9, 10);
    a.divR(X64Asm::R9);
    a.addRI(X64Asm::RDX, '0');
    a.subRI(X64Asm::RBX, 1);
    a.movStoreByte(X64Asm::RBX, 0, X64Asm::RDX);
    a.testRR(X64Asm::RAX, X64Asm::RAX);
    size_t jIntMore = a.jccPlaceholder(X64Asm::CC_NE);
    a.patchRel32(jIntMore, intLoop);

    // Prepend the sign.
    a.testRR(X64Asm::R12, X64Asm::R12);
    size_t jNoSign = a.jccPlaceholder(X64Asm::CC_E);
    a.subRI(X64Asm::RBX, 1);
    a.movStoreByteImm(X64Asm::RBX, 0, '-');
    a.patchRel32(jNoSign, a.pos());

    // r13 = length; allocate length + 9 (header + NUL).
    a.leaMem(X64Asm::RAX, X64Asm::RSP, 95);
    a.subRR(X64Asm::RAX, X64Asm::RBX);
    a.movRR(X64Asm::R13, X64Asm::RAX);
    a.movRR(allocArgReg, X64Asm::R13);
    a.addRI(allocArgReg, 9);
    a.callTo(allocOff);

    // Write the length header, copy the digits and terminate the string.
    a.movStore(X64Asm::RAX, 0, X64Asm::R13);
    a.movRR(X64Asm::R14, X64Asm::RAX);
    a.addRI(X64Asm::R14, 8);
    a.movRR(X64Asm::RSI, X64Asm::RBX);
    a.movRR(X64Asm::RDI, X64Asm::R14);
    a.movRR(X64Asm::RCX, X64Asm::R13);
    size_t copyLoop = a.pos();
    a.testRR(X64Asm::RCX, X64Asm::RCX);
    size_t jCopyDone = a.jccPlaceholder(X64Asm::CC_E);
    a.movzxByte(X64Asm::R8, X64Asm::RSI, 0);
    a.movStoreByte(X64Asm::RDI, 0, X64Asm::R8);
    a.addRI(X64Asm::RSI, 1);
    a.addRI(X64Asm::RDI, 1);
    a.subRI(X64Asm::RCX, 1);
    a.jmpTo(copyLoop);
    a.patchRel32(jCopyDone, a.pos());
    a.movStoreByteImm(X64Asm::RDI, 0, 0);

    // Epilogue.
    a.addRI(X64Asm::RSP, 96);
    a.pop(X64Asm::R15);
    a.pop(X64Asm::R14);
    a.pop(X64Asm::R13);
    a.pop(X64Asm::R12);
    a.pop(X64Asm::RBX);
    a.ret();
    return helperOff;
}

// Emits `ulang_str_to_float`: arg0 (`RCX` on Win64, `RDI` on SysV) = string
// handle/heap pointer -> `RAX` = double (raw IEEE-754 bits).
// Uses `strPtrOff` to resolve literal offsets vs heap pointers.
inline uint32_t emitStrToFloatHelper(X64Asm& a, uint32_t strPtrOff) {
    a.align16();
    const uint32_t helperOff = static_cast<uint32_t>(a.pos());

    auto raw = [&](std::initializer_list<uint8_t> bytes) {
        for (uint8_t b : bytes) a.e8(b);
    };

    // Resolve string handle/pointer into RAX (ULangString*: +0 len, +8 inline bytes).
    a.subRI(X64Asm::RSP, 8);
    a.callTo(strPtrOff);
    a.addRI(X64Asm::RSP, 8);

    a.movLoad(X64Asm::RCX, X64Asm::RAX, 0);     // rcx = length
    a.leaMem(X64Asm::RDX, X64Asm::RAX, 8);      // rdx = char data

    // Skip leading ASCII whitespace (' ', '\t', '\r', '\n').
    size_t skipWs = a.pos();
    a.testRR(X64Asm::RCX, X64Asm::RCX);
    size_t jWsEmpty = a.jccPlaceholder(X64Asm::CC_E);
    a.movzxByte(X64Asm::R9, X64Asm::RDX, 0);
    a.cmp32RI(X64Asm::R9, ' ');
    size_t jIsWs1 = a.jccPlaceholder(X64Asm::CC_E);
    a.cmp32RI(X64Asm::R9, '\t');
    size_t jIsWs2 = a.jccPlaceholder(X64Asm::CC_E);
    a.cmp32RI(X64Asm::R9, '\r');
    size_t jIsWs3 = a.jccPlaceholder(X64Asm::CC_E);
    a.cmp32RI(X64Asm::R9, '\n');
    size_t jNotWs = a.jccPlaceholder(X64Asm::CC_NE);
    a.patchRel32(jIsWs1, a.pos());
    a.patchRel32(jIsWs2, a.pos());
    a.patchRel32(jIsWs3, a.pos());
    a.addRI(X64Asm::RDX, 1);
    a.subRI(X64Asm::RCX, 1);
    a.jmpTo(skipWs);
    a.patchRel32(jNotWs, a.pos());
    a.patchRel32(jWsEmpty, a.pos());

    // Optional '-' or '+' sign -> R8 = 1 if negative.
    a.xorRR(X64Asm::R8, X64Asm::R8);
    a.testRR(X64Asm::RCX, X64Asm::RCX);
    size_t jEmptyEarly = a.jccPlaceholder(X64Asm::CC_E);
    a.movzxByte(X64Asm::R9, X64Asm::RDX, 0);
    a.cmp32RI(X64Asm::R9, '-');
    size_t jNotMinus = a.jccPlaceholder(X64Asm::CC_NE);
    a.movImm32(X64Asm::R8, 1);
    a.addRI(X64Asm::RDX, 1);
    a.subRI(X64Asm::RCX, 1);
    size_t jmpAfterSign = a.jmpPlaceholder();
    a.patchRel32(jNotMinus, a.pos());
    a.cmp32RI(X64Asm::R9, '+');
    size_t jNotPlus = a.jccPlaceholder(X64Asm::CC_NE);
    a.addRI(X64Asm::RDX, 1);
    a.subRI(X64Asm::RCX, 1);
    a.patchRel32(jNotPlus, a.pos());
    a.patchRel32(jmpAfterSign, a.pos());
    a.patchRel32(jEmptyEarly, a.pos());

    // RAX = integer mantissa, R10 = fractional digit count, R11 = seenDot (0/1).
    a.xorRR(X64Asm::RAX, X64Asm::RAX);
    a.xorRR(X64Asm::R10, X64Asm::R10);
    a.xorRR(X64Asm::R11, X64Asm::R11);

    size_t parseTop = a.pos();
    a.testRR(X64Asm::RCX, X64Asm::RCX);
    size_t jParseEnd = a.jccPlaceholder(X64Asm::CC_E);
    a.movzxByte(X64Asm::R9, X64Asm::RDX, 0);
    a.cmp32RI(X64Asm::R9, '.');
    size_t jNotDot = a.jccPlaceholder(X64Asm::CC_NE);
    a.testRR(X64Asm::R11, X64Asm::R11);
    size_t jSecondDot = a.jccPlaceholder(X64Asm::CC_NE);
    a.movImm32(X64Asm::R11, 1);
    size_t jmpNextChar1 = a.jmpPlaceholder();

    a.patchRel32(jNotDot, a.pos());
    a.subRI(X64Asm::R9, '0');
    a.cmp32RI(X64Asm::R9, 9);
    size_t jNotDigit = a.jccPlaceholder(X64Asm::CC_A);
    // Multiply mantissa by 10 and add digit using only caller-saved registers.
    a.addRR(X64Asm::RAX, X64Asm::RAX);          // rax = 2 * m
    a.addRR(X64Asm::R9, X64Asm::RAX);           // r9  = 2 * m + digit
    a.shlRI(X64Asm::RAX, 2);                    // rax = 8 * m
    a.addRR(X64Asm::RAX, X64Asm::R9);           // rax = 10 * m + digit
    a.addRR(X64Asm::R10, X64Asm::R11);          // fracDigits += seenDot

    size_t nextCharPos = a.pos();
    a.patchRel32(jmpNextChar1, nextCharPos);
    a.addRI(X64Asm::RDX, 1);
    a.subRI(X64Asm::RCX, 1);
    a.jmpTo(parseTop);

    a.patchRel32(jSecondDot, a.pos());
    a.patchRel32(jNotDigit, a.pos());
    a.patchRel32(jParseEnd, a.pos());

    // Convert mantissa to double in XMM0 and divide by 10.0 R10 times.
    raw({0xF2, 0x48, 0x0F, 0x2A, 0xC0});        // cvtsi2sd xmm0, rax
    a.testRR(X64Asm::R10, X64Asm::R10);
    size_t jNoDiv = a.jccPlaceholder(X64Asm::CC_E);
    a.movImm64(X64Asm::RCX, 0x4024000000000000ull); // 10.0
    raw({0x66, 0x48, 0x0F, 0x6E, 0xC9});        // movq xmm1, rcx
    size_t divLoop = a.pos();
    raw({0xF2, 0x0F, 0x5E, 0xC1});              // divsd xmm0, xmm1
    a.subRI(X64Asm::R10, 1);
    size_t jDivMore = a.jccPlaceholder(X64Asm::CC_NE);
    a.patchRel32(jDivMore, divLoop);
    a.patchRel32(jNoDiv, a.pos());

    // Move double bits into RAX and apply sign bit if negative.
    raw({0x66, 0x48, 0x0F, 0x7E, 0xC0});        // movq rax, xmm0
    a.testRR(X64Asm::R8, X64Asm::R8);
    size_t jNoSign = a.jccPlaceholder(X64Asm::CC_E);
    a.movImm64(X64Asm::RCX, 0x8000000000000000ull);
    a.aluRR(0x31, X64Asm::RAX, X64Asm::RCX);   // xor rax, rcx
    a.patchRel32(jNoSign, a.pos());

    a.ret();
    return helperOff;
}

} // namespace ulang::link::x64
