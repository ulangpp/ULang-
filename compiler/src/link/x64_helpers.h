// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Lightweight x86-64 machine-code assembler for native PE/ELF runtime helpers
// (file I/O, CLI args, etc.).

#pragma once

#include <cstdint>
#include <cstring>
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

} // namespace ulang::link::x64
