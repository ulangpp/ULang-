// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Shared AArch64 machine-code runtime helper emitters used across ELF64,
// PE32+, UEFI, and bare-metal ARM64 linkers.

#pragma once

#include "codegen/arm64/codegen.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ulang::link::arm64 {

struct Arm64Asm {
    std::vector<uint8_t>& buf;
    uint64_t baseVa{0};

    explicit Arm64Asm(std::vector<uint8_t>& b, uint64_t va = 0)
        : buf(b), baseVa(va) {}

    size_t pos() const { return buf.size(); }
    uint64_t curVa() const { return baseVa + buf.size(); }

    void e32(uint32_t insn) {
        buf.push_back(static_cast<uint8_t>(insn));
        buf.push_back(static_cast<uint8_t>(insn >> 8));
        buf.push_back(static_cast<uint8_t>(insn >> 16));
        buf.push_back(static_cast<uint8_t>(insn >> 24));
    }

    void align16() {
        while (buf.size() % 16 != 0) buf.push_back(0);
    }

    // Registers: 0..30, 31 = SP or XZR depending on instruction
    static constexpr uint8_t FP = 29;
    static constexpr uint8_t LR = 30;
    static constexpr uint8_t SP = 31;
    static constexpr uint8_t XZR = 31;

    // Condition codes
    static constexpr uint8_t EQ = 0;
    static constexpr uint8_t NE = 1;
    static constexpr uint8_t HS = 2;
    static constexpr uint8_t LO = 3;
    static constexpr uint8_t MI = 4;
    static constexpr uint8_t PL = 5;
    static constexpr uint8_t HI = 8;
    static constexpr uint8_t LS = 9;
    static constexpr uint8_t GE = 10;
    static constexpr uint8_t LT = 11;
    static constexpr uint8_t GT = 12;
    static constexpr uint8_t LE = 13;

    void movReg(uint8_t rd, uint8_t rn) {
        e32(0xAA0003E0u | (static_cast<uint32_t>(rn) << 16) | rd);
    }
    void movFromSp(uint8_t rd) { addImm(rd, SP, 0); }
    void movToSp(uint8_t rn) { addImm(SP, rn, 0); }

    void movz(uint8_t rd, uint16_t imm, uint8_t shift = 0) {
        uint32_t hw = shift / 16;
        e32(0xD2800000u | (hw << 21) | (static_cast<uint32_t>(imm) << 5) | rd);
    }
    void movn(uint8_t rd, uint16_t imm, uint8_t shift = 0) {
        uint32_t hw = shift / 16;
        e32(0x92800000u | (hw << 21) | (static_cast<uint32_t>(imm) << 5) | rd);
    }
    void movk(uint8_t rd, uint16_t imm, uint8_t shift) {
        uint32_t hw = shift / 16;
        e32(0xF2800000u | (hw << 21) | (static_cast<uint32_t>(imm) << 5) | rd);
    }
    void movImm64(uint8_t rd, uint64_t val) {
        uint16_t w0 = static_cast<uint16_t>(val);
        uint16_t w1 = static_cast<uint16_t>(val >> 16);
        uint16_t w2 = static_cast<uint16_t>(val >> 32);
        uint16_t w3 = static_cast<uint16_t>(val >> 48);
        movz(rd, w0, 0);
        if (w1) movk(rd, w1, 16);
        if (w2) movk(rd, w2, 32);
        if (w3) movk(rd, w3, 48);
    }

