// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "codegen/arm64/codegen.h"
#include <cstring>
#include <stdexcept>

namespace ulang::codegen::arm64 {

namespace {

struct FuncContext {
    const ir::Function& irFn;
    std::unordered_map<const ir::Block*, size_t> blockOffsets;
    std::vector<std::pair<size_t, const ir::Block*>> blockJumps;      // B (26-bit)
    std::vector<std::pair<size_t, const ir::Block*>> condBlockJumps;  // B.cond / CBZ / CBNZ (19-bit)
    std::unordered_map<int, int32_t> slotOffsets; // vreg id -> slot index
    int32_t frameSize{0};
};

} // namespace

CodeGenerator::CodeGenerator() : abi_(ABI::Linux) {}
CodeGenerator::CodeGenerator(ABI abi) : abi_(abi) {}
CodeGenerator::CodeGenerator(int abi) : abi_(static_cast<ABI>(abi)) {}
CodeGenerator::CodeGenerator(codegen::x64::ABI abi) : abi_(abi == codegen::x64::ABI::Win64 ? ABI::Linux : ABI::SysV) {}

// ============================================================================
// Instruction encoders
// ============================================================================

void CodeGenerator::emit32(uint32_t insn) {
    emitByte(static_cast<uint8_t>(insn));
    emitByte(static_cast<uint8_t>(insn >> 8));
    emitByte(static_cast<uint8_t>(insn >> 16));
    emitByte(static_cast<uint8_t>(insn >> 24));
}

void CodeGenerator::emitMovReg(uint8_t rd, uint8_t rn) {
    emit32(0xAA0003E0u | (static_cast<uint32_t>(rn) << 16) | rd);
}

void CodeGenerator::emitMovFromSp(uint8_t rd) {
    emitAddImm(rd, reg::SP, 0);
}

void CodeGenerator::emitMovToSp(uint8_t rn) {
    emitAddImm(reg::SP, rn, 0);
}

void CodeGenerator::emitMovImm16(uint8_t rd, uint16_t imm, uint8_t shift) {
    uint32_t hw = shift / 16;
    emit32(0xD2800000u | (hw << 21) | (static_cast<uint32_t>(imm) << 5) | rd);
}

void CodeGenerator::emitMovkImm16(uint8_t rd, uint16_t imm, uint8_t shift) {
    uint32_t hw = shift / 16;
    emit32(0xF2800000u | (hw << 21) | (static_cast<uint32_t>(imm) << 5) | rd);
}

void CodeGenerator::emitLoadImm64(uint8_t rd, uint64_t val) {
    uint16_t w0 = static_cast<uint16_t>(val);
    uint16_t w1 = static_cast<uint16_t>(val >> 16);
    uint16_t w2 = static_cast<uint16_t>(val >> 32);
    uint16_t w3 = static_cast<uint16_t>(val >> 48);
    emitMovImm16(rd, w0, 0);
    if (w1 != 0) emitMovkImm16(rd, w1, 16);
    if (w2 != 0) emitMovkImm16(rd, w2, 32);
    if (w3 != 0) emitMovkImm16(rd, w3, 48);
}

void CodeGenerator::emitAddImm(uint8_t rd, uint8_t rn, uint32_t imm12) {
    emit32(0x91000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitSubImm(uint8_t rd, uint8_t rn, uint32_t imm12) {
    emit32(0xD1000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitSubSpReg(uint8_t rm) {
    emit32(0xCB2063FFu | (static_cast<uint32_t>(rm) << 16));
}

void CodeGenerator::emitAddReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x8B000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitSubReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0xCB000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitMulReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x9B007C00u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitSdiv(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x9AC00C00u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitMsub(uint8_t rd, uint8_t rn, uint8_t rm, uint8_t ra) {
    emit32(0x9B008000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(ra) << 10) |
           (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitNeg(uint8_t rd, uint8_t rn) {
    emitSubReg(rd, reg::XZR, rn);
}

void CodeGenerator::emitAndReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x8A000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitOrrReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0xAA000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitEorReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0xCA000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitLslReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x9AC02000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitLsrReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x9AC02400u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitAsrReg(uint8_t rd, uint8_t rn, uint8_t rm) {
    emit32(0x9AC02800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rd);
}

void CodeGenerator::emitCmpReg(uint8_t rn, uint8_t rm) {
    emit32(0xEB000000u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | reg::XZR);
}

void CodeGenerator::emitCmpImm(uint8_t rn, uint32_t imm12) {
    emit32(0xF1000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | reg::XZR);
}

void CodeGenerator::emitCset(uint8_t rd, uint8_t cc) {
    uint8_t inv = cc ^ 1;
    emit32(0x9A9F0400u | (static_cast<uint32_t>(inv) << 12) | (static_cast<uint32_t>(reg::XZR) << 5) | rd);
}

void CodeGenerator::emitB(int32_t offset26) {
    uint32_t imm26 = static_cast<uint32_t>(offset26 / 4) & 0x03FFFFFFu;
    emit32(0x14000000u | imm26);
}

void CodeGenerator::emitBCond(uint8_t cc, int32_t offset19) {
    uint32_t imm19 = static_cast<uint32_t>(offset19 / 4) & 0x7FFFFu;
    emit32(0x54000000u | (imm19 << 5) | cc);
}

void CodeGenerator::emitBl(int32_t offset26) {
    uint32_t imm26 = static_cast<uint32_t>(offset26 / 4) & 0x03FFFFFFu;
    emit32(0x94000000u | imm26);
}

void CodeGenerator::emitRet() { emit32(0xD65F03C0u); }

void CodeGenerator::emitBr(uint8_t rn) {
    emit32(0xD61F0000u | (static_cast<uint32_t>(rn) << 5));
}

void CodeGenerator::emitBlr(uint8_t rn) {
    emit32(0xD63F0000u | (static_cast<uint32_t>(rn) << 5));
}

void CodeGenerator::emitCbz(uint8_t rt, int32_t offset19) {
    uint32_t imm19 = static_cast<uint32_t>(offset19 / 4) & 0x7FFFFu;
    emit32(0xB4000000u | (imm19 << 5) | rt);
}

void CodeGenerator::emitCbnz(uint8_t rt, int32_t offset19) {
    uint32_t imm19 = static_cast<uint32_t>(offset19 / 4) & 0x7FFFFu;
    emit32(0xB5000000u | (imm19 << 5) | rt);
}

void CodeGenerator::emitStpPre(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t imm7) {
    uint32_t imm = static_cast<uint32_t>(imm7 / 8) & 0x7Fu;
    emit32(0xA9800000u | (imm << 15) | (static_cast<uint32_t>(rt2) << 10) |
           (static_cast<uint32_t>(rn) << 5) | rt1);
}

void CodeGenerator::emitLdpPost(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t imm7) {
    uint32_t imm = static_cast<uint32_t>(imm7 / 8) & 0x7Fu;
    emit32(0xA8C00000u | (imm << 15) | (static_cast<uint32_t>(rt2) << 10) |
           (static_cast<uint32_t>(rn) << 5) | rt1);
}

void CodeGenerator::emitStrImm(uint8_t rt, uint8_t rn, uint32_t imm12) {
    emit32(0xF9000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdrImm(uint8_t rt, uint8_t rn, uint32_t imm12) {
    emit32(0xF9400000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitStrbImm(uint8_t rt, uint8_t rn, uint32_t imm12) {
    emit32(0x39000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdrbImm(uint8_t rt, uint8_t rn, uint32_t imm12) {
    emit32(0x39400000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitStrPre(uint8_t rt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xF8000C00u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdrPost(uint8_t rt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xF8400400u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdrRegOff(uint8_t rt, uint8_t rn, uint8_t rm) {
    emit32(0xF8606800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitStrRegOff(uint8_t rt, uint8_t rn, uint8_t rm) {
    emit32(0xF8206800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdrbRegOff(uint8_t rt, uint8_t rn, uint8_t rm) {
    emit32(0x38606800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitStrbRegOff(uint8_t rt, uint8_t rn, uint8_t rm) {
    emit32(0x38206800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdur(uint8_t rt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xF8400000u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitStur(uint8_t rt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xF8000000u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | rt);
}

void CodeGenerator::emitLdurD(uint8_t vt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xFC400000u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitSturD(uint8_t vt, uint8_t rn, int16_t imm9) {
    uint32_t i9 = static_cast<uint32_t>(imm9) & 0x1FFu;
    emit32(0xFC000000u | (i9 << 12) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitFldrdRegOff(uint8_t vt, uint8_t rn, uint8_t rm) {
    emit32(0xFC606800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitFstrdRegOff(uint8_t vt, uint8_t rn, uint8_t rm) {
    emit32(0xFC206800u | (static_cast<uint32_t>(rm) << 16) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitAdrp(uint8_t rd, int32_t immHi21) {
    uint32_t immlo = static_cast<uint32_t>(immHi21) & 3u;
    uint32_t immhi = (static_cast<uint32_t>(immHi21) >> 2) & 0x7FFFFu;
    emit32(0x90000000u | (immlo << 29) | (immhi << 5) | rd);
}

void CodeGenerator::emitAdr(uint8_t rd, int32_t imm21) {
    uint32_t immlo = static_cast<uint32_t>(imm21) & 3u;
    uint32_t immhi = (static_cast<uint32_t>(imm21) >> 2) & 0x7FFFFu;
    emit32(0x10000000u | (immlo << 29) | (immhi << 5) | rd);
}

// FP (double precision)
void CodeGenerator::emitFmovGprToFpr(uint8_t vd, uint8_t rn) {
    emit32(0x9E670000u | (static_cast<uint32_t>(rn) << 5) | vd);
}

void CodeGenerator::emitFmovFprToGpr(uint8_t rd, uint8_t vn) {
    emit32(0x9E660000u | (static_cast<uint32_t>(vn) << 5) | rd);
}

void CodeGenerator::emitFaddD(uint8_t vd, uint8_t vn, uint8_t vm) {
    emit32(0x1E602800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFsubD(uint8_t vd, uint8_t vn, uint8_t vm) {
    emit32(0x1E603800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFmulD(uint8_t vd, uint8_t vn, uint8_t vm) {
    emit32(0x1E600800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFdivD(uint8_t vd, uint8_t vn, uint8_t vm) {
    emit32(0x1E601800u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFnegD(uint8_t vd, uint8_t vn) {
    emit32(0x1E614000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFsqrtD(uint8_t vd, uint8_t vn) {
    emit32(0x1E61C000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFcmpD(uint8_t vn, uint8_t vm) {
    emit32(0x1E602000u | (static_cast<uint32_t>(vm) << 16) | (static_cast<uint32_t>(vn) << 5));
}

void CodeGenerator::emitFrintnD(uint8_t vd, uint8_t vn) {
    emit32(0x1E644000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFrintmD(uint8_t vd, uint8_t vn) {
    emit32(0x1E654000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFrintpD(uint8_t vd, uint8_t vn) {
    emit32(0x1E64C000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitFabsD(uint8_t vd, uint8_t vn) {
    emit32(0x1E60C000u | (static_cast<uint32_t>(vn) << 5) | vd);
}

void CodeGenerator::emitScvtfD(uint8_t vd, uint8_t rn) {
    emit32(0x9E620000u | (static_cast<uint32_t>(rn) << 5) | vd);
}

void CodeGenerator::emitFcvtzsD(uint8_t rd, uint8_t vn) {
    emit32(0x9E780000u | (static_cast<uint32_t>(vn) << 5) | rd);
}

void CodeGenerator::emitFldrd(uint8_t vt, uint8_t rn, uint32_t imm12) {
    emit32(0xFD400000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitFstrd(uint8_t vt, uint8_t rn, uint32_t imm12) {
    emit32(0xFD000000u | ((imm12 & 0xFFF) << 10) | (static_cast<uint32_t>(rn) << 5) | vt);
}

void CodeGenerator::emitSvc(uint16_t imm) {
    emit32(0xD4000001u | (static_cast<uint32_t>(imm) << 5));
}

void CodeGenerator::emitNop() {
    emit32(0xD503201Fu);
}

void CodeGenerator::emitWfi() {
    emit32(0xD503207Fu);
}

void CodeGenerator::emitYield() {
    emit32(0xD503203Fu);
}

void CodeGenerator::emitMsrDaifSet(uint8_t imm4) {
    emit32(0xD50340DFu | ((static_cast<uint32_t>(imm4) & 0xFu) << 8));
}

void CodeGenerator::emitMsrDaifClr(uint8_t imm4) {
    emit32(0xD50340FFu | ((static_cast<uint32_t>(imm4) & 0xFu) << 8));
}

// ============================================================================
// String interning
// ============================================================================

int32_t CodeGenerator::internString(const std::string& s) {
    auto it = stringPool_.find(s);
    if (it != stringPool_.end()) return it->second;
    while (rodata_.size() % 8 != 0) rodata_.push_back(0);
    int32_t off = static_cast<int32_t>(rodata_.size());
    stringPool_[s] = off;
    uint64_t len = static_cast<uint64_t>(s.size());
    for (int i = 0; i < 8; ++i) rodata_.push_back(static_cast<uint8_t>(len >> (i * 8)));
    for (char c : s) rodata_.push_back(static_cast<uint8_t>(c));
    rodata_.push_back(0);
    return off;
}

// ============================================================================
// Code generation
// ============================================================================

CompiledArtifact CodeGenerator::generate(const ir::Program& prog) {
    code_.clear(); rodata_.clear(); stringPool_.clear();
    funcOffsets_.clear(); funcRVAs_.clear(); funcCalls_.clear();
    globalIndex_.clear(); dataFixups_.clear(); entryOffset_ = 0;

    std::vector<ir::GlobalVar> globals = prog.globals;
    bool hasErr = false, hasFlag = false, hasType = false;
    for (const auto& g : globals) {
        if (g.name == "__ulang_error") hasErr = true;
        if (g.name == "__ulang_error_flag") hasFlag = true;
        if (g.name == "__ulang_error_type") hasType = true;
    }
    if (!hasErr)  globals.push_back({"__ulang_error", 0});
    if (!hasFlag) globals.push_back({"__ulang_error_flag", 0});
    if (!hasType) globals.push_back({"__ulang_error_type", 0});
    errGlobal_ = 0; errFlagGlobal_ = 0; errTypeGlobal_ = 0;
    for (uint32_t i = 0; i < globals.size(); ++i) {
        if (globals[i].name == "__ulang_error") errGlobal_ = i;
        if (globals[i].name == "__ulang_error_flag") errFlagGlobal_ = i;
        if (globals[i].name == "__ulang_error_type") errTypeGlobal_ = i;
        globalIndex_[globals[i].name] = i;
    }

    for (const auto& fn : prog.functions) {
        if (fn.get() == prog.entryFn) continue;
        compileFunction(*fn);
    }
    if (prog.entryFn) {
        entryOffset_ = static_cast<uint32_t>(codeLen());
        compileFunction(*prog.entryFn);
    }

    std::vector<CallFixup> unpatched;
    for (const auto& fix : funcCalls_) {
        auto it = funcOffsets_.find(fix.funcName);
        if (it != funcOffsets_.end()) {
            int32_t offset = static_cast<int32_t>(it->second) - static_cast<int32_t>(fix.patchOffset);
            uint32_t insn = 0;
            std::memcpy(&insn, &code_[fix.patchOffset], 4);
            if ((insn & 0xFC000000u) == 0x94000000u) {
                // BL
                insn = (insn & 0xFC000000u) | (static_cast<uint32_t>(offset / 4) & 0x03FFFFFFu);
                std::memcpy(&code_[fix.patchOffset], &insn, 4);
            } else if ((insn & 0x9F000000u) == 0x10000000u) {
                // ADR Xd, #imm21 (PC-relative function address)
                uint8_t rd = static_cast<uint8_t>(insn & 0x1Fu);
                uint32_t imm21 = static_cast<uint32_t>(offset) & 0x1FFFFFu;
                uint32_t immlo = imm21 & 3u;
                uint32_t immhi = (imm21 >> 2) & 0x7FFFFu;
                uint32_t patched = 0x10000000u | (immlo << 29) | (immhi << 5) | rd;
                std::memcpy(&code_[fix.patchOffset], &patched, 4);
            }
        } else {
            unpatched.push_back(fix);
        }
    }

    for (const auto& [name, off] : funcOffsets_) {
        funcRVAs_[name] = static_cast<uint32_t>(off);
    }

    CompiledArtifact art;
    art.code = std::move(code_);
    art.readOnlyData = std::move(rodata_);
    art.functionRVAs = std::move(funcRVAs_);
    art.entryOffset = entryOffset_;
    art.callFixups = std::move(unpatched);
    art.globals = std::move(globals);
    art.dataFixups = std::move(dataFixups_);
    return art;
}

void CodeGenerator::compileFunction(const ir::Function& fn) {
    while (codeLen() % 16 != 0) emitNop();
    funcOffsets_[fn.name] = codeLen();

    FuncContext ctx{fn, {}, {}, {}, {}, 0};

    int totalVRegs = fn.nextVRegId;
    if (totalVRegs < static_cast<int>(fn.params.size()))
        totalVRegs = static_cast<int>(fn.params.size());

    for (int id = 0; id < totalVRegs; ++id)
        ctx.slotOffsets[id] = id;

    int32_t localBytes = totalVRegs * 8;
    ctx.frameSize = localBytes;
    if (ctx.frameSize % 16 != 0) ctx.frameSize += 16 - (ctx.frameSize % 16);

    // Prologue: STP FP, LR, [SP, #-16]!; MOV FP, SP; SUB SP, SP, #frameSize
    emitStpPre(reg::FP, reg::LR, reg::SP, -16);
    emitMovFromSp(reg::FP);
    if (ctx.frameSize > 0) {
        if (ctx.frameSize <= 4095) {
            emitSubImm(reg::SP, reg::SP, static_cast<uint32_t>(ctx.frameSize));
        } else {
            emitLoadImm64(reg::X17, static_cast<uint64_t>(ctx.frameSize));
            emitSubSpReg(reg::X17);
        }
    }

    auto loadSlot = [&](uint8_t rd, int vregId) {
        uint64_t negOff = static_cast<uint64_t>(vregId + 1) * 8ULL;
        if (negOff <= 256ULL) {
            emitLdur(rd, reg::FP, -static_cast<int16_t>(negOff));
        } else {
            emitLoadImm64(reg::X17, negOff);
            emitSubReg(reg::X17, reg::FP, reg::X17);
            emitLdrImm(rd, reg::X17, 0);
        }
    };
    auto storeSlot = [&](uint8_t rt, int vregId) {
        uint64_t negOff = static_cast<uint64_t>(vregId + 1) * 8ULL;
        if (negOff <= 256ULL) {
            emitStur(rt, reg::FP, -static_cast<int16_t>(negOff));
        } else {
            emitLoadImm64(reg::X17, negOff);
            emitSubReg(reg::X17, reg::FP, reg::X17);
            emitStrImm(rt, reg::X17, 0);
        }
    };
    auto loadSlotF = [&](uint8_t vd, int vregId) {
        uint64_t negOff = static_cast<uint64_t>(vregId + 1) * 8ULL;
        if (negOff <= 256ULL) {
            emitLdurD(vd, reg::FP, -static_cast<int16_t>(negOff));
        } else {
            emitLoadImm64(reg::X17, negOff);
            emitSubReg(reg::X17, reg::FP, reg::X17);
            emitFldrd(vd, reg::X17, 0);
        }
    };
    auto storeSlotF = [&](uint8_t vt, int vregId) {
        uint64_t negOff = static_cast<uint64_t>(vregId + 1) * 8ULL;
        if (negOff <= 256ULL) {
            emitSturD(vt, reg::FP, -static_cast<int16_t>(negOff));
        } else {
            emitLoadImm64(reg::X17, negOff);
            emitSubReg(reg::X17, reg::FP, reg::X17);
            emitFstrd(vt, reg::X17, 0);
        }
    };

    // Store parameters
    static const uint8_t kParamRegs[] = {reg::X0, reg::X1, reg::X2, reg::X3,
                                          reg::X4, reg::X5, reg::X6, reg::X7};
    constexpr size_t kNumParamRegs = 8;
    for (size_t i = 0; i < fn.params.size(); ++i) {
        if (i < kNumParamRegs) {
            storeSlot(kParamRegs[i], fn.params[i].id);
        } else {
            uint64_t callerDisp = 16ULL + static_cast<uint64_t>(i - kNumParamRegs) * 8ULL;
            if (callerDisp < 4096ULL * 8ULL) {
                emitLdrImm(reg::X9, reg::FP, static_cast<uint32_t>(callerDisp / 8ULL));
            } else {
                emitLoadImm64(reg::X17, callerDisp);
                emitLdrRegOff(reg::X9, reg::FP, reg::X17);
            }
            storeSlot(reg::X9, fn.params[i].id);
        }
    }

    auto emitLoadGlobal = [&](uint8_t rd, uint32_t globalIdx, bool isByte) {
        DataFixup fix;
        fix.globalIndex = globalIdx;
        fix.adrpOffset = codeLen();
        fix.codeOffset = codeLen();
        fix.isStore = false;
        fix.isByte = isByte;
        emitAdrp(reg::X16, 0);
        fix.addOffset = codeLen();
        if (isByte) emitLdrbImm(rd, reg::X16, 0);
        else        emitLdrImm(rd, reg::X16, 0);
        dataFixups_.push_back(fix);
    };

    auto emitStoreGlobal = [&](uint8_t rs, uint32_t globalIdx, bool isByte) {
        DataFixup fix;
        fix.globalIndex = globalIdx;
        fix.adrpOffset = codeLen();
        fix.codeOffset = codeLen();
        fix.isStore = true;
        fix.isByte = isByte;
        emitAdrp(reg::X16, 0);
        fix.addOffset = codeLen();
        if (isByte) emitStrbImm(rs, reg::X16, 0);
        else        emitStrImm(rs, reg::X16, 0);
        dataFixups_.push_back(fix);
    };

    // Instruction emit
    for (const auto& b : fn.blocks) {
        ctx.blockOffsets[b.get()] = codeLen();
        for (const auto& inst : b->instructions) {
            switch (inst->op) {
            case ir::Op::ConstInt: {
                emitLoadImm64(reg::X9, static_cast<uint64_t>(inst->intVal));
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::ConstBool: {
                if (inst->intVal) emitMovImm16(reg::X9, 1, 0);
                else emitMovReg(reg::X9, reg::XZR);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::ConstStr: {
                int32_t strOff = internString(inst->strVal);
                emitLoadImm64(reg::X9, static_cast<uint64_t>(strOff));
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::ConstFloat: {
                uint64_t bits = 0;
                std::memcpy(&bits, &inst->floatVal, 8);
                emitLoadImm64(reg::X9, bits);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Copy: {
                loadSlot(reg::X9, inst->src1.id);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Add: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFaddD(0, 0, 1); storeSlotF(0, inst->dst.id);
                } else {
                    loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                    emitAddReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                }
                break;
            }
            case ir::Op::Sub: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFsubD(0, 0, 1); storeSlotF(0, inst->dst.id);
                } else {
                    loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                    emitSubReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                }
                break;
            }
            case ir::Op::Mul: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFmulD(0, 0, 1); storeSlotF(0, inst->dst.id);
                } else {
                    loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                    emitMulReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                }
                break;
            }
            case ir::Op::Div: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFdivD(0, 0, 1); storeSlotF(0, inst->dst.id);
                } else {
                    loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                    emitSdiv(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                }
                break;
            }
            case ir::Op::Mod: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitSdiv(reg::X11, reg::X9, reg::X10);
                emitMsub(reg::X9, reg::X11, reg::X10, reg::X9);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Pow: {
                loadSlot(reg::X9, inst->src1.id);
                loadSlot(reg::X10, inst->src2.id);
                emitMovImm16(reg::X11, 1, 0);
                size_t testPos = codeLen();
                emitCbz(reg::X10, 0);
                size_t loopStart = codeLen();
                // TST x10, #1  =>  ANDS X12, X10, #1
                emit32(0xF2400000u | (static_cast<uint32_t>(reg::X10) << 5) | reg::X12);
                size_t skipMul = codeLen();
                emitBCond(cond::EQ, 0);
                emitMulReg(reg::X11, reg::X11, reg::X9);
                { // patch skip
                    int32_t off = static_cast<int32_t>(codeLen()) - static_cast<int32_t>(skipMul);
                    uint32_t insn = 0; std::memcpy(&insn, &code_[skipMul], 4);
                    insn = (insn & ~(0x7FFFFu << 5)) | ((static_cast<uint32_t>(off / 4) & 0x7FFFFu) << 5);
                    std::memcpy(&code_[skipMul], &insn, 4);
                }
                emitMulReg(reg::X9, reg::X9, reg::X9);
                // LSR X10, X10, #1  (UBFM X10, X10, #1, #63)
                emit32(0xD341FC00u | (static_cast<uint32_t>(reg::X10) << 5) | reg::X10);
                emitCbnz(reg::X10, static_cast<int32_t>(loopStart) - static_cast<int32_t>(codeLen()));
                { // patch CBZ
                    int32_t off = static_cast<int32_t>(codeLen()) - static_cast<int32_t>(testPos);
                    uint32_t insn = 0; std::memcpy(&insn, &code_[testPos], 4);
                    insn = (insn & ~(0x7FFFFu << 5)) | ((static_cast<uint32_t>(off / 4) & 0x7FFFFu) << 5);
                    std::memcpy(&code_[testPos], &insn, 4);
                }
                storeSlot(reg::X11, inst->dst.id);
                break;
            }
            case ir::Op::Shl: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitLslReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Shr: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitLsrReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::BitAnd: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitAndReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::BitOr: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitOrrReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::BitXor: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                emitEorReg(reg::X9, reg::X9, reg::X10); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::BitNot: {
                loadSlot(reg::X9, inst->src1.id);
                // ORN X9, XZR, X9
                emit32(0xAA2003E0u | (static_cast<uint32_t>(reg::X9) << 16) | reg::X9);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Neg: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    loadSlotF(0, inst->src1.id); emitFnegD(0, 0); storeSlotF(0, inst->dst.id);
                } else {
                    loadSlot(reg::X9, inst->src1.id); emitNeg(reg::X9, reg::X9);
                    storeSlot(reg::X9, inst->dst.id);
                }
                break;
            }
            case ir::Op::Not: {
                loadSlot(reg::X9, inst->src1.id);
                emitCmpImm(reg::X9, 0);
                emitCset(reg::X9, cond::EQ);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Eq: case ir::Op::Ne: case ir::Op::Lt:
            case ir::Op::Le: case ir::Op::Gt: case ir::Op::Ge: {
                bool isFloat = inst->src1.type == ir::Type::F64 || inst->src2.type == ir::Type::F64;
                uint8_t cc = cond::EQ;
                if (isFloat) {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFcmpD(0, 1);
                    switch (inst->op) {
                        case ir::Op::Eq: cc = cond::EQ; break;
                        case ir::Op::Ne: cc = cond::NE; break;
                        case ir::Op::Lt: cc = cond::MI; break;
                        case ir::Op::Le: cc = cond::LS; break;
                        case ir::Op::Gt: cc = cond::GT; break;
                        case ir::Op::Ge: cc = cond::GE; break;
                        default: break;
                    }
                } else {
                    loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                    emitCmpReg(reg::X9, reg::X10);
                    switch (inst->op) {
                        case ir::Op::Eq: cc = cond::EQ; break;
                        case ir::Op::Ne: cc = cond::NE; break;
                        case ir::Op::Lt: cc = cond::LT; break;
                        case ir::Op::Le: cc = cond::LE; break;
                        case ir::Op::Gt: cc = cond::GT; break;
                        case ir::Op::Ge: cc = cond::GE; break;
                        default: break;
                    }
                }
                emitCset(reg::X9, cc);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Jmp: {
                size_t pos = codeLen(); emitB(0);
                ctx.blockJumps.push_back({pos, inst->target});
                break;
            }
            case ir::Op::Branch: {
                loadSlot(reg::X9, inst->src1.id);
                size_t truePos = codeLen(); emitCbnz(reg::X9, 0);
                ctx.condBlockJumps.push_back({truePos, inst->target});
                size_t falsePos = codeLen(); emitB(0);
                ctx.blockJumps.push_back({falsePos, inst->elseTgt});
                break;
            }
            case ir::Op::Call: {
                size_t extraArgs = inst->args.size() > kNumParamRegs ? inst->args.size() - kNumParamRegs : 0;
                uint32_t extraSpace = 0;
                if (extraArgs > 0) {
                    extraSpace = static_cast<uint32_t>(extraArgs * 8);
                    if (extraSpace % 16) extraSpace += 16 - (extraSpace % 16);
                    emitSubImm(reg::SP, reg::SP, extraSpace);
                }
                for (size_t i = 0; i < inst->args.size(); ++i) {
                    if (i < kNumParamRegs) loadSlot(kParamRegs[i], inst->args[i].id);
                    else {
                        loadSlot(reg::X9, inst->args[i].id);
                        emitStrImm(reg::X9, reg::SP, static_cast<uint32_t>(i - kNumParamRegs));
                    }
                }
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({inst->callName, patch, patch + 4});
                if (extraArgs > 0) emitAddImm(reg::SP, reg::SP, extraSpace);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0)
                    storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::Print: case ir::Op::Println: {
                std::string rtName = (inst->op == ir::Op::Print) ? "ulang_print" : "ulang_println";
                loadSlot(reg::X0, inst->src1.id);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({rtName, patch, patch + 4});
                break;
            }
            case ir::Op::ConcatStr: {
                loadSlot(reg::X0, inst->src1.id); loadSlot(reg::X1, inst->src2.id);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({"ulang_concat_str", patch, patch + 4});
                storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::IntToStr: {
                loadSlot(reg::X0, inst->src1.id);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({"ulang_int_to_str", patch, patch + 4});
                storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::FloatToStr: {
                loadSlotF(0, inst->src1.id);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({"ulang_float_to_str", patch, patch + 4});
                storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::IntToFloat: {
                loadSlot(reg::X9, inst->src1.id);
                emitScvtfD(0, reg::X9); storeSlotF(0, inst->dst.id);
                break;
            }
            case ir::Op::FloatToInt: {
                loadSlotF(0, inst->src1.id);
                emitFcvtzsD(reg::X9, 0); storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::MathUnary: {
                const std::string& name = inst->callName;
                if (name == "sqrt") { loadSlotF(0, inst->src1.id); emitFsqrtD(0, 0); storeSlotF(0, inst->dst.id); }
                else if (name == "floor") { loadSlotF(0, inst->src1.id); emitFrintmD(0, 0); storeSlotF(0, inst->dst.id); }
                else if (name == "ceil") { loadSlotF(0, inst->src1.id); emitFrintpD(0, 0); storeSlotF(0, inst->dst.id); }
                else if (name == "round") { loadSlotF(0, inst->src1.id); emitFrintnD(0, 0); storeSlotF(0, inst->dst.id); }
                else if (name == "abs") { loadSlotF(0, inst->src1.id); emitFabsD(0, 0); storeSlotF(0, inst->dst.id); }
                else {
                    loadSlotF(0, inst->src1.id);
                    size_t patch = codeLen(); emitBl(0);
                    funcCalls_.push_back({"ulang_math_" + name, patch, patch + 4});
                    storeSlotF(0, inst->dst.id);
                }
                break;
            }
            case ir::Op::MathBinary: {
                const std::string& name = inst->callName;
                if (name == "hypot") {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    emitFmulD(0, 0, 0); emitFmulD(1, 1, 1);
                    emitFaddD(0, 0, 1); emitFsqrtD(0, 0); storeSlotF(0, inst->dst.id);
                } else if (name == "pow") {
                    loadSlotF(0, inst->src1.id); loadSlotF(1, inst->src2.id);
                    size_t patch = codeLen(); emitBl(0);
                    funcCalls_.push_back({"ulang_math_pow", patch, patch + 4});
                    storeSlotF(0, inst->dst.id);
                } else emitNop();
                break;
            }
            case ir::Op::Alloc: {
                loadSlot(reg::X0, inst->src1.id);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({"ulang_alloc", patch, patch + 4});
                storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::Load: {
                loadSlot(reg::X9, inst->src1.id);
                if (inst->dst.type == ir::Type::I8) {
                    if (inst->intVal >= 0 && inst->intVal < 4096) emitLdrbImm(reg::X9, reg::X9, static_cast<uint32_t>(inst->intVal));
                    else { emitLoadImm64(reg::X10, static_cast<uint64_t>(inst->intVal)); emitLdrbRegOff(reg::X9, reg::X9, reg::X10); }
                } else {
                    if (inst->intVal >= 0 && inst->intVal < 4096 * 8 && inst->intVal % 8 == 0) emitLdrImm(reg::X9, reg::X9, static_cast<uint32_t>(inst->intVal) / 8);
                    else { emitLoadImm64(reg::X10, static_cast<uint64_t>(inst->intVal)); emitLdrRegOff(reg::X9, reg::X9, reg::X10); }
                }
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Store: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                if (inst->src2.type == ir::Type::I8) {
                    if (inst->intVal >= 0 && inst->intVal < 4096) emitStrbImm(reg::X10, reg::X9, static_cast<uint32_t>(inst->intVal));
                    else { emitLoadImm64(reg::X11, static_cast<uint64_t>(inst->intVal)); emitStrbRegOff(reg::X10, reg::X9, reg::X11); }
                } else {
                    if (inst->intVal >= 0 && inst->intVal < 4096 * 8 && inst->intVal % 8 == 0) emitStrImm(reg::X10, reg::X9, static_cast<uint32_t>(inst->intVal) / 8);
                    else { emitLoadImm64(reg::X11, static_cast<uint64_t>(inst->intVal)); emitStrRegOff(reg::X10, reg::X9, reg::X11); }
                }
                break;
            }
            case ir::Op::CallPtr: {
                size_t extraArgs = inst->args.size() > kNumParamRegs ? inst->args.size() - kNumParamRegs : 0;
                uint32_t extraSpace = 0;
                if (extraArgs > 0) {
                    extraSpace = static_cast<uint32_t>(extraArgs * 8);
                    if (extraSpace % 16) extraSpace += 16 - (extraSpace % 16);
                    emitSubImm(reg::SP, reg::SP, extraSpace);
                }
                for (size_t i = 0; i < inst->args.size(); ++i) {
                    if (i < kNumParamRegs) loadSlot(kParamRegs[i], inst->args[i].id);
                    else { loadSlot(reg::X9, inst->args[i].id); emitStrImm(reg::X9, reg::SP, static_cast<uint32_t>(i - kNumParamRegs)); }
                }
                loadSlot(reg::X16, inst->src1.id);
                emitBlr(reg::X16);
                if (extraArgs > 0) emitAddImm(reg::SP, reg::SP, extraSpace);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0)
                    storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::SetErr: {
                loadSlot(reg::X9, inst->src1.id);
                emitStoreGlobal(reg::X9, errGlobal_, false);
                emitMovImm16(reg::X9, 1, 0);
                emitStoreGlobal(reg::X9, errFlagGlobal_, false);
                break;
            }
            case ir::Op::GetErr: {
                emitLoadGlobal(reg::X9, errFlagGlobal_, false);
                storeSlot(reg::X9, inst->dst.id); break;
            }
            case ir::Op::GetErrValue: {
                emitLoadGlobal(reg::X9, errGlobal_, false);
                storeSlot(reg::X9, inst->dst.id); break;
            }
            case ir::Op::ClearErr: {
                emitMovReg(reg::X9, reg::XZR);
                emitStoreGlobal(reg::X9, errFlagGlobal_, false); break;
            }
            case ir::Op::SetErrType: {
                emitLoadImm64(reg::X9, static_cast<uint64_t>(inst->intVal));
                emitStoreGlobal(reg::X9, errTypeGlobal_, false); break;
            }
            case ir::Op::GetErrType: {
                emitLoadGlobal(reg::X9, errTypeGlobal_, false);
                storeSlot(reg::X9, inst->dst.id); break;
            }
            case ir::Op::LoadGlobal: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                emitLoadGlobal(reg::X9, it->second, inst->intVal == 1);
                storeSlot(reg::X9, inst->dst.id); break;
            }
            case ir::Op::StoreGlobal: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                loadSlot(reg::X9, inst->src1.id);
                emitStoreGlobal(reg::X9, it->second, inst->intVal == 1); break;
            }
            case ir::Op::FuncAddr: {
                size_t patch = codeLen();
                emitAdr(reg::X9, 0); // 4 bytes, patched with PC-relative byte offset
                funcCalls_.push_back({inst->callName, patch, patch + 4});
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::SlotAddr: {
                uint64_t negOff = static_cast<uint64_t>(inst->src1.id + 1) * 8ULL;
                if (negOff <= 4095ULL) {
                    emitSubImm(reg::X9, reg::FP, static_cast<uint32_t>(negOff));
                } else {
                    emitLoadImm64(reg::X17, negOff);
                    emitSubReg(reg::X9, reg::FP, reg::X17);
                }
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::GlobalAddr: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                DataFixup fix;
                fix.globalIndex = it->second;
                fix.adrpOffset = codeLen();
                fix.codeOffset = codeLen();
                fix.isStore = false;
                fix.isByte = true;
                emitAdrp(reg::X16, 0);
                fix.addOffset = codeLen();
                emitAddImm(reg::X9, reg::X16, 0);
                dataFixups_.push_back(fix);
                storeSlot(reg::X9, inst->dst.id);
                break;
            }
            case ir::Op::Exit: // not implemented here: falls back to return
            case ir::Op::Ret: {
                if (inst->src1.type != ir::Type::Void && inst->src1.id >= 0)
                    loadSlot(reg::X0, inst->src1.id);
                emitMovToSp(reg::FP);
                emitLdpPost(reg::FP, reg::LR, reg::SP, 16);
                emitRet();
                break;
            }
            case ir::Op::RawLoad: {
                loadSlot(reg::X9, inst->src1.id);
                if (inst->intVal == 8) emitLdrbImm(reg::X9, reg::X9, 0);
                else if (inst->intVal == 16) emit32(0x79400000u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X9);
                else if (inst->intVal == 32) emit32(0xB9400000u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X9);
                else emitLdrImm(reg::X9, reg::X9, 0);
                storeSlot(reg::X9, inst->dst.id); break;
            }
            case ir::Op::RawStore: {
                loadSlot(reg::X9, inst->src1.id); loadSlot(reg::X10, inst->src2.id);
                if (inst->intVal == 8) emitStrbImm(reg::X10, reg::X9, 0);
                else if (inst->intVal == 16) emit32(0x79000000u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X10);
                else if (inst->intVal == 32) emit32(0xB9000000u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X10);
                else emitStrImm(reg::X10, reg::X9, 0);
                break;
            }
            case ir::Op::CpuCli:
                emitMsrDaifSet(0xF); break;
            case ir::Op::CpuSti:
                emitMsrDaifClr(0xF); break;
            case ir::Op::CpuHlt:
                emitWfi(); break;
            case ir::Op::CpuPause:
                emitYield(); break;
            case ir::Op::CpuIn:
            case ir::Op::CpuReadCr:
            case ir::Op::CpuRdmsr:
            case ir::Op::CpuCpuid:
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    storeSlot(reg::XZR, inst->dst.id);
                }
                break;
            case ir::Op::CpuOut:
            case ir::Op::CpuWriteCr:
            case ir::Op::CpuInvlpg:
            case ir::Op::CpuWrmsr:
            case ir::Op::CpuLidt:
            case ir::Op::CpuLgdt:
            case ir::Op::CpuLtr:
            case ir::Op::CpuSwapgs:
            case ir::Op::CpuSysretq:
            case ir::Op::CpuUD2:
                emitNop(); break;
            case ir::Op::CpuIret:
            case ir::Op::CpuEret:
                emit32(0xD69F03E0u); // ERET
                break;
            case ir::Op::CpuRdtsc:
                emit32(0xD53BE040u | reg::X9); // MRS X9, CNTVCT_EL0
                storeSlot(reg::X9, inst->dst.id);
                break;
            case ir::Op::CpuSyscallStub:
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    storeSlot(reg::XZR, inst->dst.id);
                }
                break;
            case ir::Op::CpuEnterUser:
                if (inst->args.size() >= 5) {
                    loadSlot(reg::X9, inst->args[0].id);
                    emit32(0xD5184020u | reg::X9); // MSR ELR_EL1, X9
                    loadSlot(reg::X9, inst->args[1].id);
                    emit32(0xD5184100u | reg::X9); // MSR SP_EL0, X9
                    loadSlot(reg::X9, inst->args[4].id);
                    emit32(0xD5184000u | reg::X9); // MSR SPSR_EL1, X9
                    emit32(0xD69F03E0u);           // ERET
                }
                break;
            case ir::Op::CpuIsrStub: {
                // Allocate 256 bytes and write an AArch64 EL1 exception trampoline:
                // saves X0..X30, ELR_EL1, SPSR_EL1, calls handler(x0=sp), switches sp if x0!=0, ERET.
                std::vector<uint32_t> tpl;
                tpl.push_back(0xD10443FFu); // sub sp, sp, #272
                for (uint32_t p = 0; p < 15; ++p) {
                    uint32_t r1 = p * 2;
                    uint32_t r2 = p * 2 + 1;
                    tpl.push_back(0xA9000000u | (p * 2u << 15) | (r2 << 10) | (31u << 5) | r1); // stp x(2p), x(2p+1), [sp, #16p]
                }
                tpl.push_back(0xF9007BFEu); // str x30, [sp, #240]
                tpl.push_back(0xD5384029u); // mrs x9, elr_el1
                tpl.push_back(0xD538400Au); // mrs x10, spsr_el1
                tpl.push_back(0xA9000000u | (31u << 15) | (10u << 10) | (31u << 5) | 9u); // stp x9, x10, [sp, #248]
                tpl.push_back(0x910003E0u); // mov x0, sp
                size_t ldrIdx = tpl.size();
                tpl.push_back(0x58000010u); // ldr x16, #lit (patched below)
                tpl.push_back(0xD63F0200u); // blr x16
                tpl.push_back(0xB4000040u); // cbz x0, +8
                tpl.push_back(0x9100001Fu); // mov sp, x0
                tpl.push_back(0xA9400000u | (31u << 15) | (10u << 10) | (31u << 5) | 9u); // ldp x9, x10, [sp, #248]
                tpl.push_back(0xD5184029u); // msr elr_el1, x9
                tpl.push_back(0xD518400Au); // msr spsr_el1, x10
                tpl.push_back(0xF9407BFEu); // ldr x30, [sp, #240]
                for (int p = 14; p >= 0; --p) {
                    uint32_t r1 = static_cast<uint32_t>(p * 2);
                    uint32_t r2 = static_cast<uint32_t>(p * 2 + 1);
                    tpl.push_back(0xA9400000u | (static_cast<uint32_t>(p) * 2u << 15) | (r2 << 10) | (31u << 5) | r1);
                }
                tpl.push_back(0x910443FFu); // add sp, sp, #272
                tpl.push_back(0xD69F03E0u); // eret
                if (tpl.size() % 2 != 0) tpl.push_back(0xD503201Fu); // nop to 8-byte align literal
                size_t litOffWords = tpl.size() - ldrIdx;
                tpl[ldrIdx] = 0x58000000u | ((static_cast<uint32_t>(litOffWords) & 0x7FFFFu) << 5) | 16u;
                uint32_t litByteOff = static_cast<uint32_t>(tpl.size() * 4);

                emitMovImm16(reg::X0, 256, 0);
                size_t patch = codeLen(); emitBl(0);
                funcCalls_.push_back({"ulang_alloc", patch, patch + 4});
                for (size_t i = 0; i < tpl.size(); ++i) {
                    emitLoadImm64(reg::X9, tpl[i]);
                    emit32(0xB9000000u | ((static_cast<uint32_t>(i) & 0xFFFu) << 10) |
                           (static_cast<uint32_t>(reg::X0) << 5) | reg::X9); // str w9, [x0, #4*i]
                }
                loadSlot(reg::X9, inst->src1.id);
                emitStrImm(reg::X9, reg::X0, litByteOff / 8); // str x9, [x0, #litByteOff]
                emit32(0xD5033B9Fu); // dsb ish
                emit32(0xD5033FDFu); // isb
                storeSlot(reg::X0, inst->dst.id);
                break;
            }
            case ir::Op::CpuBarrier: {
                if (inst->intVal == 1) emit32(0xD5033F9Fu);      // DSB SY
                else if (inst->intVal == 2) emit32(0xD5033FDFu); // ISB
                else if (inst->intVal == 3) emit32(0xD503205Fu); // WFE
                else if (inst->intVal == 4) emit32(0xD503209Fu); // SEV
                else emit32(0xD5033FBFu);                        // DMB SY
                break;
            }
            case ir::Op::CpuSysReg: {
                static const uint32_t kSysRegEnc[] = {
                    0x00C000u, // 0: VBAR_EL1 (op1=0,CRn=12,CRm=0,op2=0)
                    0x002000u, // 1: TTBR0_EL1
                    0x002020u, // 2: TTBR1_EL1
                    0x001000u, // 3: SCTLR_EL1
                    0x002040u, // 4: TCR_EL1
                    0x00A200u, // 5: MAIR_EL1
                    0x004020u, // 6: ELR_EL1
                    0x005200u, // 7: ESR_EL1
                    0x006000u, // 8: FAR_EL1
                    0x004000u  // 9: SPSR_EL1
                };
                bool isRead = (inst->dst.type != ir::Type::Void && inst->dst.id >= 0);
                if (inst->intVal == 10) { // SP
                    if (isRead) { emitMovFromSp(reg::X9); storeSlot(reg::X9, inst->dst.id); }
                    else { loadSlot(reg::X9, inst->src1.id); emitMovToSp(reg::X9); }
                } else if (inst->intVal >= 0 && inst->intVal < 10) {
                    uint32_t enc = kSysRegEnc[inst->intVal];
                    if (isRead) {
                        emit32(0xD5380000u | enc | reg::X9);
                        storeSlot(reg::X9, inst->dst.id);
                    } else {
                        loadSlot(reg::X9, inst->src1.id);
                        emit32(0xD5180000u | enc | reg::X9);
                    }
                } else {
                    emitNop();
                }
                break;
            }
            case ir::Op::CpuAtomic: {
                if (inst->intVal == 0) { // atomic_load(addr) -> dst
                    loadSlot(reg::X10, inst->src1.id);
                    emit32(0xC8DFFC00u | (static_cast<uint32_t>(reg::X10) << 5) | reg::X9); // LDAR X9, [X10]
                    storeSlot(reg::X9, inst->dst.id);
                } else if (inst->intVal == 1) { // atomic_store(addr, val)
                    loadSlot(reg::X9, inst->src1.id);
                    loadSlot(reg::X10, inst->src2.id);
                    emit32(0xC89FFC00u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X10); // STLR X10, [X9]
                } else if (inst->intVal == 2) { // atomic_add(addr, delta) -> old
                    loadSlot(reg::X9, inst->src1.id);
                    loadSlot(reg::X10, inst->src2.id);
                    size_t loopPos = codeLen();
                    emit32(0xC85FFC00u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X11); // LDAXR X11, [X9]
                    emitAddReg(reg::X12, reg::X11, reg::X10);
                    emit32(0xC800FC00u | (static_cast<uint32_t>(reg::X13) << 16) |
                           (static_cast<uint32_t>(reg::X9) << 5) | reg::X12); // STLXR W13, X12, [X9]
                    int32_t back = static_cast<int32_t>(loopPos) - static_cast<int32_t>(codeLen());
                    emit32(0x35000000u | ((static_cast<uint32_t>(back / 4) & 0x7FFFFu) << 5) | reg::X13); // CBNZ W13
                    storeSlot(reg::X11, inst->dst.id);
                } else if (inst->intVal == 3 && !inst->args.empty()) { // atomic_cas(addr, expected, desired) -> old
                    loadSlot(reg::X9, inst->src1.id);
                    loadSlot(reg::X10, inst->src2.id);
                    loadSlot(reg::X11, inst->args[0].id);
                    size_t loopPos = codeLen();
                    emit32(0xC85FFC00u | (static_cast<uint32_t>(reg::X9) << 5) | reg::X12); // LDAXR X12, [X9]
                    emitCmpReg(reg::X12, reg::X10);
                    emitBCond(cond::NE, 12); // skip STLXR + CBNZ (3 instructions = 12 bytes)
                    emit32(0xC800FC00u | (static_cast<uint32_t>(reg::X13) << 16) |
                           (static_cast<uint32_t>(reg::X9) << 5) | reg::X11); // STLXR W13, X11, [X9]
                    int32_t back = static_cast<int32_t>(loopPos) - static_cast<int32_t>(codeLen());
                    emit32(0x35000000u | ((static_cast<uint32_t>(back / 4) & 0x7FFFFu) << 5) | reg::X13); // CBNZ W13
                    emit32(0xD5033BBFu); // DMB ISH
                    storeSlot(reg::X12, inst->dst.id);
                }
                break;
            }
            case ir::Op::CpuSyscall: {
                for (size_t i = 0; i < inst->args.size() && i < 6; ++i) {
                    loadSlot(kParamRegs[i], inst->args[i].id);
                }
                loadSlot(reg::X8, inst->src1.id);
                emitSvc(0);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    storeSlot(reg::X0, inst->dst.id);
                }
                break;
            }
            case ir::Op::AsyncSpawn: {
                // Stub for ARM64 - return function pointer as task id
                loadSlot(reg::X0, inst->dst.id);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    storeSlot(reg::X0, inst->dst.id);
                }
                break;
            }
            case ir::Op::AsyncYield: {
                // Stub for ARM64 - do nothing
                emitNop();
                break;
            }
            case ir::Op::AsyncAwait: {
                // Stub for ARM64 - return task id
                loadSlot(reg::X0, inst->src1.id);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    storeSlot(reg::X0, inst->dst.id);
                }
                break;
            }
            case ir::Op::AsyncSleep:
            case ir::Op::AsyncWaitAll:
                emitNop();
                break;
            case ir::Op::AsyncTaskDone:
            case ir::Op::AsyncCancel:
            case ir::Op::AsyncTaskId:
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitMovImm16(reg::X0, (uint16_t)(inst->op == ir::Op::AsyncTaskDone ? 1 : 0));
                    storeSlot(reg::X0, inst->dst.id);
                }
                break;
            case ir::Op::Nop:
                emitNop(); break;
            default:
                break;
            } // switch
        }
    }

    // Resolve block jumps (B 26-bit)
    for (const auto& jmp : ctx.blockJumps) {
        size_t targetOff = ctx.blockOffsets[jmp.second];
        int32_t offset = static_cast<int32_t>(targetOff) - static_cast<int32_t>(jmp.first);
        uint32_t insn = 0; std::memcpy(&insn, &code_[jmp.first], 4);
        insn = (insn & 0xFC000000u) | (static_cast<uint32_t>(offset / 4) & 0x03FFFFFFu);
        std::memcpy(&code_[jmp.first], &insn, 4);
    }
    // Resolve conditional jumps (19-bit)
    for (const auto& jmp : ctx.condBlockJumps) {
        size_t targetOff = ctx.blockOffsets[jmp.second];
        int32_t offset = static_cast<int32_t>(targetOff) - static_cast<int32_t>(jmp.first);
        uint32_t insn = 0; std::memcpy(&insn, &code_[jmp.first], 4);
        insn = (insn & ~(0x7FFFFu << 5)) | ((static_cast<uint32_t>(offset / 4) & 0x7FFFFu) << 5);
        std::memcpy(&code_[jmp.first], &insn, 4);
    }
}

} // namespace ulang::codegen::arm64
