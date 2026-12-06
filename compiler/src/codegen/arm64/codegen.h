// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include "ir/ir.h"
#include "codegen/x64/codegen.h"

namespace ulang::codegen::arm64 {

enum class ABI {
    Linux,
    SysV
};

using CallFixup = codegen::x64::CallFixup;

struct DataFixup {
    uint32_t globalIndex{0};
    size_t adrpOffset{0};
    size_t codeOffset{0};
    size_t addOffset{0};
    bool isStore{false};
    bool isByte{false};
};

struct CompiledArtifact {
    std::vector<uint8_t> code;
    std::vector<uint8_t> readOnlyData;
    std::unordered_map<std::string, uint32_t> functionRVAs;
    uint32_t entryOffset{0};
    std::vector<CallFixup> callFixups;
    std::vector<ir::GlobalVar> globals;
    std::vector<DataFixup> dataFixups;
};

// AArch64 condition codes
namespace cond {
    constexpr uint8_t EQ = 0;
    constexpr uint8_t NE = 1;
    constexpr uint8_t HS = 2; // unsigned >=
    constexpr uint8_t LO = 3; // unsigned <
    constexpr uint8_t MI = 4; // negative
    constexpr uint8_t PL = 5; // positive
    constexpr uint8_t VS = 6; // overflow
    constexpr uint8_t VC = 7; // no overflow
    constexpr uint8_t HI = 8; // unsigned >
    constexpr uint8_t LS = 9; // unsigned <=
    constexpr uint8_t GE = 10;
    constexpr uint8_t LT = 11;
    constexpr uint8_t GT = 12;
    constexpr uint8_t LE = 13;
} // namespace cond

// AArch64 register names
namespace reg {
    constexpr uint8_t X0  = 0;
    constexpr uint8_t X1  = 1;
    constexpr uint8_t X2  = 2;
    constexpr uint8_t X3  = 3;
    constexpr uint8_t X4  = 4;
    constexpr uint8_t X5  = 5;
    constexpr uint8_t X6  = 6;
    constexpr uint8_t X7  = 7;
    constexpr uint8_t X8  = 8;
    constexpr uint8_t X9  = 9;
    constexpr uint8_t X10 = 10;
    constexpr uint8_t X11 = 11;
    constexpr uint8_t X12 = 12;
    constexpr uint8_t X13 = 13;
    constexpr uint8_t X14 = 14;
    constexpr uint8_t X15 = 15;
    constexpr uint8_t X16 = 16; // IP0
    constexpr uint8_t X17 = 17; // IP1
    constexpr uint8_t X19 = 19;
    constexpr uint8_t X20 = 20;
    constexpr uint8_t X28 = 28;
    constexpr uint8_t X29 = 29; // FP
    constexpr uint8_t X30 = 30; // LR
    constexpr uint8_t SP  = 31;
    constexpr uint8_t XZR = 31;
    constexpr uint8_t FP  = 29;
    constexpr uint8_t LR  = 30;
} // namespace reg

class CodeGenerator {
public:
    CodeGenerator();
    explicit CodeGenerator(ABI abi);
    explicit CodeGenerator(int abi);
    explicit CodeGenerator(codegen::x64::ABI abi);

    CompiledArtifact generate(const ir::Program& prog);