    void addImm(uint8_t rd, uint8_t rn, uint32_t imm12) {
        e32(0x91000000u | ((imm12 & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void subImm(uint8_t rd, uint8_t rn, uint32_t imm12) {
        e32(0xD1000000u | ((imm12 & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void addReg(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0x8B000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void subReg(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0xCB000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void mulReg(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0x9B007C00u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void udiv(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0x9AC00800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void msub(uint8_t rd, uint8_t rn, uint8_t rm, uint8_t ra) {
        e32(0x9B008000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(ra) << 10) |
            (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void andReg(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0x8A000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void orrReg(uint8_t rd, uint8_t rn, uint8_t rm) {
        e32(0xAA000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void lsrImm(uint8_t rd, uint8_t rn, uint8_t shift) {
        e32(0xD340FC00u | (static_cast<uint32_t>(shift & 0x3Fu) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void lslImm(uint8_t rd, uint8_t rn, uint8_t shift) {
        if (shift == 0) { movReg(rd, rn); return; }
        uint32_t immr = static_cast<uint32_t>((64 - shift) & 0x3F);
        uint32_t imms = static_cast<uint32_t>((63 - shift) & 0x3F);
        e32(0xD3400000u | (immr << 16) | (imms << 10) | (static_cast<uint32_t>(rn) << 5) | rd);
    }
    void cmpReg(uint8_t rn, uint8_t rm) {
        e32(0xEB00001Fu | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5));
    }
    void cmpImm(uint8_t rn, uint32_t imm12) {
        e32(0xF100001Fu | ((imm12 & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5));
    }

    void ldr(uint8_t rt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xF9400000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
    }
    void str(uint8_t rt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xF9000000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
    }
    void ldr32(uint8_t wt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xB9400000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | wt);
    }
    void str32(uint8_t wt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xB9000000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | wt);
    }
    void ldrb(uint8_t wt, uint8_t rn, uint32_t imm12 = 0) {
        e32(0x39400000u | ((imm12 & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | wt);
    }
    void strb(uint8_t wt, uint8_t rn, uint32_t imm12 = 0) {
        e32(0x39000000u | ((imm12 & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | wt);
    }
    void ldrbReg(uint8_t wt, uint8_t rn, uint8_t rm) {
        e32(0x38606800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | wt);
    }
    void strbReg(uint8_t wt, uint8_t rn, uint8_t rm) {
        e32(0x38206800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | wt);
    }

    void stpPre(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t bytes) {
        uint32_t imm7 = static_cast<uint32_t>(bytes / 8) & 0x7Fu;
        e32(0xA9800000u | (imm7 << 15) | (static_cast<uint32_t>(rt2) << 10) |
            (static_cast<uint32_t>(rn) << 5) | rt1);
    }
    void ldpPost(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t bytes) {
        uint32_t imm7 = static_cast<uint32_t>(bytes / 8) & 0x7Fu;
        e32(0xA8C00000u | (imm7 << 15) | (static_cast<uint32_t>(rt2) << 10) |
            (static_cast<uint32_t>(rn) << 5) | rt1);
    }
    void stpOff(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t bytes) {
        uint32_t imm7 = static_cast<uint32_t>(bytes / 8) & 0x7Fu;
        e32(0xA9000000u | (imm7 << 15) | (static_cast<uint32_t>(rt2) << 10) |
            (static_cast<uint32_t>(rn) << 5) | rt1);
    }
    void ldpOff(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t bytes) {
        uint32_t imm7 = static_cast<uint32_t>(bytes / 8) & 0x7Fu;
        e32(0xA9400000u | (imm7 << 15) | (static_cast<uint32_t>(rt2) << 10) |
            (static_cast<uint32_t>(rn) << 5) | rt1);
    }

    // Branches & patching
    size_t bPlaceholder() { size_t p = pos(); e32(0x14000000u); return p; }
    size_t blPlaceholder() { size_t p = pos(); e32(0x94000000u); return p; }
    size_t bCondPlaceholder(uint8_t cc) { size_t p = pos(); e32(0x54000000u | cc); return p; }
    size_t cbzPlaceholder(uint8_t rt) { size_t p = pos(); e32(0xB4000000u | rt); return p; }
    size_t cbnzPlaceholder(uint8_t rt) { size_t p = pos(); e32(0xB5000000u | rt); return p; }

    void bTo(size_t targetOff) {
        int32_t rel = static_cast<int32_t>(static_cast<int64_t>(targetOff) - static_cast<int64_t>(pos())) / 4;
        e32(0x14000000u | (static_cast<uint32_t>(rel) & 0x03FFFFFFu));
    }
    void blTo(size_t targetOff) {
        int32_t rel = static_cast<int32_t>(static_cast<int64_t>(targetOff) - static_cast<int64_t>(pos())) / 4;
        e32(0x94000000u | (static_cast<uint32_t>(rel) & 0x03FFFFFFu));
    }
    void patch26(size_t at, size_t targetOff) {
        int32_t rel = static_cast<int32_t>(static_cast<int64_t>(targetOff) - static_cast<int64_t>(at)) / 4;
        uint32_t w = 0;
        std::memcpy(&w, &buf[at], 4);
        w = (w & 0xFC000000u) | (static_cast<uint32_t>(rel) & 0x03FFFFFFu);
        std::memcpy(&buf[at], &w, 4);
    }
    void patch19(size_t at, size_t targetOff) {
        int32_t rel = static_cast<int32_t>(static_cast<int64_t>(targetOff) - static_cast<int64_t>(at)) / 4;
        uint32_t w = 0;
        std::memcpy(&w, &buf[at], 4);
        w = (w & ~(0x7FFFFu << 5)) | ((static_cast<uint32_t>(rel) & 0x7FFFFu) << 5);
        std::memcpy(&buf[at], &w, 4);
    }

    void blr(uint8_t rn) { e32(0xD63F0000u | (static_cast<uint32_t>(rn) << 5)); }
    void ret() { e32(0xD65F03C0u); }
    void svc(uint16_t imm = 0) { e32(0xD4000001u | (static_cast<uint32_t>(imm) << 5)); }
    void wfi() { e32(0xD503207Fu); }

    void adrpAdd(uint8_t rd, uint64_t targetVa) {
        uint64_t pageCurr = curVa() & ~0xFFFULL;
        uint64_t pageTarg = targetVa & ~0xFFFULL;
        int64_t pageDiff = static_cast<int64_t>(pageTarg - pageCurr) / 4096;
        uint32_t imm21 = static_cast<uint32_t>(pageDiff) & 0x1FFFFFu;
        uint32_t immlo = imm21 & 0x3u;
        uint32_t immhi = (imm21 >> 2) & 0x7FFFFu;
        e32(0x90000000u | (immlo << 29) | (immhi << 5) | rd);
        addImm(rd, rd, static_cast<uint32_t>(targetVa & 0xFFFu));
    }

    static void patchAdrpAddAt(std::vector<uint8_t>& buf, size_t at, uint64_t instVa, uint64_t targetVa) {
        uint64_t pageCurr = instVa & ~0xFFFULL;
        uint64_t pageTarg = targetVa & ~0xFFFULL;
        int64_t pageDiff = static_cast<int64_t>(pageTarg - pageCurr) / 4096;
        uint32_t imm21 = static_cast<uint32_t>(pageDiff) & 0x1FFFFFu;
        uint32_t immlo = imm21 & 0x3u;
        uint32_t immhi = (imm21 >> 2) & 0x7FFFFu;
        uint32_t adrp = 0;
        std::memcpy(&adrp, &buf[at], 4);
        uint8_t rd = static_cast<uint8_t>(adrp & 0x1Fu);
        adrp = 0x90000000u | (immlo << 29) | (immhi << 5) | rd;
        std::memcpy(&buf[at], &adrp, 4);
        uint32_t add = 0x91000000u | (static_cast<uint32_t>(targetVa & 0xFFFu) << 10) |
                       (static_cast<uint32_t>(rd) << 5) | rd;
        std::memcpy(&buf[at + 4], &add, 4);
    }

    // Floating-point (D registers)
    void fmovDFromX(uint8_t vd, uint8_t rn) {
        e32(0x9E670000u | (static_cast<uint32_t>(rn) << 5) | vd);
    }
    void fmovXFromD(uint8_t rd, uint8_t vn) {
        e32(0x9E660000u | (static_cast<uint32_t>(vn) << 5) | rd);
    }
    void fmovDReg(uint8_t vd, uint8_t vn) {
        e32(0x1E604000u | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fmovImmD(uint8_t vd, double val, uint8_t scratchGpr = 9) {
        uint64_t bits = 0;
        std::memcpy(&bits, &val, 8);
        movImm64(scratchGpr, bits);
        fmovDFromX(vd, scratchGpr);
    }
    void faddD(uint8_t vd, uint8_t vn, uint8_t vm) {
        e32(0x1E602800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fsubD(uint8_t vd, uint8_t vn, uint8_t vm) {
        e32(0x1E603800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fmulD(uint8_t vd, uint8_t vn, uint8_t vm) {
        e32(0x1E600800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fdivD(uint8_t vd, uint8_t vn, uint8_t vm) {
        e32(0x1E601800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fnegD(uint8_t vd, uint8_t vn) {
        e32(0x1E614000u | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fabsD(uint8_t vd, uint8_t vn) {
        e32(0x1E60C000u | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fsqrtD(uint8_t vd, uint8_t vn) {
        e32(0x1E61C000u | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void frintnD(uint8_t vd, uint8_t vn) {
        e32(0x1E644000u | (static_cast<uint32_t>(vn) << 5) | vd);
    }
    void fcmpD(uint8_t vn, uint8_t vm) {
        e32(0x1E602000u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5));
    }
    void fcmpZeroD(uint8_t vn) {
        e32(0x1E602008u | (static_cast<uint32_t>(vn) << 5));
    }
    void scvtfD(uint8_t vd, uint8_t rn) {
        e32(0x9E620000u | (static_cast<uint32_t>(rn) << 5) | vd);
    }
    void fcvtzsD(uint8_t rd, uint8_t vn) {
        e32(0x9E780000u | (static_cast<uint32_t>(vn) << 5) | rd);
    }
    void fldr(uint8_t vt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xFD400000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | vt);
    }
    void fstr(uint8_t vt, uint8_t rn, uint32_t imm12Scaled = 0) {
        e32(0xFD000000u | ((imm12Scaled & 0xFFFu) << 10) | (static_cast<uint32_t>(rn) << 5) | vt);
    }
};

struct Arm64RuntimeTable {
    uint32_t printOff{0};
    uint32_t printlnOff{0};
    uint32_t allocOff{0};
    uint32_t freeOff{0};
    uint32_t strPtrOff{0};
    uint32_t strEqOff{0};
    uint32_t concatOff{0};
    uint32_t strToIntOff{0};
    uint32_t intToStrOff{0};
    uint32_t floatToStrOff{0};
    uint32_t sinOff{0};
    uint32_t cosOff{0};
    uint32_t tanOff{0};
    uint32_t atanOff{0};
    uint32_t asinOff{0};
    uint32_t acosOff{0};
    uint32_t logOff{0};
    uint32_t log10Off{0};
    uint32_t powOff{0};
    uint32_t fileExistsOff{0};
    uint32_t fileSizeOff{0};
    uint32_t readFileOff{0};
    uint32_t writeFileOff{0};
    uint32_t appendFileOff{0};
    uint32_t getArgsOff{0};

    // Positions of ADRP+ADD pairs inside `text` that target `rodataBase + 2`
    // and `[heap, free_head]` slots (used when section VAs are finalized after `text`).
    std::vector<size_t> rodataStrBaseFixups;
    std::vector<size_t> heapSlotsFixups;

    uint32_t lookup(const std::string& name) const {
        if (name == "ulang_print") return printOff;
        if (name == "ulang_println") return printlnOff;
        if (name == "ulang_alloc") return allocOff;
        if (name == "ulang_free") return freeOff;
        if (name == "ulang_str_ptr") return strPtrOff;
        if (name == "ulang_str_eq") return strEqOff;
        if (name == "ulang_concat_str") return concatOff;
        if (name == "ulang_str_to_int") return strToIntOff;
        if (name == "ulang_int_to_str") return intToStrOff;
        if (name == "ulang_float_to_str") return floatToStrOff;
        if (name == "ulang_math_sin") return sinOff;
        if (name == "ulang_math_cos") return cosOff;
        if (name == "ulang_math_tan") return tanOff;
        if (name == "ulang_math_atan") return atanOff;
        if (name == "ulang_math_asin") return asinOff;
        if (name == "ulang_math_acos") return acosOff;
        if (name == "ulang_math_log") return logOff;
        if (name == "ulang_math_log10") return log10Off;
        if (name == "ulang_math_pow") return powOff;
        if (name == "ulang_file_exists") return fileExistsOff;
        if (name == "ulang_file_size") return fileSizeOff;
        if (name == "ulang_read_file") return readFileOff;
        if (name == "ulang_write_file") return writeFileOff;
        if (name == "ulang_append_file") return appendFileOff;
        if (name == "ulang_get_args") return getArgsOff;
        return 0;
    }
};

// Emits normalizeString(reg): if reg < 0x10000000, adds rodataBase + 2 (via ADRP+ADD).
// Records ADRP+ADD offset in `rodataFixups` so caller can patch after `rodataBase` is known.
inline void emitNormalizeString(Arm64Asm& a, uint8_t reg, uint64_t rodataStrBaseVa,
                                std::vector<size_t>* rodataFixups = nullptr) {
    a.movImm64(9, 0x10000000ULL);
    a.cmpReg(reg, 9);
    size_t bhs = a.bCondPlaceholder(Arm64Asm::HS);
    if (rodataFixups) rodataFixups->push_back(a.pos());
    a.adrpAdd(9, rodataStrBaseVa);
    a.addReg(reg, reg, 9);
    a.patch19(bhs, a.pos());
}

// Emits free-list-aware ulang_alloc(x0 = size) -> x0 and ulang_free(x0 = ptr).
// `heapSlotsVa` points to two consecutive 8-byte slots: [heapPtr, freeListHead].
inline void emitHeapHelpers(Arm64Asm& a, uint64_t heapSlotsVa, Arm64RuntimeTable& rt) {
    // ulang_alloc
    a.align16();
    rt.allocOff = static_cast<uint32_t>(a.pos());
    a.addImm(0, 0, 31);               // 16-byte header + round payload up to 16
    a.movImm64(9, ~15ULL);
    a.andReg(0, 0, 9);                // aligned total chunk size (header + payload)
    rt.heapSlotsFixups.push_back(a.pos());
    a.adrpAdd(16, heapSlotsVa);       // x16 = &[heap, free_head]
    a.addImm(12, 16, 8);              // x12 = &prev_next = &free_head
    size_t scan = a.pos();
    a.ldr(9, 12, 0);                  // x9 = curr
    size_t cbzBump = a.cbzPlaceholder(9);
    a.ldr(10, 9, 0);                  // x10 = curr->size
    a.cmpReg(10, 0);
    size_t bhsReuse = a.bCondPlaceholder(Arm64Asm::HS);
    a.addImm(12, 9, 8);               // prev_next = &curr->next
    a.bTo(scan);

    size_t reuse = a.pos();
    a.patch19(bhsReuse, reuse);
    a.ldr(10, 9, 1);                  // curr->next ([x9, #8])
    a.str(10, 12, 0);                 // *prev_next = curr->next
    a.addImm(0, 9, 16);               // return curr + 16
    a.ret();

    size_t bump = a.pos();
    a.patch19(cbzBump, bump);
    a.ldr(9, 16, 0);                  // x9 = old heap
    a.addReg(10, 9, 0);               // new heap
    a.str(10, 16, 0);                 // *heapSlot = new heap
    a.str(0, 9, 0);                   // chunk->size = x0
    a.addImm(0, 9, 16);               // return old heap + 16
    a.ret();

    // ulang_free
    a.align16();
    rt.freeOff = static_cast<uint32_t>(a.pos());
    size_t cbzDone = a.cbzPlaceholder(0);
    a.subImm(9, 0, 16);               // chunk = ptr - 16
    rt.heapSlotsFixups.push_back(a.pos());
    a.adrpAdd(16, heapSlotsVa);       // x16 = &[heap, free_head]
    a.ldr(10, 16, 1);                 // old head ([x16, #8])
    a.str(10, 9, 1);                  // chunk->next = old head ([x9, #8])
    a.str(9, 16, 1);                  // free_head = chunk
    a.patch19(cbzDone, a.pos());
    a.ret();
}

// Emits ulang_str_ptr, ulang_str_eq, ulang_concat_str, ulang_str_to_int, ulang_int_to_str.
// Assumes rt.allocOff is already populated.
inline void emitFloatToStrHelper(Arm64Asm& a, Arm64RuntimeTable& rt);

inline void emitStringHelpers(Arm64Asm& a, uint64_t rodataStrBaseVa, Arm64RuntimeTable& rt) {
    auto* fixups = &rt.rodataStrBaseFixups;

    // ulang_str_ptr(x0 = handle) -> x0
    a.align16();
    rt.strPtrOff = static_cast<uint32_t>(a.pos());
    emitNormalizeString(a, 0, rodataStrBaseVa, fixups);
    a.ret();

    // ulang_str_eq(x0 = s1, x1 = s2) -> x0 (0/1)
    a.align16();
    rt.strEqOff = static_cast<uint32_t>(a.pos());
    emitNormalizeString(a, 0, rodataStrBaseVa, fixups);
    emitNormalizeString(a, 1, rodataStrBaseVa, fixups);
    a.ldr(9, 0, 0);                   // len1
    a.ldr(10, 1, 0);                  // len2
    a.cmpReg(9, 10);
    size_t bneNeq = a.bCondPlaceholder(Arm64Asm::NE);
    a.addImm(11, 0, 8);               // ptr1
    a.addImm(12, 1, 8);               // ptr2
    size_t eqLoop = a.pos();
    size_t cbzEq = a.cbzPlaceholder(9);
    a.ldrb(13, 11, 0);
    a.ldrb(14, 12, 0);
    a.cmpReg(13, 14);
    size_t bneChar = a.bCondPlaceholder(Arm64Asm::NE);
    a.addImm(11, 11, 1);
    a.addImm(12, 12, 1);
    a.subImm(9, 9, 1);
    a.bTo(eqLoop);
    size_t isEq = a.pos();
    a.patch19(cbzEq, isEq);
    a.movz(0, 1);
    a.ret();
    size_t notEq = a.pos();
    a.patch19(bneNeq, notEq);
    a.patch19(bneChar, notEq);
    a.movz(0, 0);
    a.ret();

    // ulang_concat_str(x0 = s1, x1 = s2) -> x0
    a.align16();
    rt.concatOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -64);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    emitNormalizeString(a, 0, rodataStrBaseVa, fixups);
    emitNormalizeString(a, 1, rodataStrBaseVa, fixups);
    a.movReg(19, 0);                  // x19 = s1 ptr
    a.movReg(20, 1);                  // x20 = s2 ptr
    a.ldr(21, 19, 0);                 // x21 = len1
    a.ldr(22, 20, 0);                 // x22 = len2
    a.addReg(0, 21, 22);              // total = len1 + len2
    a.str(0, Arm64Asm::SP, 6);        // [sp + 48] = total
    a.addImm(0, 0, 9);                // alloc size = total + 9
    a.blTo(rt.allocOff);              // x0 = new buf
    a.ldr(9, Arm64Asm::SP, 6);        // x9 = total
    a.str(9, 0, 0);                   // [new] = total
    a.addImm(9, 0, 8);                // x9 = dst cursor
    // Copy s1
    a.addImm(10, 19, 8);              // src1
    size_t cp1 = a.pos();
    size_t cbz1 = a.cbzPlaceholder(21);
    a.ldrb(11, 10, 0);
    a.strb(11, 9, 0);
    a.addImm(10, 10, 1);
    a.addImm(9, 9, 1);
    a.subImm(21, 21, 1);
    a.bTo(cp1);
    a.patch19(cbz1, a.pos());
    // Copy s2
    a.addImm(10, 20, 8);              // src2
    size_t cp2 = a.pos();
    size_t cbz2 = a.cbzPlaceholder(22);
    a.ldrb(11, 10, 0);
    a.strb(11, 9, 0);
    a.addImm(10, 10, 1);
    a.addImm(9, 9, 1);
    a.subImm(22, 22, 1);
    a.bTo(cp2);
    a.patch19(cbz2, a.pos());
    a.strb(Arm64Asm::XZR, 9, 0);      // NUL terminate
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 64);
    a.ret();

    // ulang_str_to_int(x0 = s) -> x0
    a.align16();
    rt.strToIntOff = static_cast<uint32_t>(a.pos());
    emitNormalizeString(a, 0, rodataStrBaseVa, fixups);
    a.ldr(9, 0, 0);                   // len
    a.addImm(10, 0, 8);               // ptr
    a.movz(0, 0);                     // acc = 0
    a.movz(11, 0);                    // neg = 0
    size_t cbzEmpty = a.cbzPlaceholder(9);
    a.ldrb(12, 10, 0);
    a.cmpImm(12, '-');
    size_t bneDigits = a.bCondPlaceholder(Arm64Asm::NE);
    a.movz(11, 1);
    a.addImm(10, 10, 1);
    a.subImm(9, 9, 1);
    size_t s2iLoop = a.pos();
    a.patch19(bneDigits, s2iLoop);
    size_t cbzEnd = a.cbzPlaceholder(9);
    a.ldrb(12, 10, 0);
    a.cmpImm(12, '0');
    size_t bloEnd = a.bCondPlaceholder(Arm64Asm::LO);
    a.cmpImm(12, '9');
    size_t bhiEnd = a.bCondPlaceholder(Arm64Asm::HI);
    a.subImm(12, 12, '0');
    a.movz(13, 10);
    a.mulReg(0, 0, 13);
    a.addReg(0, 0, 12);
    a.addImm(10, 10, 1);
    a.subImm(9, 9, 1);
    a.bTo(s2iLoop);
    size_t s2iFinish = a.pos();
    a.patch19(cbzEnd, s2iFinish);
    a.patch19(bloEnd, s2iFinish);
    a.patch19(bhiEnd, s2iFinish);
    size_t cbzPos = a.cbzPlaceholder(11);
    a.subReg(0, Arm64Asm::XZR, 0);
    size_t s2iDone = a.pos();
    a.patch19(cbzEmpty, s2iDone);
    a.patch19(cbzPos, s2iDone);
    a.ret();

    // ulang_int_to_str(x0 = n) -> x0
    a.align16();
    rt.intToStrOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -96);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.cmpImm(0, 0);
    size_t bgePos = a.bCondPlaceholder(Arm64Asm::GE);
    a.subReg(19, Arm64Asm::XZR, 0);
    a.movz(20, 1);
    size_t bStart = a.bPlaceholder();
    a.patch19(bgePos, a.pos());
    a.movReg(19, 0);
    a.movz(20, 0);
    a.patch26(bStart, a.pos());
    a.addImm(21, Arm64Asm::SP, 95);
    a.movz(22, 0);
    size_t cbnzDigits = a.cbnzPlaceholder(19);
    a.subImm(21, 21, 1);
    a.movz(9, '0');
    a.strb(9, 21, 0);
    a.movz(22, 1);
    size_t bSign = a.bPlaceholder();
    a.patch19(cbnzDigits, a.pos());
    a.movz(10, 10);
    size_t digLoop = a.pos();
    a.udiv(11, 19, 10);
    a.msub(12, 11, 10, 19);
    a.addImm(12, 12, '0');
    a.subImm(21, 21, 1);
    a.strb(12, 21, 0);
    a.addImm(22, 22, 1);
    a.movReg(19, 11);
    size_t cbnzMore = a.cbnzPlaceholder(19);
    a.patch19(cbnzMore, digLoop);
    a.patch26(bSign, a.pos());
    size_t cbzSign = a.cbzPlaceholder(20);
    a.subImm(21, 21, 1);
    a.movz(9, '-');
    a.strb(9, 21, 0);
    a.addImm(22, 22, 1);
    a.patch19(cbzSign, a.pos());
    a.addImm(0, 22, 9);
    a.blTo(rt.allocOff);
    a.str(22, 0, 0);
    a.addImm(9, 0, 8);
    a.movz(10, 0);
    size_t cpLoop = a.pos();
    a.cmpReg(10, 22);
    size_t bhsCpDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.ldrbReg(11, 21, 10);
    a.strbReg(11, 9, 10);
    a.addImm(10, 10, 1);
    a.bTo(cpLoop);
    a.patch19(bhsCpDone, a.pos());
    a.strbReg(Arm64Asm::XZR, 9, 10);
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 96);
    a.ret();

    emitFloatToStrHelper(a, rt);
}

// Emits `ulang_float_to_str`: d0 = double, returns x0 = ULang string.
// Mirrors the x86-64 helper: scale by 1e6, round, trim trailing zeros.
inline void emitFloatToStrHelper(Arm64Asm& a, Arm64RuntimeTable& rt) {
    a.align16();
    rt.floatToStrOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -128);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    a.stpOff(21, 22, Arm64Asm::SP, 32);
    a.stpOff(23, 24, Arm64Asm::SP, 48);

    // Sign flag (x20) and absolute value (d1).
    a.movz(20, 0);
    a.fcmpZeroD(0);
    size_t bNotNeg = a.bCondPlaceholder(Arm64Asm::GE);
    a.movz(20, 1);
    a.patch19(bNotNeg, a.pos());
    a.fabsD(1, 0);

    // scaled = (int64)(abs(x) * 1e6 + 0.5)
    a.fmovImmD(2, 1000000.0, 9);
    a.fmulD(1, 1, 2);
    a.fmovImmD(3, 0.5, 10);
    a.faddD(1, 1, 3);
    a.fcvtzsD(19, 1);

    // x21 = buffer end; intPart = x23; fracPart = x24.
    a.addImm(21, Arm64Asm::SP, 127);
    a.movImm64(10, 1000000);
    a.udiv(11, 19, 10);
    a.msub(12, 11, 10, 19);
    a.movReg(23, 11);
    a.movReg(24, 12);

    // Count significant fractional digits in x22.
    a.movz(22, 0);
    size_t cbzNoFrac = a.cbzPlaceholder(24);
    a.movz(22, 6);
    size_t trimLoop = a.pos();
    a.movImm64(10, 10);
    a.udiv(11, 24, 10);
    a.msub(12, 11, 10, 24);
    size_t cbnzTrimDone = a.cbnzPlaceholder(12);
    a.movReg(24, 11);
    a.subImm(22, 22, 1);
    a.bTo(trimLoop);
    a.patch19(cbnzTrimDone, a.pos());
    a.patch19(cbzNoFrac, a.pos());

    // Emit exactly x22 fractional digits (zero padded), then '.'.
    size_t cbzNoDigits = a.cbzPlaceholder(22);
    a.movReg(10, 22);   // counter
    a.movReg(19, 24);   // remaining fraction
    size_t fracLoop = a.pos();
    a.movImm64(11, 10);
    a.udiv(12, 19, 11);
    a.msub(13, 12, 11, 19);
    a.addImm(13, 13, '0');
    a.subImm(21, 21, 1);
    a.strb(13, 21, 0);
    a.movReg(19, 12);
    a.subImm(10, 10, 1);
    size_t cbnzFrac = a.cbnzPlaceholder(10);
    a.patch19(cbnzFrac, fracLoop);
    a.subImm(21, 21, 1);
    a.movz(9, '.');
    a.strb(9, 21, 0);
    a.patch19(cbzNoDigits, a.pos());

    // Integer digits (at least one).
    a.movReg(19, 23);
    size_t intLoop = a.pos();
    a.movImm64(11, 10);
    a.udiv(12, 19, 11);
    a.msub(13, 12, 11, 19);
    a.addImm(13, 13, '0');
    a.subImm(21, 21, 1);
    a.strb(13, 21, 0);
    a.movReg(19, 12);
    size_t cbnzInt = a.cbnzPlaceholder(19);
    a.patch19(cbnzInt, intLoop);

    // Prepended sign.
    size_t cbzNoSign = a.cbzPlaceholder(20);
    a.subImm(21, 21, 1);
    a.movz(9, '-');
    a.strb(9, 21, 0);
    a.patch19(cbzNoSign, a.pos());

    // Length = end - start; allocate length + 9.
    a.addImm(22, Arm64Asm::SP, 127);
    a.subReg(22, 22, 21);
    a.addImm(0, 22, 9);
    a.blTo(rt.allocOff);
    a.str(22, 0, 0);
    a.addImm(9, 0, 8);
    a.movz(10, 0);
    size_t copyLoop = a.pos();
    a.cmpReg(10, 22);
    size_t bCopyDone = a.bCondPlaceholder(Arm64Asm::HS);
    a.ldrbReg(11, 21, 10);
    a.strbReg(11, 9, 10);
    a.addImm(10, 10, 1);
    a.bTo(copyLoop);
    a.patch19(bCopyDone, a.pos());
    a.strbReg(Arm64Asm::XZR, 9, 10);

    a.ldpOff(23, 24, Arm64Asm::SP, 48);
    a.ldpOff(21, 22, Arm64Asm::SP, 32);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 128);
    a.ret();
}

// Emits IEEE-754 software math helpers in pure AArch64 FP instructions:
// ulang_math_sin, cos, tan, atan, asin, acos, log, log10, pow.
inline void emitMathHelpers(Arm64Asm& a, Arm64RuntimeTable& rt) {
    // Helper: emit sin/cos polynomial on D0 = r in [-pi/4, pi/4], producing D1 = sin(r), D2 = cos(r).
    // Uses D3..D7 and X9.
    auto emitSinCosCore = [&]() {
        // D3 = r * r
        a.fmulD(3, 0, 0);
        // sin(r) in D1: r * (1 + r2*(-1/6 + r2*(1/120 + r2*(-1/5040 + r2*(1/362880 + r2*(-1/39916800 + r2*(1/6227020800.0)))))))
        a.fmovImmD(1, 1.0 / 6227020800.0);
        a.fmovImmD(4, -1.0 / 39916800.0); a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmovImmD(4, 1.0 / 362880.0);    a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmovImmD(4, -1.0 / 5040.0);     a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmovImmD(4, 1.0 / 120.0);       a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmovImmD(4, -1.0 / 6.0);        a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmovImmD(4, 1.0);               a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
        a.fmulD(1, 1, 0);

        // cos(r) in D2: 1 + r2*(-1/2 + r2*(1/24 + r2*(-1/720 + r2*(1/40320 + r2*(-1/3628800 + r2*(1/479001600.0))))))
        a.fmovImmD(2, 1.0 / 479001600.0);
        a.fmovImmD(4, -1.0 / 3628800.0); a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
        a.fmovImmD(4, 1.0 / 40320.0);    a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
        a.fmovImmD(4, -1.0 / 720.0);     a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
        a.fmovImmD(4, 1.0 / 24.0);       a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
        a.fmovImmD(4, -0.5);             a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
        a.fmovImmD(4, 1.0);              a.fmulD(2, 2, 3); a.faddD(2, 2, 4);
    };

    auto emitReducePiOver2 = [&]() {
        // Input D0 -> r in D0, quadrant k in X11 (k & 3).
        a.fmovImmD(1, 0.63661977236758134308); // 2/pi
        a.fmulD(1, 0, 1);
        a.frintnD(2, 1);
        a.fcvtzsD(9, 2);
        a.movImm64(10, 3);
        a.andReg(11, 9, 10);
        a.fmovImmD(1, 1.57079632679489661923); // pi/2 (clobbers X9, X11 preserved)
        a.fmulD(1, 2, 1);
        a.fsubD(0, 0, 1);
    };

    // ulang_math_sin(d0) -> d0
    a.align16();
    rt.sinOff = static_cast<uint32_t>(a.pos());
    emitReducePiOver2();
    emitSinCosCore();
    a.cmpImm(11, 0); size_t sQ0 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(11, 1); size_t sQ1 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(11, 2); size_t sQ2 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.fnegD(0, 2); a.ret();
    a.patch19(sQ0, a.pos()); a.fmovDReg(0, 1); a.ret();
    a.patch19(sQ1, a.pos()); a.fmovDReg(0, 2); a.ret();
    a.patch19(sQ2, a.pos()); a.fnegD(0, 1); a.ret();

    // ulang_math_cos(d0) -> d0
    a.align16();
    rt.cosOff = static_cast<uint32_t>(a.pos());
    emitReducePiOver2();
    emitSinCosCore();
    a.cmpImm(11, 0); size_t cQ0 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(11, 1); size_t cQ1 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.cmpImm(11, 2); size_t cQ2 = a.bCondPlaceholder(Arm64Asm::EQ);
    a.fmovDReg(0, 1); a.ret();
    a.patch19(cQ0, a.pos()); a.fmovDReg(0, 2); a.ret();
    a.patch19(cQ1, a.pos()); a.fnegD(0, 1); a.ret();
    a.patch19(cQ2, a.pos()); a.fnegD(0, 2); a.ret();

    // ulang_math_tan(d0) -> d0
    a.align16();
    rt.tanOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -32);
    a.movFromSp(Arm64Asm::FP);
    a.fstr(0, Arm64Asm::SP, 2);        // [sp + 16] = x
    a.blTo(rt.sinOff);
    a.fstr(0, Arm64Asm::SP, 3);        // [sp + 24] = sin(x)
    a.fldr(0, Arm64Asm::SP, 2);
    a.blTo(rt.cosOff);
    a.fldr(1, Arm64Asm::SP, 3);
    a.fdivD(0, 1, 0);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 32);
    a.ret();

    // ulang_math_atan(d0) -> d0
    a.align16();
    rt.atanOff = static_cast<uint32_t>(a.pos());
    a.fmovXFromD(10, 0);
    a.lsrImm(10, 10, 63);              // x10 = sign bit
    a.fabsD(0, 0);
    a.movz(11, 0);                     // x11 = recip flag
    a.movz(12, 0);                     // x12 = pi/6 offset flag
    a.fmovImmD(1, 1.0);
    a.fcmpD(0, 1);
    size_t ble1 = a.bCondPlaceholder(Arm64Asm::LE);
    a.fdivD(0, 1, 0);
    a.movz(11, 1);
    a.patch19(ble1, a.pos());
    a.fmovImmD(1, 0.26794919243112270647); // tan(pi/12)
    a.fcmpD(0, 1);
    size_t bleTan15 = a.bCondPlaceholder(Arm64Asm::LE);
    a.fmovImmD(2, 1.73205080756887729353); // sqrt(3)
    a.fmulD(3, 0, 2);
    a.fmovImmD(4, 1.0);
    a.fsubD(3, 3, 4);
    a.faddD(4, 0, 2);
    a.fdivD(0, 3, 4);
    a.movz(12, 1);
    a.patch19(bleTan15, a.pos());
    // Polynomial on [0, 0.268]
    a.fmulD(3, 0, 0);
    a.fmovImmD(1, -1.0 / 15.0);
    a.fmovImmD(4, 1.0 / 13.0); a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, -1.0 / 11.0); a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, 1.0 / 9.0);  a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, -1.0 / 7.0); a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, 1.0 / 5.0);  a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, -1.0 / 3.0); a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmovImmD(4, 1.0);        a.fmulD(1, 1, 3); a.faddD(1, 1, 4);
    a.fmulD(0, 0, 1);
    size_t cbzPi6 = a.cbzPlaceholder(12);
    a.fmovImmD(1, 0.52359877559829887308); // pi/6
    a.faddD(0, 0, 1);
    a.patch19(cbzPi6, a.pos());
    size_t cbzRecip = a.cbzPlaceholder(11);
    a.fmovImmD(1, 1.57079632679489661923); // pi/2
    a.fsubD(0, 1, 0);
    a.patch19(cbzRecip, a.pos());
    size_t cbzSignAtan = a.cbzPlaceholder(10);
    a.fnegD(0, 0);
    a.patch19(cbzSignAtan, a.pos());
    a.ret();

    // ulang_math_asin(d0) -> d0
    a.align16();
    rt.asinOff = static_cast<uint32_t>(a.pos());
    a.fmovImmD(1, 1.0);
    a.fmulD(2, 0, 0);
    a.fsubD(1, 1, 2);                  // 1 - x^2
    a.fcmpZeroD(1);
    size_t bgtAsin = a.bCondPlaceholder(Arm64Asm::GT);
    // |x| >= 1: return sign(x) * pi/2
    a.fmovXFromD(9, 0);
    a.lsrImm(9, 9, 63);
    a.fmovImmD(0, 1.57079632679489661923);
    size_t cbzAsinSign = a.cbzPlaceholder(9);
    a.fnegD(0, 0);
    a.patch19(cbzAsinSign, a.pos());
    a.ret();
    a.patch19(bgtAsin, a.pos());
    a.fsqrtD(1, 1);
    a.fdivD(0, 0, 1);
    a.bTo(rt.atanOff);

    // ulang_math_acos(d0) -> d0
    a.align16();
    rt.acosOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.asinOff);
    a.fmovImmD(1, 1.57079632679489661923);
    a.fsubD(0, 1, 0);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();

    // ulang_math_log(d0) -> d0
    a.align16();
    rt.logOff = static_cast<uint32_t>(a.pos());
    a.fcmpZeroD(0);
    size_t beqZero = a.bCondPlaceholder(Arm64Asm::EQ);
    size_t bltNeg = a.bCondPlaceholder(Arm64Asm::MI);
    a.fmovXFromD(9, 0);
    a.lsrImm(10, 9, 52);
    a.subImm(10, 10, 1023);            // x10 = exponent e
    a.movImm64(11, 0x000FFFFFFFFFFFFFULL);
    a.andReg(9, 9, 11);
    a.movImm64(11, 0x3FF0000000000000ULL);
    a.orrReg(9, 9, 11);
    a.fmovDFromX(0, 9);                // m in [1, 2)
    a.fmovImmD(1, 1.41421356237309504880); // sqrt(2)
    a.fcmpD(0, 1);
    size_t bleSqrt2 = a.bCondPlaceholder(Arm64Asm::LE);
    a.fmovImmD(1, 0.5);
    a.fmulD(0, 0, 1);
    a.addImm(10, 10, 1);
    a.patch19(bleSqrt2, a.pos());
    a.fmovImmD(1, 1.0);
    a.fsubD(2, 0, 1);                  // m - 1
    a.faddD(3, 0, 1);                  // m + 1
    a.fdivD(2, 2, 3);                  // u
    a.fmulD(3, 2, 2);                  // u^2
    a.fmovImmD(4, 1.0 / 13.0);
    a.fmovImmD(5, 1.0 / 11.0); a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmovImmD(5, 1.0 / 9.0);  a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmovImmD(5, 1.0 / 7.0);  a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmovImmD(5, 1.0 / 5.0);  a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmovImmD(5, 1.0 / 3.0);  a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmovImmD(5, 1.0);        a.fmulD(4, 4, 3); a.faddD(4, 4, 5);
    a.fmulD(4, 4, 2);
    a.fmovImmD(5, 2.0);
    a.fmulD(0, 4, 5);                  // ln(m)
    a.scvtfD(1, 10);
    a.fmovImmD(2, 0.69314718055994530942); // ln(2)
    a.fmulD(1, 1, 2);
    a.faddD(0, 0, 1);
    a.ret();
    a.patch19(beqZero, a.pos());
    a.movImm64(9, 0xFFF0000000000000ULL); // -inf
    a.fmovDFromX(0, 9);
    a.ret();
    a.patch19(bltNeg, a.pos());
    a.movImm64(9, 0x7FF8000000000000ULL); // NaN
    a.fmovDFromX(0, 9);
    a.ret();

    // ulang_math_log10(d0) -> d0
    a.align16();
    rt.log10Off = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.blTo(rt.logOff);
    a.fmovImmD(1, 0.43429448190325182765); // log10(e)
    a.fmulD(0, 0, 1);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();

    // ulang_math_pow(d0 = x, d1 = y) -> d0
    a.align16();
    rt.powOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -48);
    a.movFromSp(Arm64Asm::FP);
    a.stpOff(19, 20, Arm64Asm::SP, 16);
    // y == 0 -> 1.0
    a.fcmpZeroD(1);
    size_t bneY = a.bCondPlaceholder(Arm64Asm::NE);
    a.fmovImmD(0, 1.0);
    size_t bPowDone1 = a.bPlaceholder();
    a.patch19(bneY, a.pos());
    // x == 0 -> 0.0 (or +inf if y < 0)
    a.fcmpZeroD(0);
    size_t bneX = a.bCondPlaceholder(Arm64Asm::NE);
    a.fcmpZeroD(1);
    size_t bltY0 = a.bCondPlaceholder(Arm64Asm::MI);
    a.fmovImmD(0, 0.0);
    size_t bPowDone2 = a.bPlaceholder();
    a.patch19(bltY0, a.pos());
    a.movImm64(9, 0x7FF0000000000000ULL);
    a.fmovDFromX(0, 9);
    size_t bPowDone3 = a.bPlaceholder();
    a.patch19(bneX, a.pos());

    // Handle negative x: require integer y
    a.movz(19, 0);                     // x19 = negate result flag
    a.fcmpZeroD(0);
    size_t bgeXPos = a.bCondPlaceholder(Arm64Asm::GE);
    a.frintnD(2, 1);
    a.fcmpD(1, 2);
    size_t beqYInt = a.bCondPlaceholder(Arm64Asm::EQ);
    a.movImm64(9, 0x7FF8000000000000ULL); // NaN
    a.fmovDFromX(0, 9);
    size_t bPowDone4 = a.bPlaceholder();
    a.patch19(beqYInt, a.pos());
    a.fcvtzsD(9, 1);
    a.movz(10, 1);
    a.andReg(19, 9, 10);
    a.fabsD(0, 0);
    a.patch19(bgeXPos, a.pos());

    a.fstr(1, Arm64Asm::SP, 4);        // [sp + 32] = y
    a.blTo(rt.logOff);                 // d0 = ln(|x|)
    a.fldr(1, Arm64Asm::SP, 4);
    a.fmulD(0, 0, 1);                  // z = y * ln(|x|)

    // exp(z): k = round(z / ln(2)), r = z - k * ln(2)
    a.fmovImmD(1, 1.44269504088896340736); // 1/ln(2)
    a.fmulD(1, 0, 1);
    a.frintnD(2, 1);
    a.fcvtzsD(20, 2);                  // x20 = k
    a.fmovImmD(1, 0.69314718055994530942);
    a.fmulD(1, 2, 1);
    a.fsubD(0, 0, 1);                  // r in [-0.35, 0.35]

    // exp(r) Taylor 9th degree
    a.fmovImmD(1, 1.0 / 362880.0);
    a.fmovImmD(2, 1.0 / 40320.0); a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0 / 5040.0);  a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0 / 720.0);   a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0 / 120.0);   a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0 / 24.0);    a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0 / 6.0);     a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 0.5);           a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0);           a.fmulD(1, 1, 0); a.faddD(1, 1, 2);
    a.fmovImmD(2, 1.0);           a.fmulD(1, 1, 0); a.faddD(0, 1, 2);

    // Scale by 2^k
    a.addImm(20, 20, 1023);
    a.cmpImm(20, 1);
    size_t bltUnder = a.bCondPlaceholder(Arm64Asm::LT);
    a.cmpImm(20, 2046);
    size_t bgtOver = a.bCondPlaceholder(Arm64Asm::GT);
    a.lslImm(20, 20, 52);
    a.fmovDFromX(2, 20);
    a.fmulD(0, 0, 2);
    size_t bApplySign = a.bPlaceholder();
    a.patch19(bltUnder, a.pos());
    a.fmovImmD(0, 0.0);
    size_t bApplySign2 = a.bPlaceholder();
    a.patch19(bgtOver, a.pos());
    a.movImm64(9, 0x7FF0000000000000ULL);
    a.fmovDFromX(0, 9);
    a.patch26(bApplySign, a.pos());
    a.patch26(bApplySign2, a.pos());
    size_t cbzNeg = a.cbzPlaceholder(19);
    a.fnegD(0, 0);
    a.patch19(cbzNeg, a.pos());

    size_t powDone = a.pos();
    a.patch26(bPowDone1, powDone);
    a.patch26(bPowDone2, powDone);
    a.patch26(bPowDone3, powDone);
    a.patch26(bPowDone4, powDone);
    a.ldpOff(19, 20, Arm64Asm::SP, 16);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 48);
    a.ret();
}

// Stubs for freestanding / UEFI builds where host OS file I/O & argv are unavailable.
inline void emitFreestandingIoStubs(Arm64Asm& a, Arm64RuntimeTable& rt) {
    a.align16();
    rt.fileExistsOff = static_cast<uint32_t>(a.pos());
    a.movz(0, 0);
    a.ret();

    a.align16();
    rt.fileSizeOff = static_cast<uint32_t>(a.pos());
    a.movn(0, 0); // -1
    a.ret();

    a.align16();
    rt.writeFileOff = static_cast<uint32_t>(a.pos());
    a.movz(0, 0);
    a.ret();

    a.align16();
    rt.appendFileOff = static_cast<uint32_t>(a.pos());
    a.movz(0, 0);
    a.ret();

    a.align16();
    rt.readFileOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -16);
    a.movFromSp(Arm64Asm::FP);
    a.movz(0, 16);
    a.blTo(rt.allocOff);
    a.str(Arm64Asm::XZR, 0, 0);
    a.strb(Arm64Asm::XZR, 0, 8);
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 16);
    a.ret();

    a.align16();
    rt.getArgsOff = static_cast<uint32_t>(a.pos());
    a.stpPre(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, -32);
    a.movFromSp(Arm64Asm::FP);
    a.movz(0, 32);
    a.blTo(rt.allocOff);
    a.str(0, Arm64Asm::SP, 2); // dataPtr at [sp+16]
    a.movz(0, 24);
    a.blTo(rt.allocOff);
    a.ldr(9, Arm64Asm::SP, 2);
    a.str(9, 0, 0);
    a.str(Arm64Asm::XZR, 0, 1); // len = 0
    a.movz(9, 4);
    a.str(9, 0, 2);            // cap = 4
    a.ldpPost(Arm64Asm::FP, Arm64Asm::LR, Arm64Asm::SP, 32);
    a.ret();
}

inline void patchRuntimeAdrpFixups(std::vector<uint8_t>& text, uint64_t textBase,
                                   uint64_t rodataStrBaseVa, uint64_t heapSlotsVa,
                                   const Arm64RuntimeTable& rt) {
    for (size_t off : rt.rodataStrBaseFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, rodataStrBaseVa);
    }
    for (size_t off : rt.heapSlotsFixups) {
        Arm64Asm::patchAdrpAddAt(text, off, textBase + off, heapSlotsVa);
    }
}

inline bool appendAndPatchUserCode(std::vector<uint8_t>& text, uint64_t textBase,
                                   uint64_t dataBase,
                                   const codegen::arm64::CompiledArtifact& art,
                                   const Arm64RuntimeTable& rt,
                                   uint32_t& outUserCodeStart) {
    while (text.size() % 16 != 0) text.push_back(0);
    outUserCodeStart = static_cast<uint32_t>(text.size());
    std::vector<uint8_t> userCode = art.code;
    for (const auto& fix : art.callFixups) {
        uint32_t targetHelper = rt.lookup(fix.funcName);
        if (targetHelper == 0) return false;
        uint32_t instOff = outUserCodeStart + static_cast<uint32_t>(fix.patchOffset);
        int64_t diff = static_cast<int64_t>(targetHelper) - static_cast<int64_t>(instOff);
        int32_t rel26 = static_cast<int32_t>(diff / 4);
        uint32_t w = 0x94000000u | (static_cast<uint32_t>(rel26) & 0x3FFFFFFu);
        std::memcpy(&userCode[fix.patchOffset], &w, 4);
    }
    for (const auto& fix : art.dataFixups) {
        if (fix.globalIndex >= art.globals.size()) return false;
        uint64_t codeVa = textBase + outUserCodeStart + fix.adrpOffset;
        uint64_t globVa = dataBase + 8ULL * fix.globalIndex;
        uint64_t pageCode = codeVa & ~0xFFFULL;
        uint64_t pageGlob = globVa & ~0xFFFULL;
        int64_t pages = static_cast<int64_t>(pageGlob - pageCode) / 4096;
        uint32_t imm = static_cast<uint32_t>(pages);
        uint32_t adrpWord = 0x90000000u | ((imm & 0x3u) << 29) | (((imm >> 2) & 0x7FFFFu) << 5) | 16u;
        std::memcpy(&userCode[fix.adrpOffset], &adrpWord, 4);
        uint32_t low = static_cast<uint32_t>(globVa & 0xFFFu);
        uint32_t imm12 = fix.isByte ? low : (low / 8u);
        uint32_t insn = 0;
        std::memcpy(&insn, &userCode[fix.addOffset], 4);
        insn &= ~(0xFFFu << 10);
        insn |= (imm12 & 0xFFFu) << 10;
        std::memcpy(&userCode[fix.addOffset], &insn, 4);
    }
    text.insert(text.end(), userCode.begin(), userCode.end());
    return true;
}

} // namespace ulang::link::arm64
