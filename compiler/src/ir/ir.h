// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

namespace ulang::ir {

enum class Type {
    Void,
    U8,
    U16,
    U32,
    U64,
    I8,
    I16,
    I32,
    I64,
    F64,
    Ptr
};

std::string_view typeToString(Type t);

struct VReg {
    int id{-1};
    Type type{Type::Void};

    bool operator==(const VReg& o) const noexcept {
        return id == o.id && type == o.type;
    }
    bool operator!=(const VReg& o) const noexcept {
        return !(*this == o);
    }
    std::string toString() const;
};

enum class Op {
    Nop,
    ConstInt,
    ConstFloat,
    ConstBool,
    Copy,
    // Arithmetic
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Pow,
    Shl,
    Shr,
    BitAnd,
    BitOr,
    BitXor,
    BitNot,
    // Negation
    Neg,
    // Bitwise / Logical
    Not,
    // Comparisons
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    // Control flow
    Jmp,
    Branch,
    Call,
    Ret,
    // String & I/O
    ConstStr,
    Print,
    Println,
    ConcatStr,
    IntToStr,
    FloatToStr,
    IntToFloat,
    FloatToInt,
    MathUnary,
    MathBinary,
    // Memory & Objects (Stage 4)
    Alloc,
    Load,
    Store,
    CallPtr,
    // Error handling (Stage 5)
    SetErr,
    GetErr,
    // Bare-Metal & OS Dev (Stage 8)
    CpuCli,
    CpuSti,
    CpuHlt,
    CpuPause,
    CpuIn,
    CpuOut,
    CpuReadCr,
    CpuWriteCr,
    CpuInvlpg,
    CpuRdmsr,
    CpuWrmsr,
    CpuUD2,
    Exit,          // terminate the process with exit code src1
    CpuCpuid,
    CpuLidt,
    CpuIret,
    CpuBarrier,
    CpuSysReg,
    CpuAtomic,
    CpuSyscall,
    CpuLgdt,
    CpuLtr,
    CpuSwapgs,
    CpuSysretq,
    CpuEret,
    CpuRdtsc,
    CpuIsrStub,
    CpuSyscallStub,
    CpuEnterUser,
    RawLoad,
    RawStore,
    LoadGlobal,
    StoreGlobal,
    GlobalAddr,
    SlotAddr,
    FuncAddr,
    ClearErr,
    GetErrValue,
    SetErrType,
    GetErrType,
    // Async operations
    AsyncSpawn,
    AsyncYield,
    AsyncAwait,
    AsyncSleep,
    AsyncWaitAll,
    AsyncTaskDone,
    AsyncCancel,
    AsyncTaskId,
    SimdVecReduce,
    SimdVecDotF64,
    SimdVecMap,
    SimdVecMinMax,
    SimdVecMapScalar,
    SimdIndReduce
};

std::string_view opToString(Op op);

struct Block;

struct Instruction {
    Op op{Op::Nop};
    VReg dst{};
    VReg src1{};
    VReg src2{};
    int64_t intVal{0};
    double floatVal{0.0};
    std::string strVal{};
    Block* target{nullptr};
    Block* elseTgt{nullptr};
    std::string callName{};
    std::vector<VReg> args{};
    bool isSigned{false};

    std::string toString() const;
};

struct Block {
    std::string name;
    std::vector<std::unique_ptr<Instruction>> instructions;
};

struct Function {
    std::string name;
    std::vector<VReg> params;
    Type returnType{Type::Void};
    std::vector<std::unique_ptr<Block>> blocks;
    int nextVRegId{0};
    bool isExtern{false};
    bool isAsync{false};

    bool isInline{false};
    bool isNoInline{false};
    bool isHot{false};
    bool isCold{false};
    std::uint32_t align{0};
    std::string section;
    std::string linkName;

    VReg newVReg(Type t) {
        return VReg{nextVRegId++, t};
    }

    Block* newBlock(const std::string& prefix) {
        auto b = std::make_unique<Block>();
        b->name = prefix + "_" + std::to_string(blocks.size());
        Block* ptr = b.get();
        blocks.push_back(std::move(b));
        return ptr;
    }

    std::string toString() const;
};

struct GlobalVar {
    std::string name;
    uint64_t initValue{0};

    std::uint32_t align{0};
    std::string section{};
    std::string linkName{};
};

struct ExternImport {
    std::string symbolName;
    std::string dllName;
    std::string exportName;
};

struct Program {
    std::vector<std::unique_ptr<Function>> functions;
    Function* entryFn{nullptr};
    // Mutable top-level variables.  Each slot is 8 bytes in the emitted data
    // section; callName on LoadGlobal/StoreGlobal refers to the slot by name.
    std::vector<GlobalVar> globals;
    std::vector<ExternImport> externImports;

    std::string toString() const;
};

enum class OptLevel : std::uint8_t {
    Default = 0,
    High    = 1, // -OH: pass wave 1 (expanded inlining + small constant loop unrolling)
    Max     = 2  // -OM: pass wave 2 (multi-wave inlining + aggressive loop optimizations)
};

enum CpuIsa : std::uint32_t {
    ISA_BASE   = 0,
    ISA_SSE2   = 1u << 0,
    ISA_SSE3   = 1u << 1,
    ISA_SSE4_1 = 1u << 2,
    ISA_SSE4_2 = 1u << 3,
    ISA_AVX2   = 1u << 4,
    ISA_AVX512 = 1u << 5
};

struct OptimizeOptions {
    OptLevel level{OptLevel::Default};
    std::uint32_t cpuIsa{ISA_BASE};
};

void optimize(Program& prog, const OptimizeOptions& opts = {});

} // namespace ulang::ir