    // Emitters
    void emitByte(uint8_t b) { code_.push_back(b); }
    void emitBytes(std::initializer_list<uint8_t> bytes) {
        code_.insert(code_.end(), bytes.begin(), bytes.end());
    }
    void emitU32(uint32_t v) {
        for (int i = 0; i < 4; ++i) code_.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    void emitU64(uint64_t v) {
        for (int i = 0; i < 8; ++i) code_.push_back(static_cast<uint8_t>(v >> (i * 8)));
    }
    size_t codeLen() const { return code_.size(); }

    void emit32(uint32_t insn);

    // Register moves
    void emitMovReg(uint8_t rd, uint8_t rn);
    void emitMovFromSp(uint8_t rd);
    void emitMovToSp(uint8_t rn);
    void emitMovImm16(uint8_t rd, uint16_t imm, uint8_t shift = 0);
    void emitMovkImm16(uint8_t rd, uint16_t imm, uint8_t shift);
    void emitLoadImm64(uint8_t rd, uint64_t val);

    // Arithmetic
    void emitAddImm(uint8_t rd, uint8_t rn, uint32_t imm12);
    void emitSubImm(uint8_t rd, uint8_t rn, uint32_t imm12);
    void emitSubSpReg(uint8_t rm);
    void emitAddReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitSubReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitMulReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitSdiv(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitMsub(uint8_t rd, uint8_t rn, uint8_t rm, uint8_t ra);
    void emitNeg(uint8_t rd, uint8_t rn);

    // Bitwise
    void emitAndReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitOrrReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitEorReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitLslReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitLsrReg(uint8_t rd, uint8_t rn, uint8_t rm);
    void emitAsrReg(uint8_t rd, uint8_t rn, uint8_t rm);

    // Comparison
    void emitCmpReg(uint8_t rn, uint8_t rm);
    void emitCmpImm(uint8_t rn, uint32_t imm12);
    void emitCset(uint8_t rd, uint8_t cond);

    // Branches
    void emitB(int32_t offset26);
    void emitBCond(uint8_t cond, int32_t offset19);
    void emitBl(int32_t offset26);
    void emitRet();
    void emitBr(uint8_t rn);
    void emitBlr(uint8_t rn);
    void emitCbz(uint8_t rt, int32_t offset19);
    void emitCbnz(uint8_t rt, int32_t offset19);

    // Memory
    void emitStrPre(uint8_t rt, uint8_t rn, int16_t imm9);
    void emitLdrPost(uint8_t rt, uint8_t rn, int16_t imm9);
    void emitStrImm(uint8_t rt, uint8_t rn, uint32_t imm12);
    void emitLdrImm(uint8_t rt, uint8_t rn, uint32_t imm12);
    void emitStrbImm(uint8_t rt, uint8_t rn, uint32_t imm12);
    void emitLdrbImm(uint8_t rt, uint8_t rn, uint32_t imm12);
    void emitStpPre(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t imm7);
    void emitLdpPost(uint8_t rt1, uint8_t rt2, uint8_t rn, int16_t imm7);
    void emitLdrRegOff(uint8_t rt, uint8_t rn, uint8_t rm);
    void emitStrRegOff(uint8_t rt, uint8_t rn, uint8_t rm);
    void emitStrbRegOff(uint8_t rt, uint8_t rn, uint8_t rm);
    void emitLdrbRegOff(uint8_t rt, uint8_t rn, uint8_t rm);
    void emitLdur(uint8_t rt, uint8_t rn, int16_t imm9);
    void emitStur(uint8_t rt, uint8_t rn, int16_t imm9);
    void emitLdurD(uint8_t vt, uint8_t rn, int16_t imm9);
    void emitSturD(uint8_t vt, uint8_t rn, int16_t imm9);
    void emitFldrdRegOff(uint8_t vt, uint8_t rn, uint8_t rm);
    void emitFstrdRegOff(uint8_t vt, uint8_t rn, uint8_t rm);

    // PC-relative
    void emitAdrp(uint8_t rd, int32_t immHi21);
    void emitAdr(uint8_t rd, int32_t imm21);

    // FP
    void emitFmovGprToFpr(uint8_t vd, uint8_t rn);
    void emitFmovFprToGpr(uint8_t rd, uint8_t vn);
    void emitFaddD(uint8_t vd, uint8_t vn, uint8_t vm);
    void emitFsubD(uint8_t vd, uint8_t vn, uint8_t vm);
    void emitFmulD(uint8_t vd, uint8_t vn, uint8_t vm);
    void emitFdivD(uint8_t vd, uint8_t vn, uint8_t vm);
    void emitFnegD(uint8_t vd, uint8_t vn);
    void emitFsqrtD(uint8_t vd, uint8_t vn);
    void emitFcmpD(uint8_t vn, uint8_t vm);
    void emitFrintnD(uint8_t vd, uint8_t vn);
    void emitFrintmD(uint8_t vd, uint8_t vn);
    void emitFrintpD(uint8_t vd, uint8_t vn);
    void emitFabsD(uint8_t vd, uint8_t vn);
    void emitScvtfD(uint8_t vd, uint8_t rn);
    void emitFcvtzsD(uint8_t rd, uint8_t vn);
    void emitFldrd(uint8_t vt, uint8_t rn, uint32_t imm12);
    void emitFstrd(uint8_t vt, uint8_t rn, uint32_t imm12);

    // System
    void emitSvc(uint16_t imm);
    void emitNop();
    void emitWfi();
    void emitYield();
    void emitMsrDaifSet(uint8_t imm4);
    void emitMsrDaifClr(uint8_t imm4);

private:
    ABI abi_{ABI::Linux};
    std::vector<uint8_t> code_;
    std::vector<uint8_t> rodata_;
    std::unordered_map<std::string, int32_t> stringPool_;
    std::unordered_map<std::string, size_t> funcOffsets_;
    std::unordered_map<std::string, uint32_t> funcRVAs_;
    std::vector<CallFixup> funcCalls_;
    std::unordered_map<std::string, uint32_t> globalIndex_;
    std::vector<DataFixup> dataFixups_;
    uint32_t errGlobal_{0};
    uint32_t errFlagGlobal_{0};
    uint32_t errTypeGlobal_{0};
    uint32_t entryOffset_{0};

    int32_t internString(const std::string& s);
    void compileFunction(const ir::Function& fn);
};

} // namespace ulang::codegen::arm64
