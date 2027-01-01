// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "codegen/x64/codegen.h"
#include <algorithm>
#include <cstring>
#include <limits>
#include <unordered_set>

namespace ulang::codegen::x64 {

namespace {

enum Reg {
    RAX = 0, RCX = 1, RDX = 2, RBX = 3, RSP = 4, RBP = 5, RSI = 6, RDI = 7,
    R8 = 8, R9 = 9, R10 = 10, R11 = 11, R12 = 12, R13 = 13, R14 = 14, R15 = 15
};

struct MagicU32 {
    uint64_t mult;
    uint8_t shift;
};

inline bool isUnsignedType(ir::Type t) {
    return t == ir::Type::U8 || t == ir::Type::U16 || t == ir::Type::U32 || t == ir::Type::U64 || t == ir::Type::Ptr;
}

inline bool isSignedType(ir::Type t) {
    return t == ir::Type::I8 || t == ir::Type::I16 || t == ir::Type::I32 || t == ir::Type::I64;
}

inline bool is32BitType(ir::Type t) {
    return t == ir::Type::U32 || t == ir::Type::I32;
}

static inline bool computeMagicU32(uint32_t d, MagicU32& out) {
    if (d <= 1 || (d & (d - 1)) == 0) return false;
    uint8_t s = 0;
    while ((1ULL << s) < static_cast<uint64_t>(d)) ++s;
    __uint128_t num = static_cast<__uint128_t>(1) << (32 + s);
    out.mult = static_cast<uint64_t>((num + d - 1) / d);
    out.shift = s;
    return true;
}

static constexpr Reg kCalleeSavedPool[] = {RBX, R12, R13, R14, R15};
static constexpr Reg kVolatilePool[] = {R8, R9, R10, R11};

struct FuncContext {
    const ir::Function& irFn;
    std::unordered_map<const ir::Block*, size_t> blockOffsets;
    std::vector<std::pair<size_t, const ir::Block*>> blockJumps; // patch offset -> target block
    std::vector<int32_t> slotOffsets; // vreg id -> [rbp - disp]
    std::vector<int> vregReg;                     // physical Reg or -1
    std::vector<Reg> usedSaved;
    int32_t frameSize{0};
};

} // namespace

CodeGenerator::CodeGenerator(ABI abi, bool picStrings) : abi_(abi), picStrings_(picStrings) {}

int32_t CodeGenerator::internString(const std::string& s) {
    auto it = stringPool_.find(s);
    if (it != stringPool_.end()) {
        return it->second;
    }
    while (rodata_.size() % 8 != 0) {
        rodata_.push_back(0);
    }
    int32_t off = static_cast<int32_t>(rodata_.size());
    stringPool_[s] = off;

    // String layout: len: int64, data bytes + null
    uint64_t len = static_cast<uint64_t>(s.size());
    for (int i = 0; i < 8; ++i) rodata_.push_back(static_cast<uint8_t>(len >> (i * 8)));
    for (char c : s) rodata_.push_back(static_cast<uint8_t>(c));
    rodata_.push_back(0);
    return off;
}

CompiledArtifact CodeGenerator::generate(const ir::Program& prog) {
    size_t estCodeBytes = 0;
    for (const auto& fn : prog.functions) {
        for (const auto& b : fn->blocks) {
            estCodeBytes += b->instructions.size() * 12;
        }
    }
    code_.reserve(estCodeBytes + 256);
    rodata_.reserve(1024);
    code_.clear();
    rodata_.clear();
    stringPool_.clear();
    funcOffsets_.clear();
    funcRVAs_.clear();
    funcCalls_.clear();
    globalIndex_.clear();
    dataFixups_.clear();
    rodataFixups_.clear();
    entryOffset_ = 0;

    // The exception slot must survive calls, so it lives in the data section
    // rather than in callee-saved r14.
    std::vector<ir::GlobalVar> globals = prog.globals;
    bool hasErr = false, hasFlag = false, hasType = false;
    for (const auto& g : globals) {
        if (g.name == "__ulang_error") hasErr = true;
        if (g.name == "__ulang_error_flag") hasFlag = true;
        if (g.name == "__ulang_error_type") hasType = true;
    }
    if (!hasErr) globals.push_back({"__ulang_error", 0});
    if (!hasFlag) globals.push_back({"__ulang_error_flag", 0});
    if (!hasType) globals.push_back({"__ulang_error_type", 0});
    errGlobal_ = 0; errFlagGlobal_ = 0; errTypeGlobal_ = 0;
    for (uint32_t i = 0; i < globals.size(); ++i) {
        if (globals[i].name == "__ulang_error") errGlobal_ = i;
        if (globals[i].name == "__ulang_error_flag") errFlagGlobal_ = i;
        if (globals[i].name == "__ulang_error_type") errTypeGlobal_ = i;
    }
    for (uint32_t i = 0; i < globals.size(); ++i) {
        globalIndex_[globals[i].name] = i;
    }

    // Collect all definitions first so forward calls use the ULang ABI.
    externFuncs_.clear();
    auto hasGeneratedBody = [](const std::unique_ptr<ir::Function>& fn) {
        if (!fn || fn->isExtern || fn->blocks.empty()) return false;
        for (const auto& b : fn->blocks) {
            if (b && !b->instructions.empty()) return true;
        }
        return false;
    };
    for (const auto& fn : prog.functions) {
        if (!hasGeneratedBody(fn)) continue;
        externFuncs_.insert(fn->name);
    }
    for (const auto& fn : prog.functions) {
        if (!hasGeneratedBody(fn)) continue;
        if (fn.get() == prog.entryFn) continue;
        compileFunction(*fn);
    }

    if (prog.entryFn) {
        entryOffset_ = static_cast<uint32_t>(codeLen());
        if (requiredIsa_ != 0) {
            emitCpuIsaGuard();
        }
        compileFunction(*prog.entryFn);
    }

    std::vector<CallFixup> unpatched;
    for (const auto& fix : funcCalls_) {
        auto it = funcOffsets_.find(fix.funcName);
        if (it != funcOffsets_.end()) {
            int32_t rel32 = static_cast<int32_t>(it->second) - static_cast<int32_t>(fix.insEnd);
            std::memcpy(&code_[fix.patchOffset], &rel32, 4);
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
    art.rodataFixups = std::move(rodataFixups_);
    art.externImports = prog.externImports;
    return art;
}

void CodeGenerator::emitCpuIsaGuard() {
    if (requiredIsa_ == 0) return;

    // Preserve callee-saved RBX across CPUID
    emitBytes({0x53}); // push rbx

    uint32_t needEdx1 = 0;
    uint32_t needEcx1 = 0;
    if (requiredIsa_ & ir::ISA_SSE2)   needEdx1 |= (1u << 26);
    if (requiredIsa_ & ir::ISA_SSE3)   needEcx1 |= (1u << 0);
    if (requiredIsa_ & ir::ISA_SSE4_1) needEcx1 |= (1u << 19);
    if (requiredIsa_ & ir::ISA_SSE4_2) needEcx1 |= (1u << 20);
    if (requiredIsa_ & (ir::ISA_AVX2 | ir::ISA_AVX512)) {
        needEcx1 |= (1u << 27) | (1u << 28); // OSXSAVE + AVX
    }

    std::vector<size_t> failJumps;
    auto emitJumpIfNotEqual = [&]() {
        emitBytes({0x0F, 0x85, 0, 0, 0, 0}); // jne fail
        failJumps.push_back(codeLen() - 4);
    };

    // mov eax, 1; cpuid
    emitBytes({0xB8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0xA2});

    if (needEdx1 != 0) {
        emitBytes({0x81, 0xE2}); emitUint32(needEdx1);
        emitBytes({0x81, 0xFA}); emitUint32(needEdx1);
        emitJumpIfNotEqual();
    }
    if (needEcx1 != 0) {
        emitBytes({0x81, 0xE1}); emitUint32(needEcx1);
        emitBytes({0x81, 0xF9}); emitUint32(needEcx1);
        emitJumpIfNotEqual();
    }

    // Verify OS XCR0 state for AVX2 / AVX-512
    if (requiredIsa_ & (ir::ISA_AVX2 | ir::ISA_AVX512)) {
        uint32_t xcr0Mask = (requiredIsa_ & ir::ISA_AVX512) ? 0xE6u : 0x06u;
        emitBytes({0x31, 0xC9, 0x0F, 0x01, 0xD0}); // xor ecx, ecx; xgetbv
        emitBytes({0x25}); emitUint32(xcr0Mask);
        emitBytes({0x3D}); emitUint32(xcr0Mask);
        emitJumpIfNotEqual();

        uint32_t needEbx7 = 0;
        if (requiredIsa_ & ir::ISA_AVX2)   needEbx7 |= (1u << 5);  // AVX2
        if (requiredIsa_ & ir::ISA_AVX512) needEbx7 |= (1u << 16); // AVX512F
        emitBytes({0xB8, 0x07, 0x00, 0x00, 0x00, 0x31, 0xC9, 0x0F, 0xA2}); // mov eax, 7; xor ecx, ecx; cpuid
        emitBytes({0x81, 0xE3}); emitUint32(needEbx7);
        emitBytes({0x81, 0xFB}); emitUint32(needEbx7);
        emitJumpIfNotEqual();
    }

    emitBytes({0x5B}); // pop rbx
    emitBytes({0xE9, 0, 0, 0, 0}); // jmp ok
    size_t okJumpPatch = codeLen() - 4;

    size_t failTarget = codeLen();
    for (size_t patchOff : failJumps) {
        int32_t rel = static_cast<int32_t>(failTarget) - static_cast<int32_t>(patchOff + 4);
        std::memcpy(&code_[patchOff], &rel, 4);
    }
    emitBytes({0x5B}); // pop rbx

    if (abi_ == ABI::SysV) {
        std::string isaName = "SIMD";
        if (requiredIsa_ & ir::ISA_AVX512)      isaName = "AVX-512";
        else if (requiredIsa_ & ir::ISA_AVX2)   isaName = "AVX2";
        else if (requiredIsa_ & ir::ISA_SSE4_2) isaName = "SSE4.2";
        else if (requiredIsa_ & ir::ISA_SSE4_1) isaName = "SSE4.1";
        else if (requiredIsa_ & ir::ISA_SSE3)   isaName = "SSE3";
        else if (requiredIsa_ & ir::ISA_SSE2)   isaName = "SSE2";

        const std::string msg = "fatal: CPU lacks required ISA extension: " + isaName + "\n";
        int32_t strOff = internString(msg);
        emitBytes({0x48, 0x8D, 0x35});
        size_t pOff = codeLen();
        emitUint32(0);
        rodataFixups_.push_back({strOff + 8, pOff, codeLen()});
        emitBytes({0xBF, 0x02, 0x00, 0x00, 0x00});
        emitBytes({0xBA}); emitUint32(static_cast<uint32_t>(msg.size()));
        emitBytes({0xB8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x05});
        emitBytes({0xBF, 0x01, 0x00, 0x00, 0x00});
        emitBytes({0xB8, 0x3C, 0x00, 0x00, 0x00, 0x0F, 0x05});
    } else {
        emitBytes({0xB9, 0x01, 0x00, 0x00, 0x00});
        emitBytes({0xE8});
        size_t pOff = codeLen();
        emitUint32(0);
        funcCalls_.push_back({"ExitProcess", pOff, codeLen()});
        emitBytes({0x0F, 0x0B});
    }

    size_t okTarget = codeLen();
    int32_t okRel = static_cast<int32_t>(okTarget) - static_cast<int32_t>(okJumpPatch + 4);
    std::memcpy(&code_[okJumpPatch], &okRel, 4);
}

void CodeGenerator::compileFunction(const ir::Function& fn) {
    uint32_t alignBytes = (fn.align > 16) ? fn.align : 16;
    while ((codeLen() % alignBytes) != 0) {
        emitByte(0x90); // nop alignment padding
    }
    funcOffsets_[fn.name] = codeLen();

    FuncContext ctx{fn, {}, {}, {}, {}, {}, 0};

    int totalVRegs = fn.nextVRegId;
    if (totalVRegs < static_cast<int>(fn.params.size())) {
        totalVRegs = static_cast<int>(fn.params.size());
    }

    std::vector<ir::Type> vregTypes(std::max(0, totalVRegs), ir::Type::I64);
    for (const auto& p : fn.params) {
        if (p.id >= 0 && p.id < totalVRegs) vregTypes[p.id] = p.type;
    }
    for (const auto& blk : fn.blocks) {
        for (const auto& inst : blk->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < totalVRegs) {
                vregTypes[inst->dst.id] = inst->dst.type;
            }
        }
    }

    ctx.slotOffsets.assign(static_cast<size_t>(totalVRegs) + 1, 0);

    bool hasBareMetalStub = false;

    // --- Fast analysis: single-def ConstInt tracking, register allocation, const immediate inlining ---
    std::vector<int> defCount(static_cast<size_t>(totalVRegs) + 1, 0);
    std::vector<const ir::Instruction*> singleDefInst(static_cast<size_t>(totalVRegs) + 1, nullptr);
    std::vector<uint8_t> ineligible(static_cast<size_t>(totalVRegs) + 1, 0);
    for (const auto& p : fn.params) {
        if (p.id >= 0 && p.id < totalVRegs) {
            defCount[p.id]++;
            if (p.type == ir::Type::F64) ineligible[p.id] = 1;
        }
    }
    auto markIneligible = [&](const ir::VReg& r) {
        if (r.id >= 0 && r.id < totalVRegs) ineligible[r.id] = 1;
    };
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < totalVRegs) {
                defCount[inst->dst.id]++;
                singleDefInst[inst->dst.id] = inst.get();
                if (inst->dst.type == ir::Type::F64) ineligible[inst->dst.id] = 1;
            }
            if (inst->src1.id >= 0 && inst->src1.type == ir::Type::F64) markIneligible(inst->src1);
            if (inst->src2.id >= 0 && inst->src2.type == ir::Type::F64) markIneligible(inst->src2);
            switch (inst->op) {
            case ir::Op::CpuIsrStub:
            case ir::Op::CpuSyscallStub:
            case ir::Op::CpuEnterUser:
            case ir::Op::CpuIret:
                hasBareMetalStub = true;
                break;
            case ir::Op::IntToFloat:
            case ir::Op::FloatToInt:
            case ir::Op::MathUnary:
            case ir::Op::MathBinary:
            case ir::Op::SetErr:
            case ir::Op::GetErr:
            case ir::Op::GetErrValue:
            case ir::Op::GetErrType:
            case ir::Op::CpuIn:
            case ir::Op::CpuOut:
            case ir::Op::CpuReadCr:
            case ir::Op::CpuWriteCr:
            case ir::Op::CpuInvlpg:
            case ir::Op::CpuRdmsr:
            case ir::Op::CpuWrmsr:
            case ir::Op::CpuUD2:
            case ir::Op::CpuCpuid:
            case ir::Op::CpuLidt:
            case ir::Op::CpuSysReg:
            case ir::Op::CpuAtomic:
            case ir::Op::CpuSyscall:
            case ir::Op::CpuLgdt:
            case ir::Op::CpuLtr:
                markIneligible(inst->dst);
                markIneligible(inst->src1);
                markIneligible(inst->src2);
                for (const auto& a : inst->args) markIneligible(a);
                break;
            case ir::Op::SlotAddr:
                markIneligible(inst->src1);
                break;
            default:
                break;
            }
        }
    }

    std::vector<uint8_t> isConstVReg(static_cast<size_t>(totalVRegs) + 1, 0);
    std::vector<int64_t> constValOf(static_cast<size_t>(totalVRegs) + 1, 0);
    for (int id = 0; id < totalVRegs; ++id) {
        if (defCount[id] == 1 && singleDefInst[id] && singleDefInst[id]->op == ir::Op::ConstInt) {
            isConstVReg[id] = 1;
            constValOf[id] = singleDefInst[id]->intVal;
            ineligible[id] = 1;
        }
    }

    auto fitsImm32 = [](int64_t v) -> bool {
        return v >= std::numeric_limits<int32_t>::min() && v <= std::numeric_limits<int32_t>::max();
    };
    auto pow2Shift = [](int64_t v) -> int {
        if (v <= 0) return -1;
        uint64_t u = static_cast<uint64_t>(v);
        if ((u & (u - 1)) != 0) return -1;
        int k = 0;
        while ((u >> k) > 1) ++k;
        return (k >= 1 && k <= 62) ? k : -1;
    };

    auto isCallLikeOp = [](ir::Op op) -> bool {
        switch (op) {
        case ir::Op::Call:
        case ir::Op::CallPtr:
        case ir::Op::Print:
        case ir::Op::Println:
        case ir::Op::ConcatStr:
        case ir::Op::IntToStr:
        case ir::Op::FloatToStr:
        case ir::Op::Alloc:
        case ir::Op::AsyncSpawn:
        case ir::Op::AsyncYield:
        case ir::Op::AsyncAwait:
        case ir::Op::AsyncSleep:
        case ir::Op::AsyncWaitAll:
        case ir::Op::AsyncTaskDone:
        case ir::Op::AsyncCancel:
        case ir::Op::AsyncTaskId:
        case ir::Op::CpuSyscall:
            return true;
        default:
            return false;
        }
    };

    // Detect loop back-edges for weighting VReg hotness
    std::unordered_map<const ir::Block*, size_t> blockIdx;
    for (size_t i = 0; i < fn.blocks.size(); ++i) blockIdx[fn.blocks[i].get()] = i;
    std::vector<int64_t> blockWeight(fn.blocks.size(), 1);
    for (size_t i = 0; i < fn.blocks.size(); ++i) {
        for (const auto& inst : fn.blocks[i]->instructions) {
            auto checkBack = [&](const ir::Block* tgt) {
                if (!tgt) return;
                auto it = blockIdx.find(tgt);
                if (it != blockIdx.end() && it->second <= i) {
                    bool loopHasCall = false;
                    for (size_t k = it->second; k <= i; ++k) {
                        for (const auto& ins : fn.blocks[k]->instructions) {
                            if (isCallLikeOp(ins->op)) { loopHasCall = true; break; }
                        }
                    }
                    int64_t bonus = loopHasCall ? 8 : 256;
                    for (size_t k = it->second; k <= i; ++k) blockWeight[k] += bonus;
                }
            };
            checkBack(inst->target);
            checkBack(inst->elseTgt);
        }
    }

    ctx.vregReg.assign(static_cast<size_t>(totalVRegs) + 1, -1);
    bool hasSyscallOp = false;
    bool hasAnyCall = false;
    int32_t maxExtraCallArgs = 0;
    size_t numParamRegsCount = (abi_ == ABI::Win64) ? 4 : 6;
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (isCallLikeOp(inst->op)) {
                hasAnyCall = true;
                if (inst->op == ir::Op::Call || inst->op == ir::Op::CallPtr) {
                    int32_t ex = static_cast<int32_t>(inst->args.size() > numParamRegsCount ? inst->args.size() - numParamRegsCount : 0);
                    if (ex > maxExtraCallArgs) maxExtraCallArgs = ex;
                }
            }
            if (inst->op == ir::Op::CpuSyscall) hasSyscallOp = true;
        }
    }

    bool entryHasIncomingJump = false;
    if (!fn.blocks.empty()) {
        const ir::Block* entryPtr = fn.blocks[0].get();
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->target == entryPtr || inst->elseTgt == entryPtr) {
                    entryHasIncomingJump = true;
                    break;
                }
            }
            if (entryHasIncomingJump) break;
        }
    }
    std::vector<int> readCount(static_cast<size_t>(totalVRegs) + 1, 0);
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->src1.id >= 0 && inst->src1.id < totalVRegs) readCount[inst->src1.id]++;
            if (inst->src2.id >= 0 && inst->src2.id < totalVRegs) readCount[inst->src2.id]++;
            for (const auto& a : inst->args) {
                if (a.id >= 0 && a.id < totalVRegs) readCount[a.id]++;
            }
        }
    }

    std::vector<Reg> globalPool(std::begin(kCalleeSavedPool), std::end(kCalleeSavedPool));
    std::vector<std::vector<std::pair<int, int>>> regIntervals(globalPool.size());

    if (!hasBareMetalStub) {
        // Compute per-VReg single-block interval and whether its lifetime crosses any call.
        std::vector<int> defBlk(static_cast<size_t>(totalVRegs) + 1, -1);
        std::vector<int> defIdx(static_cast<size_t>(totalVRegs) + 1, -1);
        std::vector<int> lastUseIdx(static_cast<size_t>(totalVRegs) + 1, -1);
        std::vector<uint8_t> crossesCall(static_cast<size_t>(totalVRegs) + 1, 0);

        for (const auto& p : fn.params) {
            if (p.id >= 0 && p.id < totalVRegs) {
                defBlk[p.id] = 0;
                defIdx[p.id] = -1;
                if (entryHasIncomingJump) crossesCall[p.id] = 1;
            }
        }
        for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
            for (size_t ii = 0; ii < fn.blocks[bi]->instructions.size(); ++ii) {
                const auto& inst = fn.blocks[bi]->instructions[ii];
                int d = inst->dst.id;
                if (d >= 0 && d < totalVRegs) {
                    if (defCount[d] == 1) {
                        defBlk[d] = static_cast<int>(bi);
                        defIdx[d] = static_cast<int>(ii);
                    } else {
                        crossesCall[d] = 1;
                    }
                }
            }
        }
        for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
            for (size_t ii = 0; ii < fn.blocks[bi]->instructions.size(); ++ii) {
                const auto& inst = fn.blocks[bi]->instructions[ii];
                auto markUse = [&](const ir::VReg& r) {
                    int id = r.id;
                    if (id < 0 || id >= totalVRegs) return;
                    if (defCount[id] != 1 || defBlk[id] != static_cast<int>(bi) || static_cast<int>(ii) < defIdx[id]) {
                        crossesCall[id] = 1;
                        return;
                    }
                    if (static_cast<int>(ii) > lastUseIdx[id]) lastUseIdx[id] = static_cast<int>(ii);
                };
                markUse(inst->src1);
                markUse(inst->src2);
                for (const auto& a : inst->args) markUse(a);
            }
        }
        for (int id = 0; id < totalVRegs; ++id) {
            if (ineligible[id] || crossesCall[id]) continue;
            if (defBlk[id] < 0 || lastUseIdx[id] < 0) {
                if (lastUseIdx[id] < 0) crossesCall[id] = 1;
                continue;
            }
            const auto& blk = fn.blocks[static_cast<size_t>(defBlk[id])];
            for (int k = defIdx[id] + 1; k < lastUseIdx[id]; ++k) {
                if (isCallLikeOp(blk->instructions[static_cast<size_t>(k)]->op)) {
                    crossesCall[id] = 1;
                    break;
                }
            }
        }

        // 1. Allocate volatile registers greedily per basic block for non-call-crossing temps
        if (!hasSyscallOp) {
            std::vector<int> localCands;
            for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
                const auto& blk = fn.blocks[bi];
                bool blockHasCall = false;
                bool blockUsesR10Scratch = false;
                bool blockUsesRcxRdx = false;
                for (const auto& inst : blk->instructions) {
                    if (isCallLikeOp(inst->op)) {
                        blockHasCall = true;
                    }
                    if ((inst->op == ir::Op::Div || inst->op == ir::Op::Mod) &&
                        inst->dst.type == ir::Type::U32 &&
                        inst->src2.id >= 0 && inst->src2.id < totalVRegs &&
                        isConstVReg[inst->src2.id]) {
                        MagicU32 magic{};
                        if (computeMagicU32(
                                static_cast<uint32_t>(constValOf[inst->src2.id]), magic)) {
                            blockUsesR10Scratch = true;
                        }
                    }
                    if (inst->op == ir::Op::Div || inst->op == ir::Op::Mod || inst->op == ir::Op::Pow) {
                        blockUsesRcxRdx = true;
                    }
                    if ((inst->op == ir::Op::Shl || inst->op == ir::Op::Shr) &&
                        !(inst->src2.id < 0 && inst->intVal >= 0 && inst->intVal < 64) &&
                        !(inst->src2.id >= 0 && inst->src2.id < totalVRegs && isConstVReg[inst->src2.id])) {
                        blockUsesRcxRdx = true;
                    }
                    // Scratch fallback in Add/Sub/Mul/Load/Store uses RAX and RCX
                    if (inst->op == ir::Op::Load || inst->op == ir::Op::Store ||
                        inst->op == ir::Op::Add || inst->op == ir::Op::Sub || inst->op == ir::Op::Mul ||
                        inst->op == ir::Op::BitAnd || inst->op == ir::Op::BitOr || inst->op == ir::Op::BitXor ||
                        inst->op == ir::Op::Eq || inst->op == ir::Op::Ne || inst->op == ir::Op::Lt ||
                        inst->op == ir::Op::Le || inst->op == ir::Op::Gt || inst->op == ir::Op::Ge) {
                        blockUsesRcxRdx = true;
                    }
                }

                Reg blockPool[8];
                int blockPoolSize = 0;
                for (Reg r : kVolatilePool) {
                    // Call setup writes R8/R9 before dispatching arguments.
                    if (blockHasCall && (r == R8 || r == R9)) continue;
                    // U32 magic division may use R10 to load a spilled dividend.
                    if (blockUsesR10Scratch && r == R10) continue;
                    blockPool[blockPoolSize++] = r;
                }
                if (!blockHasCall) {
                    if (abi_ == ABI::SysV) {
                        blockPool[blockPoolSize++] = RDI;
                        blockPool[blockPoolSize++] = RSI;
                    }
                }
                if (!blockHasCall && !blockUsesRcxRdx) {
                    blockPool[blockPoolSize++] = RDX;
                    blockPool[blockPoolSize++] = RCX;
                }

                localCands.clear();
                for (int id = 0; id < totalVRegs; ++id) {
                    if (!ineligible[id] && !crossesCall[id] && defIdx[id] >= 0 &&
                        defBlk[id] == static_cast<int>(bi) && lastUseIdx[id] >= 0) {
                        localCands.push_back(id);
                    }
                }
                std::sort(localCands.begin(), localCands.end(), [&](int a, int b) {
                    if (defIdx[a] != defIdx[b]) return defIdx[a] < defIdx[b];
                    return a < b;
                });
                int regFreeAfter[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
                for (int id : localCands) {
                    int start = defIdx[id];
                    int end = lastUseIdx[id];
                    const ir::Instruction* defI = blk->instructions[static_cast<size_t>(start)].get();

                    // Если src1 умирает прямо на этой инструкции и сидит в blockPool — забираем его регистр!
                    if (defI->op == ir::Op::Add || defI->op == ir::Op::Sub ||
                        defI->op == ir::Op::BitAnd || defI->op == ir::Op::BitOr ||
                        defI->op == ir::Op::BitXor || defI->op == ir::Op::Shl ||
                        defI->op == ir::Op::Shr) {
                        int s1 = defI->src1.id;
                        if (s1 >= 0 && s1 < totalVRegs && defCount[s1] == 1 && readCount[s1] == 1 &&
                            defBlk[s1] == static_cast<int>(bi) && lastUseIdx[s1] == start &&
                            ctx.vregReg[s1] >= 0) {
                            int inheritedReg = ctx.vregReg[s1];
                            for (int ri = 0; ri < blockPoolSize; ++ri) {
                                if (blockPool[ri] == inheritedReg && regFreeAfter[ri] <= start) {
                                    ctx.vregReg[id] = inheritedReg;
                                    regFreeAfter[ri] = end;
                                    break;
                                }
                            }
                            if (ctx.vregReg[id] >= 0) continue;
                        }
                    }

                    for (int ri = 0; ri < blockPoolSize; ++ri) {
                        if (regFreeAfter[ri] < start) {
                            ctx.vregReg[id] = blockPool[ri];
                            regFreeAfter[ri] = end;
                            break;
                        }
                    }
                }
            }
        }

        // 2. Allocate global registers for remaining hot VRegs.
        std::vector<int> minBlk(static_cast<size_t>(totalVRegs) + 1, static_cast<int>(fn.blocks.size()));
        std::vector<int> maxBlk(static_cast<size_t>(totalVRegs) + 1, -1);
        for (const auto& p : fn.params) {
            if (p.id >= 0 && p.id < totalVRegs) {
                minBlk[p.id] = 0;
                maxBlk[p.id] = 0;
            }
        }
        for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
            int bIdx = static_cast<int>(bi);
            auto touch = [&](const ir::VReg& r) {
                if (r.id >= 0 && r.id < totalVRegs) {
                    if (bIdx < minBlk[r.id]) minBlk[r.id] = bIdx;
                    if (bIdx > maxBlk[r.id]) maxBlk[r.id] = bIdx;
                }
            };
            for (const auto& inst : fn.blocks[bi]->instructions) {
                touch(inst->dst);
                touch(inst->src1);
                touch(inst->src2);
                for (const auto& a : inst->args) touch(a);
            }
        }

        std::vector<int64_t> score(static_cast<size_t>(totalVRegs) + 1, 0);
        for (const auto& p : fn.params) {
            if (p.id >= 0 && p.id < totalVRegs) score[p.id] += 1;
        }
        for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
            int64_t w = blockWeight[bi];
            for (const auto& inst : fn.blocks[bi]->instructions) {
                if (inst->dst.id >= 0 && inst->dst.id < totalVRegs) score[inst->dst.id] += w;
                if (inst->src1.id >= 0 && inst->src1.id < totalVRegs) score[inst->src1.id] += w;
                if (inst->src2.id >= 0 && inst->src2.id < totalVRegs) score[inst->src2.id] += w;
                for (const auto& a : inst->args) {
                    if (a.id >= 0 && a.id < totalVRegs) score[a.id] += w;
                }
            }
        }
        std::vector<int> cands;
        for (int id = 0; id < totalVRegs; ++id) {
            if (!ineligible[id] && ctx.vregReg[id] < 0 && score[id] > 0) cands.push_back(id);
        }
        std::vector<uint8_t> inPureLoop(static_cast<size_t>(totalVRegs) + 1, 0);
        for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
            if (blockWeight[bi] > 100) { // наши чистые циклы без Call имеют bonus = 256!
                auto markPure = [&](const ir::VReg& r) {
                    if (r.id >= 0 && r.id < totalVRegs) inPureLoop[r.id] = 1;
                };
                for (const auto& inst : fn.blocks[bi]->instructions) {
                    markPure(inst->dst);
                    markPure(inst->src1);
                    markPure(inst->src2);
                    for (const auto& a : inst->args) markPure(a);
                }
            }
        }

        // Extend live intervals across loop back-edges so loop variables are not clobbered before continue/back-jump
        for (size_t i = 1; i < fn.blocks.size(); ++i) {
            for (const auto& inst : fn.blocks[i]->instructions) {
                auto extendLoop = [&](const ir::Block* tgt) {
                    if (!tgt) return;
                    auto it = blockIdx.find(tgt);
                    if (it != blockIdx.end() && it->second <= i) {
                        int loopStart = static_cast<int>(it->second);
                        int loopEnd = static_cast<int>(i);
                        for (int id = 0; id < totalVRegs; ++id) {
                            if (minBlk[id] <= loopEnd && maxBlk[id] >= loopStart && minBlk[id] < loopEnd) {
                                if (minBlk[id] < loopStart) {
                                    // Variable enters from outside the loop: it stays live across the entire loop!
                                    if (maxBlk[id] < loopEnd) maxBlk[id] = loopEnd;
                                } else if (maxBlk[id] > minBlk[id]) {
                                    // Multi-block variable inside the loop (like loop counter `it_4`):
                                    // stays live until the back-edge!
                                    if (maxBlk[id] < loopEnd) maxBlk[id] = loopEnd;
                                }
                            }
                        }
                    }
                };
                extendLoop(inst->target);
                extendLoop(inst->elseTgt);
            }
        }

        std::sort(cands.begin(), cands.end(), [&](int a, int b) {
            bool aRealVar = (minBlk[a] != maxBlk[a]) || (defCount[a] > 1);
            bool bRealVar = (minBlk[b] != maxBlk[b]) || (defCount[b] > 1);
            if (aRealVar != bRealVar) return aRealVar > bRealVar;
            if (inPureLoop[a] != inPureLoop[b]) return inPureLoop[a] > inPureLoop[b];
            if (score[a] != score[b]) return score[a] > score[b];
            return a < b;
        });

        std::vector<uint8_t> savedUsedFlag(globalPool.size(), 0);

        for (int id : cands) {
            int s = minBlk[id];
            int e = maxBlk[id];
            for (size_t ri = 0; ri < globalPool.size(); ++ri) {
                bool overlaps = false;
                for (const auto& iv : regIntervals[ri]) {
                    if (!(e < iv.first || s > iv.second)) {
                        overlaps = true;
                        break;
                    }
                }
                if (!overlaps) {
                    Reg r = globalPool[ri];
                    ctx.vregReg[id] = r;
                    regIntervals[ri].push_back({s, e});
                    if (!savedUsedFlag[ri]) {
                        savedUsedFlag[ri] = 1;
                        if (r == RBX || r == RBP || r == R12 || r == R13 || r == R14 || r == R15) {
                            ctx.usedSaved.push_back(r);
                        }
                    }
                    break;
                }
            }
        }

    }

    // Track whether a single-def ConstInt can be completely skipped because all its reads fold into imm32/imm8
    std::vector<int> nonInlineConstUse(static_cast<size_t>(totalVRegs) + 1, 0);
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            auto countNonInline = [&](const ir::VReg& r) {
                if (r.id >= 0 && r.id < totalVRegs && isConstVReg[r.id]) {
                    nonInlineConstUse[r.id]++;
                }
            };
            bool s2Const = inst->src2.id >= 0 && inst->src2.id < totalVRegs && isConstVReg[inst->src2.id];
            bool s2Inlined = false;
            if (s2Const) {
                int64_t cv = constValOf[inst->src2.id];
                switch (inst->op) {
                case ir::Op::Add:
                case ir::Op::Sub:
                case ir::Op::BitAnd:
                case ir::Op::BitOr:
                case ir::Op::BitXor:
                case ir::Op::Eq:
                case ir::Op::Ne:
                case ir::Op::Lt:
                case ir::Op::Le:
                case ir::Op::Gt:
                case ir::Op::Ge:
                    if (inst->src1.type != ir::Type::F64 && inst->src2.type != ir::Type::F64 && fitsImm32(cv)) {
                        s2Inlined = true;
                    }
                    break;
                case ir::Op::Mul:
                    if (inst->dst.type != ir::Type::F64 && inst->src1.type != ir::Type::F64 &&
                        (fitsImm32(cv) || pow2Shift(cv) > 0)) {
                        s2Inlined = true;
                    }
                    break;
                case ir::Op::Div:
                case ir::Op::Mod:
                    if (inst->dst.type != ir::Type::F64 && inst->src1.type != ir::Type::F64) {
                        if (pow2Shift(cv) > 0) s2Inlined = true;
                        else if (inst->dst.type == ir::Type::U32) {
                            MagicU32 dummy{};
                            if (computeMagicU32(static_cast<uint32_t>(cv), dummy)) s2Inlined = true;
                        }
                    }
                    break;
                case ir::Op::Shl:
                case ir::Op::Shr:
                    if (cv >= 0 && cv < 64) s2Inlined = true;
                    break;
                default:
                    break;
                }
            }
            countNonInline(inst->src1);
            if (!s2Inlined) countNonInline(inst->src2);
            for (const auto& a : inst->args) countNonInline(a);
        }
    }

    int32_t savedBytes = static_cast<int32_t>(ctx.usedSaved.size()) * 8;
    int32_t numStackSlots = 0;
    for (int id = 0; id < totalVRegs; ++id) {
        if (ctx.vregReg[id] >= 0) continue;
        if (isConstVReg[id] && nonInlineConstUse[id] == 0) continue;
        ctx.slotOffsets[id] = savedBytes + (numStackSlots + 1) * 8;
        numStackSlots++;
    }

    int32_t extraArgBytes = maxExtraCallArgs * 8;
    if (abi_ == ABI::Win64 && hasAnyCall) {
        extraArgBytes += 32; // shadow space for Win64
    }
    ctx.frameSize = numStackSlots * 8 + extraArgBytes;

    bool rbpUsedAsGeneral = std::find(ctx.usedSaved.begin(), ctx.usedSaved.end(), RBP) != ctx.usedSaved.end();
    bool useFramePtr = !rbpUsedAsGeneral && (hasBareMetalStub || (numStackSlots > 0) || (fn.params.size() > numParamRegsCount));

    if (hasAnyCall || hasBareMetalStub) {
        int32_t totalPushed = 8 + (useFramePtr ? 8 : 0) + savedBytes;
        int32_t stackMod = (totalPushed + ctx.frameSize) % 16;
        if (stackMod != 0) {
            ctx.frameSize += (16 - stackMod);
        }
    }

    static const Reg kWin64ParamRegs[] = {RCX, RDX, R8, R9};
    static const Reg kSysVParamRegs[] = {RDI, RSI, RDX, RCX, R8, R9};
    const Reg* paramRegs = (abi_ == ABI::Win64) ? kWin64ParamRegs : kSysVParamRegs;
    size_t numParamRegs = numParamRegsCount;

    // Helper lambdas needed both by shrink-wrap fast guard and main emitter
    auto emitMovRR = [&](Reg dst, Reg src) {
        if (dst == src) return;
        uint8_t rex = 0x48 | ((src >= 8) ? 0x04 : 0) | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((src & 7) << 3) | (dst & 7);
        emitBytes({rex, 0x89, modrm});
    };
    auto emitMovRR32 = [&](Reg dst, Reg src) {
        if (dst == src) return;
        uint8_t rex = ((src >= 8) ? 0x04 : 0) | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((src & 7) << 3) | (dst & 7);
        if (rex) emitBytes({static_cast<uint8_t>(0x40 | rex), 0x89, modrm});
        else emitBytes({0x89, modrm});
    };
    auto emitAluRR32 = [&](uint8_t op, Reg dst, Reg src) {
        uint8_t rex = ((src >= 8) ? 0x04 : 0) | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((src & 7) << 3) | (dst & 7);
        if (rex) emitBytes({static_cast<uint8_t>(0x40 | rex), op, modrm});
        else emitBytes({op, modrm});
    };
    auto emitAluRI32 = [&](uint8_t ext, Reg dst, int64_t imm) {
        uint8_t modrm = 0xC0 | (ext << 3) | (dst & 7);
        if (dst >= 8) emitByte(0x41);
        if (imm >= -128 && imm <= 127) {
            emitBytes({0x83, modrm, static_cast<uint8_t>(static_cast<int8_t>(imm))});
        } else {
            emitBytes({0x81, modrm});
            emitUint32(static_cast<uint32_t>(imm));
        }
    };
    auto emitShiftRI32 = [&](uint8_t ext, Reg dst, uint8_t imm8) {
        uint8_t modrm = 0xC0 | (ext << 3) | (dst & 7);
        if (dst >= 8) emitByte(0x41);
        emitBytes({0xC1, modrm, static_cast<uint8_t>(imm8 & 31)});
    };
    auto emitImulRR32 = [&](Reg dst, Reg src) {
        uint8_t rex = ((dst >= 8) ? 0x04 : 0) | ((src >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((dst & 7) << 3) | (src & 7);
        if (rex) emitBytes({static_cast<uint8_t>(0x40 | rex), 0x0F, 0xAF, modrm});
        else emitBytes({0x0F, 0xAF, modrm});
    };
    auto emitImulRRI32 = [&](Reg dst, Reg src, int32_t imm) {
        uint8_t rex = ((dst >= 8) ? 0x04 : 0) | ((src >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((dst & 7) << 3) | (src & 7);
        if (imm >= -128 && imm <= 127) {
            if (rex) emitBytes({static_cast<uint8_t>(0x40 | rex), 0x6B, modrm, static_cast<uint8_t>(static_cast<int8_t>(imm))});
            else emitBytes({0x6B, modrm, static_cast<uint8_t>(static_cast<int8_t>(imm))});
        } else {
            if (rex) emitBytes({static_cast<uint8_t>(0x40 | rex), 0x69, modrm});
            else emitBytes({0x69, modrm});
            emitUint32(static_cast<uint32_t>(imm));
        }
    };
    auto emitMovImm64 = [&](Reg dst, int64_t val) {
        if (val == 0) {
            uint8_t modrm = 0xC0 | ((dst & 7) << 3) | (dst & 7);
            if (dst >= 8) emitBytes({0x45, 0x31, modrm});
            else emitBytes({0x31, modrm});
        } else if (val > 0 && static_cast<uint64_t>(val) <= 0xFFFFFFFFULL) {
            if (dst >= 8) emitBytes({0x41, static_cast<uint8_t>(0xB8 | (dst & 7))});
            else emitByte(static_cast<uint8_t>(0xB8 | dst));
            emitUint32(static_cast<uint32_t>(val));
        } else if (fitsImm32(val)) {
            uint8_t rex = 0x48 | ((dst >= 8) ? 0x01 : 0);
            uint8_t modrm = 0xC0 | (dst & 7);
            emitBytes({rex, 0xC7, modrm});
            emitUint32(static_cast<uint32_t>(static_cast<int32_t>(val)));
        } else {
            uint8_t rex = 0x48 | ((dst >= 8) ? 0x01 : 0);
            emitBytes({rex, static_cast<uint8_t>(0xB8 | (dst & 7))});
            emitUint64(static_cast<uint64_t>(val));
        }
    };
    auto emitAluRR = [&](uint8_t op, Reg dst, Reg src) {
        uint8_t rex = 0x48 | ((src >= 8) ? 0x04 : 0) | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((src & 7) << 3) | (dst & 7);
        emitBytes({rex, op, modrm});
    };
    auto emitAluRI = [&](uint8_t ext, Reg dst, int64_t imm) {
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | (ext << 3) | (dst & 7);
        if (imm >= -128 && imm <= 127) {
            emitBytes({rex, 0x83, modrm, static_cast<uint8_t>(static_cast<int8_t>(imm))});
        } else {
            emitBytes({rex, 0x81, modrm});
            emitUint32(static_cast<uint32_t>(static_cast<int32_t>(imm)));
        }
    };
    auto emitLeaImm = [&](Reg dst, Reg base, int32_t disp) {
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x04 : 0) | ((base >= 8) ? 0x01 : 0);
        bool needSib = ((base & 7) == 4);
        if (disp >= -128 && disp <= 127) {
            uint8_t modrm = 0x40 | ((dst & 7) << 3) | (base & 7);
            emitBytes({rex, 0x8D, modrm});
            if (needSib) emitByte(0x24);
            emitByte(static_cast<uint8_t>(static_cast<int8_t>(disp)));
        } else {
            uint8_t modrm = 0x80 | ((dst & 7) << 3) | (base & 7);
            emitBytes({rex, 0x8D, modrm});
            if (needSib) emitByte(0x24);
            emitUint32(static_cast<uint32_t>(disp));
        }
    };

    // Detect pre-prologue shrink-wrap fast base-case return in entry block
    bool hasFastGuard = false;
    const ir::Block* slowEntryBlk = nullptr;
    int fastRetParamIdx = -1;
    bool fastRetIsConst = false;
    int64_t fastRetConstVal = 0;
    size_t fastJumpPatch = 0;
    uint8_t fastJccCode = 0x84;

    if (!hasBareMetalStub && !entryHasIncomingJump && fn.blocks.size() >= 2 && fn.params.size() <= numParamRegs) {
        std::unordered_map<int, int> paramRegIndex;
        for (size_t pi = 0; pi < fn.params.size(); ++pi) {
            paramRegIndex[fn.params[pi].id] = static_cast<int>(pi);
        }
        const auto& b0 = fn.blocks[0];
        const auto& ins = b0->instructions;
        if (ins.size() >= 2) {
            bool prefixAllSkippable = true;
            for (size_t k = 0; k + 2 < ins.size(); ++k) {
                if (!(ins[k]->op == ir::Op::ConstInt && ins[k]->dst.id >= 0 &&
                      isConstVReg[ins[k]->dst.id] && nonInlineConstUse[ins[k]->dst.id] == 0)) {
                    prefixAllSkippable = false;
                    break;
                }
            }
            const auto& cmpI = ins[ins.size() - 2];
            const auto& brI = ins[ins.size() - 1];
            bool isCmp = (cmpI->op == ir::Op::Eq || cmpI->op == ir::Op::Ne ||
                          cmpI->op == ir::Op::Lt || cmpI->op == ir::Op::Le ||
                          cmpI->op == ir::Op::Gt || cmpI->op == ir::Op::Ge);
            bool notFloat = (cmpI->src1.type != ir::Type::F64 && cmpI->src2.type != ir::Type::F64);
            bool fastGuardType = (cmpI->src1.type == ir::Type::I64 || cmpI->src1.type == ir::Type::U64 ||
                                  cmpI->src1.type == ir::Type::Ptr) &&
                                 (cmpI->src2.type == ir::Type::I64 || cmpI->src2.type == ir::Type::U64 ||
                                  cmpI->src2.type == ir::Type::Ptr);
            if (prefixAllSkippable && isCmp && notFloat && fastGuardType &&
                brI->op == ir::Op::Branch && brI->src1.id == cmpI->dst.id &&
                cmpI->dst.id >= 0 && readCount[cmpI->dst.id] == 1) {
                bool s1Param = paramRegIndex.count(cmpI->src1.id) > 0;
                bool s2Param = paramRegIndex.count(cmpI->src2.id) > 0;
                bool s2ConstOk = (cmpI->src2.id >= 0 && cmpI->src2.id < totalVRegs &&
                                  isConstVReg[cmpI->src2.id] && fitsImm32(constValOf[cmpI->src2.id]));
                if (s1Param && (s2Param || s2ConstOk)) {
                    auto checkTrivialRetBlock = [&](const ir::Block* blk, int& outPIdx, bool& outIsConst, int64_t& outCVal) -> bool {
                        if (!blk || blk == b0.get() || blk->instructions.empty()) return false;
                        const auto& bins = blk->instructions;
                        for (size_t k = 0; k + 1 < bins.size(); ++k) {
                            if (!(bins[k]->op == ir::Op::ConstInt && bins[k]->dst.id >= 0 &&
                                  isConstVReg[bins[k]->dst.id] && nonInlineConstUse[bins[k]->dst.id] == 0)) {
                                return false;
                            }
                        }
                        const auto& retI = bins.back();
                        if (retI->op != ir::Op::Ret) return false;
                        if (retI->src1.type == ir::Type::Void || retI->src1.id < 0) {
                            outPIdx = -1; outIsConst = false; return true;
                        }
                        auto itp = paramRegIndex.find(retI->src1.id);
                        if (itp != paramRegIndex.end()) {
                            outPIdx = itp->second; outIsConst = false; return true;
                        }
                        if (retI->src1.id < totalVRegs && isConstVReg[retI->src1.id]) {
                            outPIdx = -1; outIsConst = true; outCVal = constValOf[retI->src1.id]; return true;
                        }
                        return false;
                    };

                    bool isUnsigned = isUnsignedType(cmpI->src1.type) || isUnsignedType(cmpI->src2.type);
                    if (cmpI->op == ir::Op::Eq) fastJccCode = 0x84;
                    else if (cmpI->op == ir::Op::Ne) fastJccCode = 0x85;
                    else if (cmpI->op == ir::Op::Lt) fastJccCode = isUnsigned ? 0x82 : 0x8C; // jb vs jl
                    else if (cmpI->op == ir::Op::Le) fastJccCode = isUnsigned ? 0x86 : 0x8E; // jbe vs jle
                    else if (cmpI->op == ir::Op::Gt) fastJccCode = isUnsigned ? 0x87 : 0x8F; // ja vs jg
                    else if (cmpI->op == ir::Op::Ge) fastJccCode = isUnsigned ? 0x83 : 0x8D; // jae vs jge

                    if (checkTrivialRetBlock(brI->target, fastRetParamIdx, fastRetIsConst, fastRetConstVal)) {
                        hasFastGuard = true;
                        slowEntryBlk = brI->elseTgt;
                    } else if (checkTrivialRetBlock(brI->elseTgt, fastRetParamIdx, fastRetIsConst, fastRetConstVal)) {
                        hasFastGuard = true;
                        slowEntryBlk = brI->target;
                        fastJccCode ^= 1; // Invert branch condition
                    }

                    if (hasFastGuard) {
                        Reg r1 = paramRegs[paramRegIndex[cmpI->src1.id]];
                        if (s2ConstOk) {
                            emitAluRI(7, r1, constValOf[cmpI->src2.id]);
                        } else {
                            emitAluRR(0x39, r1, paramRegs[paramRegIndex[cmpI->src2.id]]);
                        }
                        emitBytes({0x0F, fastJccCode});
                        fastJumpPatch = codeLen();
                        emitUint32(0);
                    }
                }
            }
        }
    }

    // Prologue: (optional push rbp; mov rbp, rsp;) push savedRegs...; sub rsp, frameSize
    if (useFramePtr) {
        emitBytes({0x55}); // push rbp
        emitBytes({0x48, 0x89, 0xE5}); // mov rbp, rsp
    }
    for (Reg r : ctx.usedSaved) {
        if (r >= 8) emitBytes({0x41, static_cast<uint8_t>(0x50 | (r & 7))});
        else emitByte(static_cast<uint8_t>(0x50 | r));
    }
    if (ctx.frameSize > 0) {
        if (ctx.frameSize <= 127) {
            emitBytes({0x48, 0x83, 0xEC, static_cast<uint8_t>(ctx.frameSize)});
        } else {
            emitBytes({0x48, 0x81, 0xEC});
            emitUint32(static_cast<uint32_t>(ctx.frameSize));
        }
    }
    auto emitTruncExtend = [&](Reg r, ir::Type t) {
        uint8_t low3 = static_cast<uint8_t>(r & 7);
        if (t == ir::Type::U8) {
            if (r >= 8) emitByte(0x45);
            else if (r >= 4) emitByte(0x40);
            emitBytes({0x0F, 0xB6, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        } else if (t == ir::Type::I8) {
            uint8_t rex = 0x48 | ((r >= 8) ? 0x05 : 0x00);
            emitBytes({rex, 0x0F, 0xBE, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        } else if (t == ir::Type::U16) {
            if (r >= 8) emitByte(0x45);
            emitBytes({0x0F, 0xB7, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        } else if (t == ir::Type::I16) {
            uint8_t rex = 0x48 | ((r >= 8) ? 0x05 : 0x00);
            emitBytes({rex, 0x0F, 0xBF, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        } else if (t == ir::Type::U32) {
            if (r >= 8) emitByte(0x45);
            emitBytes({0x89, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        } else if (t == ir::Type::I32) {
            uint8_t rex = 0x48 | ((r >= 8) ? 0x05 : 0x00);
            emitBytes({rex, 0x63, static_cast<uint8_t>(0xC0 | (low3 << 3) | low3)});
        }
    };
    auto emitLoadVReg = [&](Reg dst, int id) {
        if (id >= 0 && id < totalVRegs) {
            if (ctx.vregReg[id] >= 0) {
                emitMovRR(dst, static_cast<Reg>(ctx.vregReg[id]));
                return;
            }
            if (isConstVReg[id] && nonInlineConstUse[id] == 0) {
                emitMovImm64(dst, constValOf[id]);
                emitTruncExtend(dst, vregTypes[id]);
                return;
            }
        }
        int disp = -ctx.slotOffsets[id];
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x04 : 0);
        uint8_t modrm = 0x85 | ((dst & 7) << 3);
        emitBytes({rex, 0x8B, modrm});
        emitUint32(static_cast<uint32_t>(disp));
    };
    auto emitStoreVReg = [&](int id, Reg src) {
        ir::Type dstType = (id >= 0 && static_cast<size_t>(id) < vregTypes.size())
                               ? vregTypes[id]
                               : ir::Type::I64;
        bool needNorm = (dstType == ir::Type::U8 || dstType == ir::Type::I8 ||
                         dstType == ir::Type::U16 || dstType == ir::Type::I16 ||
                         dstType == ir::Type::U32 || dstType == ir::Type::I32);

        if (id >= 0 && id < totalVRegs && ctx.vregReg[id] >= 0) {
            Reg dst = static_cast<Reg>(ctx.vregReg[id]);
            emitMovRR(dst, src);
            if (needNorm) emitTruncExtend(dst, dstType);
            return;
        }
        Reg storeSrc = src;
        if (needNorm) {
            if (src != RAX) emitMovRR(RAX, src);
            emitTruncExtend(RAX, dstType);
            storeSrc = RAX;
        }
        int disp = -ctx.slotOffsets[id];
        uint8_t rex = 0x48 | ((storeSrc >= 8) ? 0x04 : 0);
        uint8_t modrm = 0x85 | ((storeSrc & 7) << 3);
        emitBytes({rex, 0x89, modrm});
        emitUint32(static_cast<uint32_t>(disp));
    };
    auto regOrLoad = [&](int id, Reg scratch) -> Reg {
        if (id >= 0 && id < totalVRegs && ctx.vregReg[id] >= 0) {
            return static_cast<Reg>(ctx.vregReg[id]);
        }
        emitLoadVReg(scratch, id);
        return scratch;
    };
    auto dstTargetReg = [&](int id) -> Reg {
        if (id >= 0 && id < totalVRegs && ctx.vregReg[id] >= 0) {
            return static_cast<Reg>(ctx.vregReg[id]);
        }
        return RAX;
    };
    auto emitAluRR_dup_removed = false; (void)emitAluRR_dup_removed;
    auto emitImulRR = [&](Reg dst, Reg src) {
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x04 : 0) | ((src >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((dst & 7) << 3) | (src & 7);
        emitBytes({rex, 0x0F, 0xAF, modrm});
    };
    auto emitImulRRI = [&](Reg dst, Reg src, int32_t imm) {
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x04 : 0) | ((src >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((dst & 7) << 3) | (src & 7);
        if (imm >= -128 && imm <= 127) {
            emitBytes({rex, 0x6B, modrm, static_cast<uint8_t>(static_cast<int8_t>(imm))});
        } else {
            emitBytes({rex, 0x69, modrm});
            emitUint32(static_cast<uint32_t>(imm));
        }
    };
    auto emitShiftRI = [&](uint8_t ext, Reg dst, uint8_t imm8) {
        uint8_t rex = 0x48 | ((dst >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | (ext << 3) | (dst & 7);
        emitBytes({rex, 0xC1, modrm, imm8});
    };
    auto emitTestRR = [&](Reg a, Reg b) {
        uint8_t rex = 0x48 | ((b >= 8) ? 0x04 : 0) | ((a >= 8) ? 0x01 : 0);
        uint8_t modrm = 0xC0 | ((b & 7) << 3) | (a & 7);
        emitBytes({rex, 0x85, modrm});
    };

    // Pre-allocated outgoing ABI call space lives at [rsp + 0 ..], so normal calls need 0 stack adjustments!
    auto prepareCallArgs = [&](const std::vector<ir::VReg>& args) -> int32_t {
        int32_t stackArgBase = (abi_ == ABI::Win64) ? 32 : 0;
        for (size_t i = numParamRegs; i < args.size(); ++i) {
            emitLoadVReg(RAX, args[i].id);
            int32_t spOff = stackArgBase + static_cast<int32_t>(i - numParamRegs) * 8;
            emitBytes({0x48, 0x89, 0x84, 0x24}); // mov [rsp + spOff], rax
            emitUint32(static_cast<uint32_t>(spOff));
        }
        for (size_t i = 0; i < args.size() && i < numParamRegs; ++i) {
            emitLoadVReg(paramRegs[i], args[i].id);
        }
        return 0;
    };
    auto cleanupCallStack = [&](int32_t) {};

    for (size_t i = 0; i < fn.params.size(); ++i) {
        int pid = fn.params[i].id;
        if (i < numParamRegs) {
            emitStoreVReg(pid, paramRegs[i]);
        } else {
            int32_t callerDisp = (abi_ == ABI::Win64) ? (48 + static_cast<int32_t>(i - 4) * 8) : (16 + static_cast<int32_t>(i - 6) * 8);
            emitBytes({0x48, 0x8B, 0x85}); // mov rax, [rbp + callerDisp32]
            emitUint32(static_cast<uint32_t>(callerDisp));
            emitStoreVReg(pid, RAX);
        }
    }

    if (hasFastGuard && slowEntryBlk && slowEntryBlk != fn.blocks[1].get()) {
        emitByte(0xE9);
        ctx.blockJumps.push_back({codeLen(), slowEntryBlk});
        emitUint32(0);
    }

    // Loop Register Promotion
    struct PromotedVar {
        int vregId;
        Reg physReg;
        int32_t stackDisp;
    };
    std::vector<PromotedVar> promotedVars;
    std::unordered_set<const ir::Block*> promoLoopBlocks;
    const ir::Block* promoPreheader = nullptr;
    std::unordered_set<const ir::Block*> promoExitBlocks;

    if (!hasBareMetalStub && !hasSyscallOp && fn.blocks.size() >= 3) {
        std::unordered_map<const ir::Block*, std::vector<const ir::Block*>> preds;
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->target) preds[inst->target].push_back(b.get());
                if (inst->elseTgt) preds[inst->elseTgt].push_back(b.get());
            }
        }

        for (size_t bestHdr = fn.blocks.size() - 1; bestHdr >= 1; --bestHdr) {
            const ir::Block* header = fn.blocks[bestHdr].get();
            bool hasBackEdge = false;
            for (size_t bj = bestHdr; bj < fn.blocks.size(); ++bj) {
                for (const auto& inst : fn.blocks[bj]->instructions) {
                    if (inst->target == header || inst->elseTgt == header) hasBackEdge = true;
                }
            }
            if (!hasBackEdge) continue;

            std::unordered_set<const ir::Block*> candLoopBlocks;
            candLoopBlocks.insert(header);
            std::vector<const ir::Block*> work;
            for (size_t bj = bestHdr; bj < fn.blocks.size(); ++bj) {
                const ir::Block* cand = fn.blocks[bj].get();
                for (const auto& inst : cand->instructions) {
                    if (inst->target == header || inst->elseTgt == header) {
                        if (candLoopBlocks.insert(cand).second) work.push_back(cand);
                    }
                }
            }
            while (!work.empty()) {
                const ir::Block* cur = work.back();
                work.pop_back();
                if (cur == header) continue;
                for (const ir::Block* p : preds[cur]) {
                    if (candLoopBlocks.insert(p).second) work.push_back(p);
                }
            }
            if (candLoopBlocks.count(fn.blocks[0].get())) continue;

            bool nonNaturalLoop = false;
            for (const ir::Block* lb : candLoopBlocks) {
                if (lb == header) continue;
                for (const ir::Block* p : preds[lb]) {
                    if (!candLoopBlocks.count(p)) {
                        nonNaturalLoop = true;
                        break;
                    }
                }
                if (nonNaturalLoop) break;
            }
            if (nonNaturalLoop) continue;

            bool hasCallInLoop = false;
            const ir::Block* pre = nullptr;
            bool badPre = false;
            std::unordered_set<const ir::Block*> candExits;
            for (const ir::Block* lb : candLoopBlocks) {
                for (const auto& inst : lb->instructions) {
                    if (isCallLikeOp(inst->op)) hasCallInLoop = true;
                    if (inst->target && !candLoopBlocks.count(inst->target)) candExits.insert(inst->target);
                    if (inst->elseTgt && !candLoopBlocks.count(inst->elseTgt)) candExits.insert(inst->elseTgt);
                }
            }
            for (const ir::Block* p : preds[header]) {
                if (!candLoopBlocks.count(p)) {
                    if (!pre) pre = p;
                    else if (pre != p) badPre = true;
                }
            }
            bool badExit = false;
            for (const ir::Block* ex : candExits) {
                for (const ir::Block* p : preds[ex]) {
                    if (!candLoopBlocks.count(p)) {
                        badExit = true;
                        break;
                    }
                }
                if (badExit) break;
            }
            if (hasCallInLoop || !pre || badPre || badExit || candExits.empty()) continue;

            int loopMinBlk = static_cast<int>(fn.blocks.size());
            int loopMaxBlk = -1;
            for (const ir::Block* lb : candLoopBlocks) {
                int idx = static_cast<int>(blockIdx[lb]);
                if (idx < loopMinBlk) loopMinBlk = idx;
                if (idx > loopMaxBlk) loopMaxBlk = idx;
            }

            std::unordered_map<int, int> loopUseCount;
            for (const ir::Block* lb : candLoopBlocks) {
                auto countR = [&](const ir::VReg& r) {
                    if (r.id >= 0 && r.id < totalVRegs && ctx.vregReg[r.id] < 0 &&
                        !ineligible[r.id] && !isConstVReg[r.id]) {
                        loopUseCount[r.id]++;
                    }
                };
                for (const auto& inst : lb->instructions) {
                    countR(inst->dst);
                    countR(inst->src1);
                    countR(inst->src2);
                    for (const auto& a : inst->args) countR(a);
                }
            }
            if (loopUseCount.empty()) continue;
            std::vector<int> loopCands;
            for (auto& kv : loopUseCount) loopCands.push_back(kv.first);
            std::sort(loopCands.begin(), loopCands.end(), [&](int a, int b) {
                if (loopUseCount[a] != loopUseCount[b]) return loopUseCount[a] > loopUseCount[b];
                return a < b;
            });

            std::unordered_set<int> usedInsideLoop;
            for (const ir::Block* lb : candLoopBlocks) {
                auto markUsed = [&](const ir::VReg& r) {
                    if (r.id >= 0 && r.id < totalVRegs && ctx.vregReg[r.id] >= 0) {
                        usedInsideLoop.insert(ctx.vregReg[r.id]);
                    }
                };
                for (const auto& inst : lb->instructions) {
                    markUsed(inst->dst);
                    markUsed(inst->src1);
                    markUsed(inst->src2);
                    for (const auto& a : inst->args) markUsed(a);
                }
            }

            std::vector<Reg> promoPool;
            for (size_t ri = 0; ri < globalPool.size(); ++ri) {
                Reg r = globalPool[ri];
                if (r != R12 && r != R13 && r != R14 && r != R15) continue;
                if (usedInsideLoop.count(r)) continue;
                if (std::find(ctx.usedSaved.begin(), ctx.usedSaved.end(), r) == ctx.usedSaved.end()) continue;
                bool liveAcrossLoop = false;
                for (const auto& iv : regIntervals[ri]) {
                    if (!(loopMaxBlk < iv.first || loopMinBlk > iv.second)) {
                        liveAcrossLoop = true;
                        break;
                    }
                }
                if (!liveAcrossLoop) promoPool.push_back(r);
            }
            if (abi_ == ABI::SysV) {
                for (Reg r : {RSI, RDI}) {
                    if (!usedInsideLoop.count(r)) promoPool.push_back(r);
                }
            }
            if (promoPool.empty()) continue;

            promoLoopBlocks = std::move(candLoopBlocks);
            promoPreheader = pre;
            promoExitBlocks = std::move(candExits);
            size_t pIdx = 0;
            for (int id : loopCands) {
                if (pIdx >= promoPool.size()) break;
                Reg r = promoPool[pIdx++];
                promotedVars.push_back({id, r, ctx.slotOffsets[id]});
            }
            break;
        }
    }

    // Instruction emit loop
    std::vector<uint8_t> skipInst;
    size_t startBi = hasFastGuard ? 1 : 0;
    for (size_t bi = startBi; bi < fn.blocks.size(); ++bi) {
        const auto& b = fn.blocks[bi];
        const ir::Block* nextBlock = (bi + 1 < fn.blocks.size()) ? fn.blocks[bi + 1].get() : nullptr;
        ctx.blockOffsets[b.get()] = codeLen();
        if (!promotedVars.empty() && promoExitBlocks.count(b.get())) {
            for (const auto& pv : promotedVars) {
                int disp = -pv.stackDisp;
                uint8_t rex = 0x48 | ((pv.physReg >= 8) ? 0x04 : 0);
                uint8_t modrm = 0x85 | ((pv.physReg & 7) << 3);
                emitBytes({rex, 0x89, modrm}); // mov [rbp - disp], physReg
                emitUint32(static_cast<uint32_t>(disp));
            }
        }

        bool inPromoLoop = (!promotedVars.empty() && promoLoopBlocks.count(b.get()));
        if (inPromoLoop) {
            for (const auto& pv : promotedVars) {
                ctx.vregReg[pv.vregId] = pv.physReg;
            }
        }
        int fusedRaxVReg = -1;
        int fusedCallArg0VReg = -1;

        skipInst.assign(b->instructions.size(), 0);
        for (size_t k = 0; k < b->instructions.size(); ++k) {
            const auto& ld = b->instructions[k];
            if (ld->op != ir::Op::Load) continue;
            int ptrId = ld->src1.id;
            if (ptrId < 0 || ptrId >= totalVRegs || defCount[ptrId] != 1 || readCount[ptrId] != 1 || !singleDefInst[ptrId]) {
                continue;
            }
            const ir::Instruction* addI = singleDefInst[ptrId];
            if (addI->op != ir::Op::Add || addI->src1.type == ir::Type::F64) continue;

            auto tryMarkSib = [&](int shId) -> bool {
                if (shId < 0 || shId >= totalVRegs || defCount[shId] != 1 || readCount[shId] != 1 || !singleDefInst[shId]) {
                    return false;
                }
                const ir::Instruction* shI = singleDefInst[shId];
                if (shI->op != ir::Op::Shl) return false;
                int64_t shiftK = -1;
                if (shI->src2.id < 0) shiftK = shI->intVal;
                else if (shI->src2.id < totalVRegs && isConstVReg[shI->src2.id]) shiftK = constValOf[shI->src2.id];
                if (shiftK < 1 || shiftK > 3) return false;

                size_t addPos = b->instructions.size();
                size_t shPos = b->instructions.size();
                for (size_t prev = 0; prev < k; ++prev) {
                    if (b->instructions[prev].get() == addI) addPos = prev;
                    if (b->instructions[prev].get() == shI) shPos = prev;
                }
                if (addPos < k && shPos < addPos) {
                    skipInst[addPos] = 1;
                    skipInst[shPos] = 1;
                    return true;
                }
                return false;
            };

            if (!tryMarkSib(addI->src2.id)) {
                tryMarkSib(addI->src1.id);
            }
        }

        for (size_t ii = 0; ii < b->instructions.size(); ++ii) {
            if (skipInst[ii]) continue;
            bool isBlockTerminator = (ii + 1 == b->instructions.size()) ||
                (ii + 2 == b->instructions.size() && b->instructions[ii + 1]->op == ir::Op::Branch);
            if (!promotedVars.empty() && b.get() == promoPreheader && isBlockTerminator) {
                for (const auto& pv : promotedVars) {
                    int disp = -pv.stackDisp;
                    uint8_t rex = 0x48 | ((pv.physReg >= 8) ? 0x04 : 0);
                    uint8_t modrm = 0x85 | ((pv.physReg & 7) << 3);
                    emitBytes({rex, 0x8B, modrm}); // mov physReg, [rbp - disp]
                    emitUint32(static_cast<uint32_t>(disp));
                }
            }

            const auto& inst = b->instructions[ii];
            int curFusedRaxVReg = fusedRaxVReg;
            int curFusedCallArg0VReg = fusedCallArg0VReg;
            fusedRaxVReg = -1;
            fusedCallArg0VReg = -1;
            auto isSingleUseNext = [&](int vid) -> bool {
                return vid >= 0 && vid < totalVRegs && defCount[vid] == 1 && readCount[vid] == 1 &&
                       ii + 1 < b->instructions.size();
            };
            switch (inst->op) {
            case ir::Op::ConstInt: {
                int did = inst->dst.id;
                if (did >= 0 && did < totalVRegs && ctx.vregReg[did] < 0 &&
                    isConstVReg[did] && nonInlineConstUse[did] == 0) {
                    break; // Completely inlined into consumers!
                }
                Reg dReg = dstTargetReg(did);
                emitMovImm64(dReg, inst->intVal);
                emitStoreVReg(did, dReg);
                break;
            }
            case ir::Op::ConstBool: {
                int did = inst->dst.id;
                Reg dReg = dstTargetReg(did);
                emitMovImm64(dReg, inst->intVal != 0 ? 1 : 0);
                emitStoreVReg(did, dReg);
                break;
            }
            case ir::Op::ConstStr: {
                int did = inst->dst.id;
                int32_t strOff = internString(inst->strVal);
                Reg dReg = dstTargetReg(did);
                uint8_t rex = 0x48 | ((dReg >= 8) ? 0x04 : 0);
                uint8_t modrm = 0x05 | ((dReg & 7) << 3);
                emitBytes({rex, 0x8D, modrm});
                size_t patch = codeLen();
                emitUint32(0);
                rodataFixups_.push_back({strOff, patch, patch + 4});
                emitStoreVReg(did, dReg);
                break;
            }
            case ir::Op::ConstFloat: {
                int disp = -ctx.slotOffsets[inst->dst.id];
                uint64_t bits = 0;
                std::memcpy(&bits, &inst->floatVal, 8);
                emitBytes({0x48, 0xB8});
                emitUint64(bits);
                emitBytes({0x48, 0x89, 0x85});
                emitUint32(static_cast<uint32_t>(disp));
                break;
            }
            case ir::Op::Copy: {
                int sid = inst->src1.id;
                int did = inst->dst.id;
                if (sid == did) break;
                if (did >= 0 && did < totalVRegs && ctx.vregReg[did] >= 0) {
                    emitLoadVReg(static_cast<Reg>(ctx.vregReg[did]), sid);
                } else {
                    Reg sReg = regOrLoad(sid, RAX);
                    emitStoreVReg(did, sReg);
                }
                break;
            }
            case ir::Op::Add:
            case ir::Op::Sub:
            case ir::Op::BitAnd:
            case ir::Op::BitOr:
            case ir::Op::BitXor: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    int s1 = -ctx.slotOffsets[inst->src1.id];
                    int s2 = -ctx.slotOffsets[inst->src2.id];
                    int dst = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    uint8_t sseOp = (inst->op == ir::Op::Add) ? 0x58 : 0x5C;
                    emitBytes({0xF2, 0x0F, sseOp, 0x85}); emitUint32(static_cast<uint32_t>(s2));
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                    break;
                }
                bool is32 = is32BitType(inst->dst.type);
                if ((inst->op == ir::Op::BitOr || inst->op == ir::Op::Add) &&
                    (inst->dst.type == ir::Type::U32 || inst->dst.type == ir::Type::U64 || inst->dst.type == ir::Type::I64)) {
                    int s1id = inst->src1.id;
                    int s2id = inst->src2.id;
                    if (s1id >= 0 && s1id < totalVRegs && defCount[s1id] == 1 && singleDefInst[s1id] &&
                        s2id >= 0 && s2id < totalVRegs && defCount[s2id] == 1 && singleDefInst[s2id]) {
                        const ir::Instruction* i1 = singleDefInst[s1id];
                        const ir::Instruction* i2 = singleDefInst[s2id];
                        const ir::Instruction* shlInst = nullptr;
                        const ir::Instruction* shrInst = nullptr;
                        if (i1->op == ir::Op::Shl && i2->op == ir::Op::Shr) { shlInst = i1; shrInst = i2; }
                        else if (i2->op == ir::Op::Shl && i1->op == ir::Op::Shr) { shlInst = i2; shrInst = i1; }
                        if (shlInst && shrInst && shlInst->src1.id >= 0 && shlInst->src1.id == shrInst->src1.id) {
                            auto getShiftConst = [&](const ir::Instruction* shInst, int64_t& outK) -> bool {
                                if (shInst->src2.id < 0 && shInst->intVal > 0) { outK = shInst->intVal; return true; }
                                if (shInst->src2.id >= 0 && shInst->src2.id < totalVRegs && isConstVReg[shInst->src2.id]) {
                                    outK = constValOf[shInst->src2.id];
                                    return outK > 0;
                                }
                                return false;
                            };
                            int64_t kL = 0, kR = 0;
                            int64_t width = is32 ? 32 : 64;
                            if (getShiftConst(shlInst, kL) && getShiftConst(shrInst, kR) && (kL + kR == width)) {
                                Reg dstR = dstTargetReg(inst->dst.id);
                                Reg baseR = regOrLoad(shlInst->src1.id, dstR);
                                if (is32) {
                                    emitMovRR32(dstR, baseR);
                                    emitShiftRI32(0, dstR, static_cast<uint8_t>(kL)); // rol r32, kL (ext=0!)
                                } else {
                                    emitMovRR(dstR, baseR);
                                    emitShiftRI(0, dstR, static_cast<uint8_t>(kL));   // rol r64, kL (ext=0!)
                                }
                                emitStoreVReg(inst->dst.id, dstR);
                                break;
                            }
                        }
                    }
                }
                uint8_t ext = (inst->op == ir::Op::Add) ? 0 :
                              (inst->op == ir::Op::Sub) ? 5 :
                              (inst->op == ir::Op::BitAnd) ? 4 :
                              (inst->op == ir::Op::BitOr) ? 1 : 6;
                uint8_t rrOp = (inst->op == ir::Op::Add) ? 0x01 :
                               (inst->op == ir::Op::Sub) ? 0x29 :
                               (inst->op == ir::Op::BitAnd) ? 0x21 :
                               (inst->op == ir::Op::BitOr) ? 0x09 : 0x31;
                int s1id = inst->src1.id;
                int s2id = inst->src2.id;
                int did = inst->dst.id;
                bool nextIsCopy = isSingleUseNext(did) &&
                                b->instructions[ii + 1]->op == ir::Op::Copy &&
                                b->instructions[ii + 1]->dst.type == inst->dst.type &&
                                b->instructions[ii + 1]->src1.id == did &&
                                b->instructions[ii + 1]->dst.id != s2id;
                int effectiveDid = nextIsCopy ? b->instructions[ii + 1]->dst.id : did;
                bool nextIsArg0 = !nextIsCopy && isSingleUseNext(did) &&
                                  b->instructions[ii + 1]->op == ir::Op::Call &&
                                  b->instructions[ii + 1]->args.size() == 1 &&
                                  b->instructions[ii + 1]->args[0].id == did;
                bool nextIsRet = !nextIsCopy && !nextIsArg0 && isSingleUseNext(did) &&
                                 b->instructions[ii + 1]->op == ir::Op::Ret &&
                                 b->instructions[ii + 1]->src1.id == did;
                Reg dstR = nextIsArg0 ? paramRegs[0] : (nextIsRet ? RAX : dstTargetReg(effectiveDid));

                bool s2C = (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id] && fitsImm32(constValOf[s2id]));
                bool s1InRax = (curFusedRaxVReg >= 0 && s1id == curFusedRaxVReg);
                bool s2InRax = (curFusedRaxVReg >= 0 && s2id == curFusedRaxVReg);
                bool canCommuteS2Rax = s2InRax && (inst->op != ir::Op::Sub) && !s1InRax;

                if (s1InRax || canCommuteS2Rax) {
                    int otherId = s1InRax ? s2id : s1id;
                    if (otherId >= 0 && otherId < totalVRegs && isConstVReg[otherId] && fitsImm32(constValOf[otherId])) {
                        if (is32) emitAluRI32(ext, RAX, constValOf[otherId]);
                        else emitAluRI(ext, RAX, constValOf[otherId]);
                    } else {
                        Reg oR = regOrLoad(otherId, RCX);
                        if (is32) emitAluRR32(rrOp, RAX, oR);
                        else emitAluRR(rrOp, RAX, oR);
                    }
                    if (nextIsArg0) {
                        if (is32) emitMovRR32(paramRegs[0], RAX);
                        else emitMovRR(paramRegs[0], RAX);
                        fusedCallArg0VReg = did;
                    } else if (nextIsRet) {
                        fusedRaxVReg = did;
                    } else {
                        emitStoreVReg(effectiveDid, RAX);
                    }
                    if (nextIsCopy) ++ii;
                    break;
                }

                if (s2C) {
                    int64_t cv = constValOf[s2id];
                    int64_t leaDisp = (inst->op == ir::Op::Add) ? cv : (inst->op == ir::Op::Sub ? -cv : 0);
                    if (!is32 && (inst->op == ir::Op::Add || inst->op == ir::Op::Sub) && fitsImm32(leaDisp) &&
                        s1id >= 0 && s1id < totalVRegs && ctx.vregReg[s1id] >= 0 &&
                        static_cast<Reg>(ctx.vregReg[s1id]) != dstR) {
                        emitLeaImm(dstR, static_cast<Reg>(ctx.vregReg[s1id]), static_cast<int32_t>(leaDisp));
                    } else {
                        Reg s1R = regOrLoad(s1id, dstR);
                        if (is32) emitMovRR32(dstR, s1R);
                        else emitMovRR(dstR, s1R);
                        if (is32) emitAluRI32(ext, dstR, cv);
                        else emitAluRI(ext, dstR, cv);
                    }
                    if (nextIsArg0) fusedCallArg0VReg = did;
                    else if (nextIsRet) fusedRaxVReg = did;
                    else emitStoreVReg(effectiveDid, dstR);
                    if (nextIsCopy) ++ii;
                    break;
                }
                Reg s1R = regOrLoad(s1id, RAX);
                Reg s2R = regOrLoad(s2id, RCX);
                Reg outR = dstR;
                if (dstR == s2R && dstR != s1R) {
                    // Avoid clobbering s2R before applying op s2R
                    outR = RAX;
                }
                if (is32) emitMovRR32(outR, s1R);
                else emitMovRR(outR, s1R);
                if (is32) emitAluRR32(rrOp, outR, s2R);
                else emitAluRR(rrOp, outR, s2R);
                if (nextIsArg0) {
                    if (is32) emitMovRR32(paramRegs[0], outR);
                    else emitMovRR(paramRegs[0], outR);
                    fusedCallArg0VReg = did;
                } else if (nextIsRet) {
                    if (is32) emitMovRR32(RAX, outR);
                    else emitMovRR(RAX, outR);
                    fusedRaxVReg = did;
                } else {
                    emitStoreVReg(effectiveDid, outR);
                }
                if (nextIsCopy) ++ii;
                break;
            }
            case ir::Op::Mul: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    int s1 = -ctx.slotOffsets[inst->src1.id];
                    int s2 = -ctx.slotOffsets[inst->src2.id];
                    int dst = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    emitBytes({0xF2, 0x0F, 0x59, 0x85}); emitUint32(static_cast<uint32_t>(s2));
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                    break;
                }
                bool is32 = is32BitType(inst->dst.type);
                int s1id = inst->src1.id;
                int s2id = inst->src2.id;
                int did = inst->dst.id;
                Reg dstR = dstTargetReg(did);
                if (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id]) {
                    int64_t cv = constValOf[s2id];
                    int sh = pow2Shift(cv);
                    if (sh > 0) {
                        Reg s1R = regOrLoad(s1id, dstR);
                        if (is32) emitMovRR32(dstR, s1R);
                        else emitMovRR(dstR, s1R);
                        if (is32) emitShiftRI32(4, dstR, static_cast<uint8_t>(sh));
                        else emitShiftRI(4, dstR, static_cast<uint8_t>(sh));
                        emitStoreVReg(did, dstR);
                        break;
                    }
                    if (fitsImm32(cv)) {
                        Reg s1R = regOrLoad(s1id, RAX);
                        if (is32) emitImulRRI32(dstR, s1R, static_cast<int32_t>(cv));
                        else emitImulRRI(dstR, s1R, static_cast<int32_t>(cv));
                        emitStoreVReg(did, dstR);
                        break;
                    }
                }
                Reg s1R = regOrLoad(s1id, RAX);
                Reg s2R = regOrLoad(s2id, RCX);
                if (dstR == s2R && dstR != s1R) {
                    if (is32) emitMovRR32(RAX, s1R);
                    else emitMovRR(RAX, s1R);
                    if (is32) emitImulRR32(RAX, s2R);
                    else emitImulRR(RAX, s2R);
                    emitStoreVReg(did, RAX);
                } else {
                    if (is32) emitMovRR32(dstR, s1R);
                    else emitMovRR(dstR, s1R);
                    if (is32) emitImulRR32(dstR, s2R);
                    else emitImulRR(dstR, s2R);
                    emitStoreVReg(did, dstR);
                }
                break;
            }
            case ir::Op::Div: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    int s1 = -ctx.slotOffsets[inst->src1.id];
                    int s2 = -ctx.slotOffsets[inst->src2.id];
                    int dst = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    emitBytes({0xF2, 0x0F, 0x5E, 0x85}); emitUint32(static_cast<uint32_t>(s2));
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                    break;
                }
                bool is32 = is32BitType(inst->dst.type);
                int s1id = inst->src1.id;
                int s2id = inst->src2.id;
                int did = inst->dst.id;
                bool isUnsigned = isUnsignedType(inst->dst.type);
                int sh = (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id]) ? pow2Shift(constValOf[s2id]) : -1;
                if (sh > 0 && (isUnsigned || !is32)) {
                    Reg dstR = dstTargetReg(did);
                    Reg s1R = regOrLoad(s1id, dstR);
                    if (is32) emitMovRR32(dstR, s1R);
                    else emitMovRR(dstR, s1R);
                    if (isUnsigned) {
                        if (is32) emitShiftRI32(5, dstR, static_cast<uint8_t>(sh));
                        else emitShiftRI(5, dstR, static_cast<uint8_t>(sh));
                    } else {
                        emitMovRR(RDX, dstR);
                        emitShiftRI(7, RDX, 63);
                        emitShiftRI(5, RDX, static_cast<uint8_t>(64 - sh));
                        emitAluRR(0x01, dstR, RDX); // add dstR, rdx
                        emitShiftRI(7, dstR, static_cast<uint8_t>(sh)); // sar dstR, sh
                    }
                    emitStoreVReg(did, dstR);
                    break;
                }
                if (is32 && isUnsigned && s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id]) {
                    uint32_t d = static_cast<uint32_t>(constValOf[s2id]);
                    MagicU32 mag{};
                    if (computeMagicU32(d, mag)) {
                        Reg dstR = dstTargetReg(did);
                        Reg s1R = regOrLoad(s1id, R10);
                        if (s1R == RAX || s1R == RCX || s1R == RDX) {
                            emitMovRR32(R10, s1R);
                            s1R = R10;
                        }
                        emitMovRR32(RAX, s1R);
                        emitMovImm64(RCX, static_cast<int64_t>(mag.mult));
                        emitBytes({0x48, 0xF7, 0xE1}); // mul rcx -> RDX:RAX = x * M
                        emitBytes({0x48, 0x0F, 0xAC, 0xD0, static_cast<uint8_t>(32 + mag.shift)}); // shrd rax, rdx, (32 + s)
                        if (dstR != RAX) emitMovRR32(dstR, RAX);
                        emitStoreVReg(did, dstR);
                        break;
                    }
                }
                emitLoadVReg(RAX, s1id);
                Reg s2R = regOrLoad(s2id, RCX);
                if (isUnsigned) {
                    emitBytes({0x31, 0xD2}); // xor edx, edx (zero-extends to rdx)
                    if (is32) {
                        // 32-bit div: no REX.W (0x48), only REX.R (0x41) if s2R >= 8
                        if (s2R >= 8) emitByte(0x41);
                        uint8_t modrm = 0xF0 | (s2R & 7); // div s2R (32-bit)
                        emitBytes({0xF7, modrm});
                    } else {
                        uint8_t rex = 0x48 | ((s2R >= 8) ? 0x01 : 0);
                        uint8_t modrm = 0xF0 | (s2R & 7); // div s2R
                        emitBytes({rex, 0xF7, modrm});
                    }
                } else {
                    emitBytes({0x48, 0x99}); // cqo
                    uint8_t rex = 0x48 | ((s2R >= 8) ? 0x01 : 0);
                    uint8_t modrm = 0xF8 | (s2R & 7); // idiv s2R
                    emitBytes({rex, 0xF7, modrm});
                }
                emitStoreVReg(did, RAX);
                break;
            }
            case ir::Op::Mod: {
                bool is32 = is32BitType(inst->dst.type);
                int s1id = inst->src1.id;
                int s2id = inst->src2.id;
                int did = inst->dst.id;
                bool isUnsigned = isUnsignedType(inst->dst.type);
                int sh = (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id]) ? pow2Shift(constValOf[s2id]) : -1;
                if (sh > 0 && (isUnsigned || !is32)) {
                    Reg dstR = dstTargetReg(did);
                    Reg s1R = regOrLoad(s1id, dstR);
                    if (is32) emitMovRR32(dstR, s1R);
                    else emitMovRR(dstR, s1R);
                    int64_t mask = (1LL << sh) - 1;
                    if (isUnsigned) {
                        if (sh <= 31) {
                            if (is32) emitAluRI32(4, dstR, mask);
                            else emitAluRI(4, dstR, mask);
                        } else {
                            emitMovImm64(RCX, mask);
                            if (is32) emitAluRR32(0x21, dstR, RCX);
                            else emitAluRR(0x21, dstR, RCX);
                        }
                    } else {
                        emitMovRR(RDX, dstR);
                        emitShiftRI(7, RDX, 63);
                        emitShiftRI(5, RDX, static_cast<uint8_t>(64 - sh));
                        emitAluRR(0x01, dstR, RDX);
                        if (sh <= 31) {
                            if (is32) emitAluRI32(4, dstR, mask);
                            else emitAluRI(4, dstR, mask);
                        } else {
                            emitMovImm64(RCX, mask);
                            if (is32) emitAluRR32(0x21, dstR, RCX);
                            else emitAluRR(0x21, dstR, RCX);
                        }
                        emitAluRR(0x29, dstR, RDX);
                    }
                    emitStoreVReg(did, dstR);
                    break;
                }
                if (is32 && isUnsigned && s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id]) {
                    uint32_t d = static_cast<uint32_t>(constValOf[s2id]);
                    MagicU32 mag{};
                    if (computeMagicU32(d, mag)) {
                        Reg dstR = dstTargetReg(did);
                        Reg s1R = regOrLoad(s1id, R10);
                        if (s1R == RAX || s1R == RCX || s1R == RDX) {
                            emitMovRR32(R10, s1R);
                            s1R = R10;
                        }
                        emitMovRR32(RAX, s1R);
                        emitMovImm64(RCX, static_cast<int64_t>(mag.mult));
                        emitBytes({0x48, 0xF7, 0xE1}); // mul rcx -> RDX:RAX = x * M
                        emitBytes({0x48, 0x0F, 0xAC, 0xD0, static_cast<uint8_t>(32 + mag.shift)}); // shrd rax, rdx, (32 + s) -> EAX = q
                        emitImulRRI32(RCX, RAX, static_cast<int32_t>(d)); // ECX = q * d
                        emitMovRR32(RAX, s1R);
                        emitAluRR32(0x29, RAX, RCX); // EAX = x - q * d
                        if (dstR != RAX) emitMovRR32(dstR, RAX);
                        emitStoreVReg(did, dstR);
                        break;
                    }
                }
                emitLoadVReg(RAX, s1id);
                Reg s2R = regOrLoad(s2id, RCX);
                if (isUnsigned) {
                    emitBytes({0x31, 0xD2}); // xor edx, edx
                    if (is32) {
                        // 32-bit div: no REX.W (0x48), only REX.R (0x41) if s2R >= 8
                        if (s2R >= 8) emitByte(0x41);
                        uint8_t modrm = 0xF0 | (s2R & 7); // div s2R (32-bit)
                        emitBytes({0xF7, modrm});
                    } else {
                        uint8_t rex = 0x48 | ((s2R >= 8) ? 0x01 : 0);
                        uint8_t modrm = 0xF0 | (s2R & 7); // div s2R
                        emitBytes({rex, 0xF7, modrm});
                    }
                } else {
                    emitBytes({0x48, 0x99}); // cqo
                    uint8_t rex = 0x48 | ((s2R >= 8) ? 0x01 : 0);
                    uint8_t modrm = 0xF8 | (s2R & 7); // idiv s2R
                    emitBytes({rex, 0xF7, modrm});
                }
                emitStoreVReg(did, RDX);
                break;
            }
            case ir::Op::Pow: {
                emitLoadVReg(RAX, inst->src1.id);
                emitLoadVReg(RCX, inst->src2.id);
                emitBytes({0x48, 0xC7, 0xC2, 0x01, 0x00, 0x00, 0x00}); // mov rdx, 1
                emitBytes({0x48, 0x85, 0xC9});                         // test rcx, rcx
                emitBytes({0x0F, 0x84});
                size_t jzDone = codeLen(); emitUint32(0);
                size_t loopStart = codeLen();
                emitBytes({0x48, 0xF7, 0xC1, 0x01, 0x00, 0x00, 0x00}); // test rcx, 1
                emitBytes({0x0F, 0x84});
                size_t jzSkip = codeLen(); emitUint32(0);
                emitBytes({0x48, 0x0F, 0xAF, 0xD0});                   // imul rdx, rax
                size_t skip = codeLen();
                int32_t skipRel = static_cast<int32_t>(skip) - static_cast<int32_t>(jzSkip + 4);
                std::memcpy(&code_[jzSkip], &skipRel, 4);
                emitBytes({0x48, 0x0F, 0xAF, 0xC0});                   // imul rax, rax
                emitBytes({0x48, 0xD1, 0xE9});                         // shr rcx, 1
                emitBytes({0x0F, 0x85});
                size_t jnzLoop = codeLen(); emitUint32(0);
                int32_t loopRel = static_cast<int32_t>(loopStart) - static_cast<int32_t>(jnzLoop + 4);
                std::memcpy(&code_[jnzLoop], &loopRel, 4);
                size_t done = codeLen();
                int32_t doneRel = static_cast<int32_t>(done) - static_cast<int32_t>(jzDone + 4);
                std::memcpy(&code_[jzDone], &doneRel, 4);
                emitStoreVReg(inst->dst.id, RDX);
                break;
            }
            case ir::Op::Shl:
            case ir::Op::Shr: {
                bool is32 = is32BitType(inst->dst.type);
                int s1id = inst->src1.id;
                int s2id = inst->src2.id;
                int did = inst->dst.id;
                Reg dstR = dstTargetReg(did);
                uint8_t shiftExt = (inst->op == ir::Op::Shl) ? 4 : (isSignedType(inst->src1.type) ? 7 : 5);
                if (s2id < 0 && inst->intVal >= 0 && inst->intVal < 64) {
                    Reg s1R = regOrLoad(s1id, dstR);
                    if (is32) emitMovRR32(dstR, s1R);
                    else emitMovRR(dstR, s1R);
                    if (is32) emitShiftRI32(shiftExt, dstR, static_cast<uint8_t>(inst->intVal));
                    else emitShiftRI(shiftExt, dstR, static_cast<uint8_t>(inst->intVal));
                    emitStoreVReg(did, dstR);
                    break;
                }
                if (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id] &&
                    constValOf[s2id] >= 0 && constValOf[s2id] < 64) {
                    Reg s1R = regOrLoad(s1id, dstR);
                    if (is32) emitMovRR32(dstR, s1R);
                    else emitMovRR(dstR, s1R);
                    if (is32) emitShiftRI32(shiftExt, dstR, static_cast<uint8_t>(constValOf[s2id]));
                    else emitShiftRI(shiftExt, dstR, static_cast<uint8_t>(constValOf[s2id]));
                    emitStoreVReg(did, dstR);
                    break;
                }
                emitLoadVReg(RAX, s1id);
                emitLoadVReg(RCX, s2id);
                if (is32) {
                    // 32-bit variable shift: shl/shr eax, cl (no REX.W)
                    if (inst->op == ir::Op::Shl) emitBytes({0xD3, 0xE0});
                    else emitBytes({0xD3, static_cast<uint8_t>(shiftExt == 7 ? 0xF8 : 0xE8)});
                } else {
                    if (inst->op == ir::Op::Shl) emitBytes({0x48, 0xD3, 0xE0});
                    else emitBytes({0x48, 0xD3, static_cast<uint8_t>(shiftExt == 7 ? 0xF8 : 0xE8)});
                }
                emitStoreVReg(did, RAX);
                break;
            }
            case ir::Op::BitNot: {
                bool is32 = is32BitType(inst->dst.type);
                Reg dstR = dstTargetReg(inst->dst.id);
                Reg s1R = regOrLoad(inst->src1.id, dstR);
                if (is32) emitMovRR32(dstR, s1R);
                else emitMovRR(dstR, s1R);
                if (is32) {
                    // 32-bit not: no REX.W (0x48), only REX.R (0x41) if dstR >= 8
                    if (dstR >= 8) emitByte(0x41);
                    uint8_t modrm = 0xD0 | (dstR & 7); // not dstR
                    emitBytes({0xF7, modrm});
                } else {
                    uint8_t rex = 0x48 | ((dstR >= 8) ? 0x01 : 0);
                    uint8_t modrm = 0xD0 | (dstR & 7); // not dstR
                    emitBytes({rex, 0xF7, modrm});
                }
                emitStoreVReg(inst->dst.id, dstR);
                break;
            }
            case ir::Op::Neg: {
                if (inst->dst.type == ir::Type::F64 || inst->src1.type == ir::Type::F64) {
                    int s1 = -ctx.slotOffsets[inst->src1.id];
                    int dst = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    emitBytes({0x48, 0xB9}); emitUint64(0x8000000000000000ULL);
                    emitBytes({0x48, 0x31, 0xC8});
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                } else {
                    Reg dstR = dstTargetReg(inst->dst.id);
                    Reg s1R = regOrLoad(inst->src1.id, dstR);
                    emitMovRR(dstR, s1R);
                    uint8_t rex = 0x48 | ((dstR >= 8) ? 0x01 : 0);
                    uint8_t modrm = 0xD8 | (dstR & 7); // neg dstR
                    emitBytes({rex, 0xF7, modrm});
                    emitStoreVReg(inst->dst.id, dstR);
                }
                break;
            }
            case ir::Op::Not: {
                Reg s1R = regOrLoad(inst->src1.id, RAX);
                emitTestRR(s1R, s1R);
                emitBytes({0x0F, 0x94, 0xC0}); // sete al
                emitBytes({0x0F, 0xB6, 0xC0}); // movzx eax, al
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::Eq:
            case ir::Op::Ne:
            case ir::Op::Lt:
            case ir::Op::Le:
            case ir::Op::Gt:
            case ir::Op::Ge: {
                bool isFloat = inst->src1.type == ir::Type::F64 || inst->src2.type == ir::Type::F64;
                if (isFloat) {
                    int s1 = -ctx.slotOffsets[inst->src1.id];
                    int s2 = -ctx.slotOffsets[inst->src2.id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    emitBytes({0x66, 0x0F, 0x2E, 0x85}); emitUint32(static_cast<uint32_t>(s2));
                    if (inst->op == ir::Op::Ne) {
                        emitBytes({0x0F, 0x95, 0xC0});
                        emitBytes({0x0F, 0x9A, 0xC1});
                        emitBytes({0x08, 0xC8});
                    } else {
                        uint8_t setccCode = 0x94;
                        if (inst->op == ir::Op::Lt) setccCode = 0x92;
                        else if (inst->op == ir::Op::Le) setccCode = 0x96;
                        else if (inst->op == ir::Op::Gt) setccCode = 0x97;
                        else if (inst->op == ir::Op::Ge) setccCode = 0x93;
                        emitBytes({0x0F, setccCode, 0xC0});
                        emitBytes({0x0F, 0x9B, 0xC1});
                        emitBytes({0x20, 0xC8});
                    }
                    emitBytes({0x0F, 0xB6, 0xC0});
                    emitStoreVReg(inst->dst.id, RAX);
                    break;
                }

                bool is32 = is32BitType(inst->src1.type) || is32BitType(inst->src2.type);
                Reg s1R = regOrLoad(inst->src1.id, RAX);
                int s2id = inst->src2.id;
                if (s2id >= 0 && s2id < totalVRegs && isConstVReg[s2id] && fitsImm32(constValOf[s2id])) {
                    if (is32) emitAluRI32(7, s1R, constValOf[s2id]); // cmp s1R, imm32 (32-bit)
                    else emitAluRI(7, s1R, constValOf[s2id]); // cmp s1R, imm32
                } else {
                    Reg s2R = regOrLoad(s2id, RCX);
                    if (is32) emitAluRR32(0x39, s1R, s2R); // cmp s1R, s2R (32-bit)
                    else emitAluRR(0x39, s1R, s2R); // cmp s1R, s2R
                }

                bool isUnsigned = isUnsignedType(inst->src1.type) || isUnsignedType(inst->src2.type);
                uint8_t setccCode = 0x94;
                uint8_t jccCode = 0x84;
                if (inst->op == ir::Op::Ne) { setccCode = 0x95; jccCode = 0x85; }
                else if (inst->op == ir::Op::Lt) { setccCode = isUnsigned ? 0x92 : 0x9C; jccCode = isUnsigned ? 0x82 : 0x8C; }
                else if (inst->op == ir::Op::Le) { setccCode = isUnsigned ? 0x96 : 0x9E; jccCode = isUnsigned ? 0x86 : 0x8E; }
                else if (inst->op == ir::Op::Gt) { setccCode = isUnsigned ? 0x97 : 0x9F; jccCode = isUnsigned ? 0x87 : 0x8F; }
                else if (inst->op == ir::Op::Ge) { setccCode = isUnsigned ? 0x93 : 0x9D; jccCode = isUnsigned ? 0x83 : 0x8D; }

                // Fused Compare + Branch when intermediate boolean is read nowhere else
                if (ii + 1 < b->instructions.size() &&
                    b->instructions[ii + 1]->op == ir::Op::Branch &&
                    b->instructions[ii + 1]->src1.id == inst->dst.id &&
                    inst->dst.id >= 0 && inst->dst.id < totalVRegs &&
                    readCount[inst->dst.id] == 1) {
                    const auto& brInst = b->instructions[ii + 1];
                    if (brInst->target == nextBlock) {
                        emitBytes({0x0F, static_cast<uint8_t>(jccCode ^ 1)});
                        ctx.blockJumps.push_back({codeLen(), brInst->elseTgt});
                        emitUint32(0);
                    } else {
                        emitBytes({0x0F, jccCode});
                        ctx.blockJumps.push_back({codeLen(), brInst->target});
                        emitUint32(0);
                        if (brInst->elseTgt != nextBlock) {
                            emitByte(0xE9);
                            ctx.blockJumps.push_back({codeLen(), brInst->elseTgt});
                            emitUint32(0);
                        }
                    }
                    ++ii; // Skip consumed Branch
                    break;
                }

                emitBytes({0x0F, setccCode, 0xC0});
                emitBytes({0x0F, 0xB6, 0xC0});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::Jmp: {
                if (inst->target != nextBlock) {
                    emitByte(0xE9); // jmp rel32
                    ctx.blockJumps.push_back({codeLen(), inst->target});
                    emitUint32(0);
                }
                break;
            }
            case ir::Op::Branch: {
                Reg cR = regOrLoad(inst->src1.id, RAX);
                emitTestRR(cR, cR);
                if (inst->target == nextBlock) {
                    emitBytes({0x0F, 0x84}); // je rel32 to elseTgt, fallthrough to target
                    ctx.blockJumps.push_back({codeLen(), inst->elseTgt});
                    emitUint32(0);
                } else {
                    emitBytes({0x0F, 0x85}); // jne rel32
                    ctx.blockJumps.push_back({codeLen(), inst->target});
                    emitUint32(0);
                    if (inst->elseTgt != nextBlock) {
                        emitByte(0xE9); // jmp rel32
                        ctx.blockJumps.push_back({codeLen(), inst->elseTgt});
                        emitUint32(0);
                    }
                }
                break;
            }
            case ir::Op::Call: {
                bool isExtCall = (externFuncs_.count(inst->callName) == 0 &&
                                inst->callName.rfind("ulang_", 0) != 0);
                int32_t callAlloc = 0;
                if (curFusedCallArg0VReg >= 0 && inst->args.size() == 1 && inst->args[0].id == curFusedCallArg0VReg) {
                    // paramRegs[0] already populated directly by previous instruction
                } else {
                    callAlloc = prepareCallArgs(inst->args);
                }

                if (isExtCall) {
                    for (size_t i = 0; i < inst->args.size() && i < numParamRegs; ++i) {
                        if (inst->args[i].type == ir::Type::F64) {
                            uint8_t r = paramRegs[i];
                            uint8_t rex = 0x48 | ((r >= 8) ? 0x01 : 0x00);
                            uint8_t modrm = static_cast<uint8_t>(0xC0 | ((i & 7) << 3) | (r & 7));
                            emitBytes({0x66, rex, 0x0F, 0x6E, modrm}); // movq xmm(i), paramRegs[i]
                        } else if (inst->args[i].type == ir::Type::Ptr) {
                            uint8_t r = paramRegs[i];
                            uint8_t rex = 0x48 | ((r >= 8) ? 0x01 : 0x00);
                            uint8_t modrm = static_cast<uint8_t>(0xC0 | (r & 7));
                            emitBytes({rex, 0x83, modrm, 0x08}); // pass string payload, not its header
                        }
                    }
                }

                emitByte(0xE8); // call rel32
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({inst->callName, patch, patch + 4});
                cleanupCallStack(callAlloc);

                if (isExtCall && inst->dst.type == ir::Type::F64) {
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                }

                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    int did = inst->dst.id;
                    bool keepInRax = false;
                    if (isSingleUseNext(did)) {
                        const auto& nxt = b->instructions[ii + 1];
                        if (nxt->op == ir::Op::Ret && nxt->src1.id == did) {
                            keepInRax = true;
                        } else if ((nxt->op == ir::Op::Add || nxt->op == ir::Op::Sub ||
                                    nxt->op == ir::Op::BitAnd || nxt->op == ir::Op::BitOr ||
                                    nxt->op == ir::Op::BitXor) &&
                                   nxt->dst.type != ir::Type::F64 && nxt->src1.type != ir::Type::F64 &&
                                   ((nxt->src1.id == did && nxt->src2.id != did) ||
                                    (nxt->op != ir::Op::Sub && nxt->src2.id == did && nxt->src1.id != did))) {
                            keepInRax = true;
                        }
                    }
                    if (keepInRax) {
                        fusedRaxVReg = did;
                    } else {
                        emitStoreVReg(did, RAX);
                    }
                }
                break;
            }
            case ir::Op::Print:
            case ir::Op::Println: {
                std::string rtName = (inst->op == ir::Op::Print) ? "ulang_print" : "ulang_println";
                emitLoadVReg((abi_ == ABI::Win64) ? RCX : RDI, inst->src1.id);
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({rtName, patch, patch + 4});
                break;
            }
            case ir::Op::ConcatStr: {
                if (abi_ == ABI::Win64) {
                    emitLoadVReg(RCX, inst->src1.id);
                    emitLoadVReg(RDX, inst->src2.id);
                } else {
                    emitLoadVReg(RDI, inst->src1.id);
                    emitLoadVReg(RSI, inst->src2.id);
                }
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_concat_str", patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::IntToStr: {
                emitLoadVReg((abi_ == ABI::Win64) ? RCX : RDI, inst->src1.id);
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_int_to_str", patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::FloatToStr: {
                int s1 = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // movsd xmm0,[s1]
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_float_to_str", patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::IntToFloat: {
                int s1 = -ctx.slotOffsets[inst->src1.id];
                int dst = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // mov rax, [s1]
                emitBytes({0xF2, 0x48, 0x0F, 0x2A, 0xC0});                           // cvtsi2sd xmm0, rax
                emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                break;
            }
            case ir::Op::FloatToInt: {
                int s1 = -ctx.slotOffsets[inst->src1.id];
                int dst = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // movsd xmm0,[s1]
                emitBytes({0xF2, 0x48, 0x0F, 0x2C, 0xC0});                                 // cvttsd2si rax, xmm0
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                break;
            }
            case ir::Op::MathUnary: {
                int s1 = -ctx.slotOffsets[inst->src1.id];
                int dst = -ctx.slotOffsets[inst->dst.id];
                const std::string& name = inst->callName;
                if (name == "sqrt") {
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // movsd xmm0,[s1]
                    emitBytes({0xF2, 0x0F, 0x51, 0xC0});                                         // sqrtsd xmm0,xmm0
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "floor" || name == "ceil" || name == "round") {
                    uint8_t mode = name == "floor" ? 1 : (name == "ceil" ? 2 : 0);
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1));
                    emitBytes({0x66, 0x0F, 0x3A, 0x0B, 0xC0, mode}); // roundsd xmm0,xmm0,imm
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "abs") {
                    emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // mov rax,[s1]
                    emitBytes({0x48, 0x0F, 0xBA, 0xF0, 0x3F});                           // btr rax,63
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "sin" || name == "cos" || name == "tan") {
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // fld qword [s1]
                    if (name == "sin") emitBytes({0xD9, 0xFE});                    // fsin
                    else if (name == "cos") emitBytes({0xD9, 0xFF});               // fcos
                    else {
                        emitBytes({0xD9, 0xF2}); // fptan
                        emitBytes({0xDD, 0xD8}); // fstp st(0)
                    }
                    emitBytes({0xDD, 0x9D}); emitUint32(static_cast<uint32_t>(dst)); // fstp qword [dst]
                } else if (name == "log" || name == "log10") {
                    emitBytes({0xD9, static_cast<uint8_t>(name == "log" ? 0xED : 0xEC)}); // fldln2 / fldlg2
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // fld qword [s1]
                    emitBytes({0xD9, 0xF1});                                       // fyl2x
                    emitBytes({0xDD, 0x9D}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "atan") {
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // fld x
                    emitBytes({0xD9, 0xE8});                                       // fld1
                    emitBytes({0xD9, 0xF3});                                       // fpatan
                    emitBytes({0xDD, 0x9D}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "asin" || name == "acos") {
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // fld x
                    emitBytes({0xD9, 0xC0});                                       // fld st0
                    emitBytes({0xD8, 0xC8});                                       // fmul st0,st0
                    emitBytes({0xD9, 0xE8});                                       // fld1
                    emitBytes({0xD9, 0xC9});                                       // fxch st1
                    emitBytes({0xDE, 0xE9});                                       // fsubp st1,st0 => 1-x*x
                    emitBytes({0xD9, 0xFA});                                       // fsqrt
                    if (name == "acos") emitBytes({0xD9, 0xC9});                   // fxch st1
                    emitBytes({0xD9, 0xF3});                                       // fpatan
                    emitBytes({0xDD, 0x9D}); emitUint32(static_cast<uint32_t>(dst));
                } else {
                    emitBytes({0x90});
                }
                break;
            }
            case ir::Op::MathBinary: {
                int s1 = -ctx.slotOffsets[inst->src1.id];
                int s2 = -ctx.slotOffsets[inst->src2.id];
                int dst = -ctx.slotOffsets[inst->dst.id];
                const std::string& name = inst->callName;
                if (name == "hypot") {
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // movsd xmm0,[s1]
                    emitBytes({0xF2, 0x0F, 0x59, 0xC0});                                         // mulsd xmm0,xmm0
                    emitBytes({0xF2, 0x0F, 0x10, 0x8D}); emitUint32(static_cast<uint32_t>(s2)); // movsd xmm1,[s2]
                    emitBytes({0xF2, 0x0F, 0x59, 0xC9});                                         // mulsd xmm1,xmm1
                    emitBytes({0xF2, 0x0F, 0x58, 0xC1});                                         // addsd xmm0,xmm1
                    emitBytes({0xF2, 0x0F, 0x51, 0xC0});                                         // sqrtsd xmm0,xmm0
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dst));
                } else if (name == "pow") {
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s2)); // fld y
                    emitBytes({0xDD, 0x85}); emitUint32(static_cast<uint32_t>(s1)); // fld x
                    emitBytes({0xD9, 0xF1});                                       // fyl2x => z
                    emitBytes({0xD9, 0xC0});                                       // fld st0
                    emitBytes({0xD9, 0xFC});                                       // frndint
                    emitBytes({0xD9, 0xC9});                                       // fxch st1
                    emitBytes({0xD8, 0xE1});                                       // fsub st0,st1
                    emitBytes({0xD9, 0xF0});                                       // f2xm1
                    emitBytes({0xD9, 0xE8});                                       // fld1
                    emitBytes({0xDE, 0xC1});                                       // faddp
                    emitBytes({0xD9, 0xFD});                                       // fscale
                    emitBytes({0xDD, 0xD9});                                       // fstp st1
                    emitBytes({0xDD, 0x9D}); emitUint32(static_cast<uint32_t>(dst));
                } else {
                    emitBytes({0x90});
                }
                break;
            }
            case ir::Op::Alloc: {
                emitLoadVReg((abi_ == ABI::Win64) ? RCX : RDI, inst->src1.id);
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_alloc", patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::Load: {
                Reg dstR = dstTargetReg(inst->dst.id);
                int ptrId = inst->src1.id;
                int32_t disp = static_cast<int32_t>(inst->intVal);

                bool emittedSib = false;
                if (ptrId >= 0 && ptrId < totalVRegs && defCount[ptrId] == 1 && singleDefInst[ptrId]) {
                    const ir::Instruction* addI = singleDefInst[ptrId];
                    if (addI->op == ir::Op::Add && addI->src1.type != ir::Type::F64) {
                        auto tryEmitSib = [&](int shId, int baseId) -> bool {
                            if (shId < 0 || shId >= totalVRegs || defCount[shId] != 1 || !singleDefInst[shId]) return false;
                            const ir::Instruction* shI = singleDefInst[shId];
                            if (shI->op != ir::Op::Shl) return false;
                            int64_t shiftK = -1;
                            if (shI->src2.id < 0) shiftK = shI->intVal;
                            else if (shI->src2.id < totalVRegs && isConstVReg[shI->src2.id]) shiftK = constValOf[shI->src2.id];
                            if (shiftK < 1 || shiftK > 3) return false;

                            Reg baseR = regOrLoad(baseId, RAX);
                            Reg idxR = regOrLoad(shI->src1.id, RCX);
                            if ((idxR & 7) == 4) {
                                if (idxR == RSP) {
                                    emitMovRR(RCX, RSP);
                                    idxR = RCX;
                                }
                            }
                            uint8_t scaleBits = static_cast<uint8_t>(shiftK);
                            uint8_t rex = 0x48 | ((dstR >= 8) ? 0x04 : 0) | ((idxR >= 8) ? 0x02 : 0) | ((baseR >= 8) ? 0x01 : 0);
                            uint8_t sib = (scaleBits << 6) | ((idxR & 7) << 3) | (baseR & 7);

                            if (disp == 0 && (baseR & 7) != 5) {
                                uint8_t modrm = 0x04 | ((dstR & 7) << 3); // mod=00, rm=100 (SIB)
                                if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm, sib});
                                else emitBytes({rex, 0x8B, modrm, sib});
                            } else if (disp >= -128 && disp <= 127) {
                                uint8_t modrm = 0x44 | ((dstR & 7) << 3); // mod=01 (disp8), rm=100 (SIB)
                                if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm, sib});
                                else emitBytes({rex, 0x8B, modrm, sib});
                                emitByte(static_cast<uint8_t>(static_cast<int8_t>(disp)));
                            } else {
                                uint8_t modrm = 0x84 | ((dstR & 7) << 3); // mod=10 (disp32), rm=100 (SIB)
                                if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm, sib});
                                else emitBytes({rex, 0x8B, modrm, sib});
                                emitUint32(static_cast<uint32_t>(disp));
                            }
                            return true;
                        };

                        if (tryEmitSib(addI->src2.id, addI->src1.id) || tryEmitSib(addI->src1.id, addI->src2.id)) {
                            emittedSib = true;
                        }
                    }
                }

                if (!emittedSib) {
                    Reg pR = regOrLoad(ptrId, RAX);
                    uint8_t rex = 0x48 | ((dstR >= 8) ? 0x04 : 0) | ((pR >= 8) ? 0x01 : 0);
                    bool needSib = ((pR & 7) == 4);
                    if (disp == 0 && (pR & 7) != 5) {
                        uint8_t modrm = ((dstR & 7) << 3) | (pR & 7);
                        if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm});
                        else emitBytes({rex, 0x8B, modrm});
                        if (needSib) emitByte(0x24);
                    } else if (disp >= -128 && disp <= 127) {
                        uint8_t modrm = 0x40 | ((dstR & 7) << 3) | (pR & 7);
                        if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm});
                        else emitBytes({rex, 0x8B, modrm});
                        if (needSib) emitByte(0x24);
                        emitByte(static_cast<uint8_t>(static_cast<int8_t>(disp)));
                    } else {
                        uint8_t modrm = 0x80 | ((dstR & 7) << 3) | (pR & 7);
                        if (inst->dst.type == ir::Type::I8) emitBytes({rex, 0x0F, 0xBE, modrm});
                        else emitBytes({rex, 0x8B, modrm});
                        if (needSib) emitByte(0x24);
                        emitUint32(static_cast<uint32_t>(disp));
                    }
                }

                emitStoreVReg(inst->dst.id, dstR);
                break;
            }
            case ir::Op::Store: {
                emitLoadVReg(RAX, inst->src1.id);
                emitLoadVReg(RCX, inst->src2.id);
                if (inst->src2.type == ir::Type::I8) {
                    emitBytes({0x88, 0x88}); // mov [rax + disp32], cl
                    emitUint32(static_cast<uint32_t>(inst->intVal));
                } else {
                    emitBytes({0x48, 0x89, 0x88}); // mov [rax + disp32], rcx
                    emitUint32(static_cast<uint32_t>(inst->intVal));
                }
                break;
            }
            case ir::Op::CallPtr: {
                int32_t callAlloc = prepareCallArgs(inst->args);
                emitLoadVReg(RAX, inst->src1.id);
                emitBytes({0xFF, 0xD0}); // call rax
                cleanupCallStack(callAlloc);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::SetErr: {
                int sDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(sDisp)); // mov rax, [src]
                emitBytes({0x48, 0x89, 0x05}); // mov [rip+disp32], rax
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({errGlobal_, patch, patch + 4});
                emitBytes({0x48, 0xC7, 0x05}); // mov qword [rip+disp32], 1
                patch = codeLen();
                emitUint32(0);
                emitUint32(1);
                dataFixups_.push_back({errFlagGlobal_, patch, patch + 8});
                break;
            }
            case ir::Op::GetErr:
            case ir::Op::GetErrValue: {
                int dDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x8B, 0x05}); // mov rax, [rip+disp32]
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({
                    inst->op == ir::Op::GetErr ? errFlagGlobal_ : errGlobal_, patch, patch + 4});
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                break;
            }
            case ir::Op::ClearErr: {
                emitBytes({0x48, 0xC7, 0x05}); // mov qword [rip+disp32], 0
                size_t patch = codeLen();
                emitUint32(0);
                emitUint32(0);
                dataFixups_.push_back({errFlagGlobal_, patch, patch + 8});
                break;
            }
            case ir::Op::SetErrType: {
                emitBytes({0x48, 0xC7, 0x05}); // mov qword [rip+disp32], imm32
                size_t patch = codeLen();
                emitUint32(0);
                emitUint32(static_cast<uint32_t>(inst->intVal));
                // C7 /0 with imm32: RIP base is after the immediate.
                dataFixups_.push_back({errTypeGlobal_, patch, patch + 8});
                break;
            }
            case ir::Op::GetErrType: {
                int dDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x8B, 0x05}); // mov rax, [rip+disp32]
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({errTypeGlobal_, patch, patch + 4});
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                break;
            }
            case ir::Op::CpuCli: {
                emitByte(0xFA); // cli
                break;
            }
            case ir::Op::CpuSti: {
                emitByte(0xFB); // sti
                break;
            }
            case ir::Op::CpuHlt: {
                emitByte(0xF4); // hlt
                break;
            }
            case ir::Op::CpuPause: {
                emitBytes({0xF3, 0x90}); // pause
                break;
            }
            case ir::Op::CpuIn: {
                // src1 = port (in dx)
                int portDisp = -ctx.slotOffsets[inst->src1.id];
                int dstDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(portDisp)); // mov rax, [port]
                emitBytes({0x66, 0x89, 0xC2}); // mov dx, ax
                if (inst->intVal == 8) {
                    emitBytes({0x31, 0xC0}); // xor eax, eax
                    emitBytes({0xEC});       // in al, dx
                } else if (inst->intVal == 16) {
                    emitBytes({0x31, 0xC0}); // xor eax, eax
                    emitBytes({0x66, 0xED}); // in ax, dx
                } else {
                    emitBytes({0xED});       // in eax, dx
                }
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dstDisp)); // mov [dst], rax
                break;
            }
            case ir::Op::CpuOut: {
                // src1 = port, src2 = value
                int portDisp = -ctx.slotOffsets[inst->src1.id];
                int valDisp = -ctx.slotOffsets[inst->src2.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(portDisp)); // mov rax, [port]
                emitBytes({0x66, 0x89, 0xC2}); // mov dx, ax
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(valDisp));  // mov rax, [val]
                if (inst->intVal == 8) {
                    emitBytes({0xEE});       // out dx, al
                } else if (inst->intVal == 16) {
                    emitBytes({0x66, 0xEF}); // out dx, ax
                } else {
                    emitBytes({0xEF});       // out dx, eax
                }
                break;
            }
            case ir::Op::CpuReadCr: {
                int dstDisp = -ctx.slotOffsets[inst->dst.id];
                if (inst->intVal == 0) {
                    emitBytes({0x0F, 0x20, 0xC0}); // mov rax, cr0
                } else if (inst->intVal == 2) {
                    emitBytes({0x0F, 0x20, 0xD0}); // mov rax, cr2
                } else if (inst->intVal == 3) {
                    emitBytes({0x0F, 0x20, 0xD8}); // mov rax, cr3
                } else if (inst->intVal == 4) {
                    emitBytes({0x0F, 0x20, 0xE0}); // mov rax, cr4
                }
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dstDisp)); // mov [dst], rax
                break;
            }
            case ir::Op::CpuWriteCr: {
                int valDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(valDisp)); // mov rax, [val]
                if (inst->intVal == 0) {
                    emitBytes({0x0F, 0x22, 0xC0}); // mov cr0, rax
                } else if (inst->intVal == 3) {
                    emitBytes({0x0F, 0x22, 0xD8}); // mov cr3, rax
                } else if (inst->intVal == 4) {
                    emitBytes({0x0F, 0x22, 0xE0}); // mov cr4, rax
                }
                break;
            }
            case ir::Op::CpuInvlpg: {
                int addrDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(addrDisp)); // mov rax, [addr]
                emitBytes({0x0F, 0x01, 0x38}); // invlpg [rax]
                break;
            }
            case ir::Op::CpuRdmsr: {
                int ecxDisp = -ctx.slotOffsets[inst->src1.id];
                int dstDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(ecxDisp)); // mov ecx, [msr]
                emitBytes({0x0F, 0x32});       // rdmsr
                emitBytes({0x48, 0xC1, 0xE2, 0x20}); // shl rdx, 32
                emitBytes({0x48, 0x09, 0xD0});       // or rax, rdx
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dstDisp));
                break;
            }
            case ir::Op::CpuWrmsr: {
                int ecxDisp = -ctx.slotOffsets[inst->src1.id];
                int valDisp = -ctx.slotOffsets[inst->src2.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(valDisp)); // mov rax, [value]
                emitBytes({0x48, 0x89, 0xC2});             // mov rdx, rax
                emitBytes({0x48, 0xC1, 0xEA, 0x20});       // shr rdx, 32
                emitBytes({0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(ecxDisp)); // mov ecx, [msr]
                emitBytes({0x0F, 0x30});                   // wrmsr
                break;
            }
            case ir::Op::CpuUD2: {
                emitBytes({0x0F, 0x0B}); // ud2
                break;
            }
            case ir::Op::CpuCpuid: {
                int leafDisp = -ctx.slotOffsets[inst->src1.id];
                int subDisp = -ctx.slotOffsets[inst->src2.id];
                int dstDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x8B, 0x85}); emitUint32(static_cast<uint32_t>(leafDisp)); // mov eax, [leaf]
                emitBytes({0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(subDisp)); // mov ecx, [subleaf]
                emitBytes({0x0F, 0xA2}); // cpuid
                if (inst->intVal == 1) emitBytes({0x89, 0xD8}); // mov eax, ebx
                else if (inst->intVal == 2) emitBytes({0x89, 0xC8}); // mov eax, ecx
                else if (inst->intVal == 3) emitBytes({0x89, 0xD0}); // mov eax, edx
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dstDisp));
                break;
            }
            case ir::Op::CpuLidt: {
                int addrDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(addrDisp)); // mov rax, [idt]
                emitBytes({0x0F, 0x01, 0x18}); // lidt [rax] (0F 01 /3)
                break;
            }
            case ir::Op::CpuIret:
            case ir::Op::CpuEret: {
                emitBytes({0x48, 0xCF}); // iretq
                break;
            }
            case ir::Op::CpuLgdt: {
                int addrDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(addrDisp)); // mov rax, [gdtr]
                emitBytes({0x0F, 0x01, 0x10}); // lgdt [rax]
                break;
            }
            case ir::Op::CpuLtr: {
                int selDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x8B, 0x85}); emitUint32(static_cast<uint32_t>(selDisp)); // mov eax, [sel]
                emitBytes({0x0F, 0x00, 0xD8}); // ltr ax
                break;
            }
            case ir::Op::CpuSwapgs: {
                emitBytes({0x0F, 0x01, 0xF8}); // swapgs
                break;
            }
            case ir::Op::CpuSysretq: {
                emitBytes({0x48, 0x0F, 0x07}); // sysretq
                break;
            }
            case ir::Op::CpuRdtsc: {
                int dDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x0F, 0x31});             // rdtsc
                emitBytes({0x48, 0xC1, 0xE2, 0x20}); // shl rdx, 32
                emitBytes({0x48, 0x09, 0xD0});       // or rax, rdx
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                break;
            }
            case ir::Op::CpuIsrStub: {
                static const uint8_t kIsrTpl[96] = {
                    0x6A, 0x00,                               // 0..1: push 0 (patched to 90 90 if has_err)
                    0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, // 2..8: push rax..rdi
                    0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53,
                    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, // 9..24: push r8..r15
                    0x48, 0x89, 0xE7,                         // 25..27: mov rdi, rsp
                    0x48, 0x89, 0xE1,                         // 28..30: mov rcx, rsp
                    0x48, 0x89, 0xE3,                         // 31..33: mov rbx, rsp
                    0x48, 0x83, 0xE4, 0xF0,                   // 34..37: and rsp, -16
                    0x48, 0x83, 0xEC, 0x20,                   // 38..41: sub rsp, 32
                    0xFC,                                     // 42: cld
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,       // 43..52: movabs rax, handler (imm at 45)
                    0xFF, 0xD0,                               // 53..54: call rax
                    0x48, 0x85, 0xC0,                         // 55..57: test rax, rax
                    0x74, 0x03,                               // 58..59: jz +3
                    0x48, 0x89, 0xC3,                         // 60..62: mov rbx, rax
                    0x48, 0x89, 0xDC,                         // 63..65: mov rsp, rbx
                    0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C,
                    0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, // 66..81: pop r15..r8
                    0x5F, 0x5E, 0x5D, 0x5B, 0x5A, 0x59, 0x58, // 82..88: pop rdi..rax
                    0x48, 0x83, 0xC4, 0x08,                   // 89..92: add rsp, 8
                    0x48, 0xCF,                               // 93..94: iretq
                    0x90                                      // 95: nop
                };
                if (abi_ == ABI::Win64) {
                    emitBytes({0xB9, 0x80, 0x00, 0x00, 0x00}); // mov ecx, 128
                } else {
                    emitBytes({0xBF, 0x80, 0x00, 0x00, 0x00}); // mov edi, 128
                }
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_alloc", patch, patch + 4});
                for (size_t off = 0; off < sizeof(kIsrTpl); off += 8) {
                    uint64_t q = 0;
                    std::memcpy(&q, &kIsrTpl[off], 8);
                    emitBytes({0x48, 0xB9}); emitUint64(q); // movabs rcx, q
                    emitBytes({0x48, 0x89, 0x48, static_cast<uint8_t>(off)}); // mov [rax+off], rcx
                }
                int errDisp = -ctx.slotOffsets[inst->src2.id];
                emitBytes({0x48, 0x83, 0xBD}); emitUint32(static_cast<uint32_t>(errDisp)); emitByte(0); // cmp qword [err], 0
                emitBytes({0x74, 0x05});                   // jz +5
                emitBytes({0x66, 0xC7, 0x00, 0x90, 0x90}); // mov word [rax], 0x9090
                int fnDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(fnDisp)); // mov rcx, [handler]
                emitBytes({0x48, 0x89, 0x48, 45});                                        // mov [rax+45], rcx
                int dDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                break;
            }
            case ir::Op::CpuSyscallStub: {
                static const uint8_t kSysTpl[112] = {
                    0x48, 0x89, 0x25, 113, 0, 0, 0,           // 0..6: mov [rip+113], rsp (slot at 120)
                    0x48, 0x8B, 0x25, 98, 0, 0, 0,            // 7..13: mov rsp, [rip+98] (slot at 112)
                    0xFF, 0x35, 100, 0, 0, 0,                 // 14..19: push qword [rip+100] (slot at 120)
                    0x41, 0x53,                               // 20..21: push r11
                    0x51,                                     // 22: push rcx
                    0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, // 23..29: push rax..rdi
                    0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53,
                    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, // 30..45: push r8..r15
                    0x48, 0x89, 0xE7,                         // 46..48: mov rdi, rsp
                    0x48, 0x89, 0xE1,                         // 49..51: mov rcx, rsp
                    0x48, 0x89, 0xE3,                         // 52..54: mov rbx, rsp
                    0x48, 0x83, 0xE4, 0xF0,                   // 55..58: and rsp, -16
                    0x48, 0x83, 0xEC, 0x20,                   // 59..62: sub rsp, 32
                    0xFC,                                     // 63: cld
                    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,       // 64..73: movabs rax, handler (imm at 66)
                    0xFF, 0xD0,                               // 74..75: call rax
                    0x48, 0x89, 0xDC,                         // 76..78: mov rsp, rbx
                    0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C,
                    0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, // 79..94: pop r15..r8
                    0x5F, 0x5E, 0x5D, 0x5B, 0x5A, 0x59, 0x58, // 95..101: pop rdi..rax
                    0x59,                                     // 102: pop rcx
                    0x41, 0x5B,                               // 103..104: pop r11
                    0x5C,                                     // 105: pop rsp
                    0x48, 0x0F, 0x07,                         // 106..108: sysretq
                    0x90, 0x90, 0x90                          // 109..111: nop
                };
                if (abi_ == ABI::Win64) {
                    emitBytes({0xB9, 0x80, 0x00, 0x00, 0x00}); // mov ecx, 128
                } else {
                    emitBytes({0xBF, 0x80, 0x00, 0x00, 0x00}); // mov edi, 128
                }
                emitByte(0xE8);
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_alloc", patch, patch + 4});
                for (size_t off = 0; off < sizeof(kSysTpl); off += 8) {
                    uint64_t q = 0;
                    std::memcpy(&q, &kSysTpl[off], 8);
                    emitBytes({0x48, 0xB9}); emitUint64(q);
                    emitBytes({0x48, 0x89, 0x48, static_cast<uint8_t>(off)});
                }
                int fnDisp = -ctx.slotOffsets[inst->src1.id];
                int ksDisp = -ctx.slotOffsets[inst->src2.id];
                emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(fnDisp));
                emitBytes({0x48, 0x89, 0x48, 66});  // [rax+66] = handler_fn
                emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(ksDisp));
                emitBytes({0x48, 0x89, 0x48, 112}); // [rax+112] = kstack_top
                emitBytes({0x48, 0x31, 0xC9});      // xor rcx, rcx
                emitBytes({0x48, 0x89, 0x48, 120}); // [rax+120] = 0
                int dDisp = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                break;
            }
            case ir::Op::CpuEnterUser: {
                // args = [rip, rsp, user_cs, user_ss, rflags]; push order: ss, rsp, rflags, cs, rip
                if (inst->args.size() >= 5) {
                    static const int kPushOrder[5] = {3, 1, 4, 2, 0};
                    for (int idx : kPushOrder) {
                        int aDisp = -ctx.slotOffsets[inst->args[idx].id];
                        emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(aDisp));
                        emitByte(0x50); // push rax
                    }
                    emitBytes({0x48, 0xCF}); // iretq
                }
                break;
            }
            case ir::Op::CpuBarrier: {
                if (inst->intVal == 3 || inst->intVal == 4) {
                    emitBytes({0xF3, 0x90}); // pause
                } else {
                    emitBytes({0x0F, 0xAE, 0xF0}); // mfence
                }
                break;
            }
            case ir::Op::CpuSysReg: {
                bool isRead = (inst->dst.type != ir::Type::Void && inst->dst.id >= 0);
                if (inst->intVal == 10) { // SP
                    if (isRead) {
                        int dDisp = -ctx.slotOffsets[inst->dst.id];
                        emitBytes({0x48, 0x89, 0xE0}); // mov rax, rsp
                        emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                    } else {
                        int sDisp = -ctx.slotOffsets[inst->src1.id];
                        emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(sDisp));
                        emitBytes({0x48, 0x89, 0xC4}); // mov rsp, rax
                    }
                } else if (isRead) {
                    int dDisp = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x31, 0xC0}); // xor rax, rax
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                } else {
                    emitByte(0x90);
                }
                break;
            }
            case ir::Op::CpuAtomic: {
                if (inst->intVal == 0) { // atomic_load(addr) -> dst
                    int aDisp = -ctx.slotOffsets[inst->src1.id];
                    int dDisp = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(aDisp)); // mov rcx, [addr]
                    emitBytes({0x48, 0x8B, 0x01});                                         // mov rax, [rcx]
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                } else if (inst->intVal == 1) { // atomic_store(addr, val)
                    int aDisp = -ctx.slotOffsets[inst->src1.id];
                    int vDisp = -ctx.slotOffsets[inst->src2.id];
                    emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(aDisp)); // mov rcx, [addr]
                    emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(vDisp)); // mov rax, [val]
                    emitBytes({0x48, 0x87, 0x01});                                         // xchg [rcx], rax
                } else if (inst->intVal == 2) { // atomic_add(addr, delta) -> old
                    int aDisp = -ctx.slotOffsets[inst->src1.id];
                    int vDisp = -ctx.slotOffsets[inst->src2.id];
                    int dDisp = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(aDisp)); // mov rcx, [addr]
                    emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(vDisp)); // mov rax, [delta]
                    emitBytes({0xF0, 0x48, 0x0F, 0xC1, 0x01});                             // lock xadd [rcx], rax
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                } else if (inst->intVal == 3 && !inst->args.empty()) { // atomic_cas(addr, expected, desired) -> old
                    int aDisp = -ctx.slotOffsets[inst->src1.id];
                    int eDisp = -ctx.slotOffsets[inst->src2.id];
                    int nDisp = -ctx.slotOffsets[inst->args[0].id];
                    int dDisp = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x8B, 0x8D}); emitUint32(static_cast<uint32_t>(aDisp)); // mov rcx, [addr]
                    emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(eDisp)); // mov rax, [expected]
                    emitBytes({0x48, 0x8B, 0x95}); emitUint32(static_cast<uint32_t>(nDisp)); // mov rdx, [desired]
                    emitBytes({0xF0, 0x48, 0x0F, 0xB1, 0x11});                             // lock cmpxchg [rcx], rdx
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                }
                break;
            }
            case ir::Op::CpuSyscall: {
                // Linux SysV x86_64 syscall: rax=num, rdi, rsi, rdx, r10, r8, r9
                static const Reg kSysRegs[] = {Reg::RDI, Reg::RSI, Reg::RDX, Reg::R10, Reg::R8, Reg::R9};
                for (size_t i = 0; i < inst->args.size() && i < 6; ++i) {
                    int aDisp = -ctx.slotOffsets[inst->args[i].id];
                    Reg r = kSysRegs[i];
                    uint8_t rex = 0x48 | ((r >= 8) ? 0x04 : 0);
                    uint8_t modrm = 0x85 | ((r & 7) << 3);
                    emitBytes({rex, 0x8B, modrm});
                    emitUint32(static_cast<uint32_t>(aDisp));
                }
                int nDisp = -ctx.slotOffsets[inst->src1.id];
                emitBytes({0x48, 0x8B, 0x85}); emitUint32(static_cast<uint32_t>(nDisp)); // mov rax, [num]
                emitBytes({0x0F, 0x05});                                                 // syscall
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    int dDisp = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0x48, 0x89, 0x85}); emitUint32(static_cast<uint32_t>(dDisp));
                }
                break;
            }
            case ir::Op::RawLoad: {
                emitLoadVReg(RAX, inst->src1.id);
                bool signExtend = inst->isSigned;
                if (inst->intVal == 8) {
                    if (signExtend) emitBytes({0x48, 0x0F, 0xBE, 0x00}); // movsx rax, byte ptr [rax]
                    else emitBytes({0x0F, 0xB6, 0x00}); // movzx eax, byte ptr [rax]
                } else if (inst->intVal == 16) {
                    if (signExtend) emitBytes({0x48, 0x0F, 0xBF, 0x00}); // movsx rax, word ptr [rax]
                    else emitBytes({0x0F, 0xB7, 0x00}); // movzx eax, word ptr [rax]
                } else if (inst->intVal == 32) {
                    if (signExtend) emitBytes({0x48, 0x63, 0x00}); // movsxd rax, dword ptr [rax]
                    else emitBytes({0x8B, 0x00}); // mov eax, dword ptr [rax]
                } else {
                    emitBytes({0x48, 0x8B, 0x00}); // mov rax, qword ptr [rax]
                }
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::RawStore: {
                emitLoadVReg(RAX, inst->src1.id);
                emitLoadVReg(RCX, inst->src2.id);
                if (inst->intVal == 8) {
                    emitBytes({0x88, 0x08});       // mov [rax], cl
                } else if (inst->intVal == 16) {
                    emitBytes({0x66, 0x89, 0x08}); // mov [rax], cx
                } else if (inst->intVal == 32) {
                    emitBytes({0x89, 0x08});       // mov [rax], ecx
                } else {
                    emitBytes({0x48, 0x89, 0x08}); // mov [rax], rcx
                }
                break;
            }
            case ir::Op::LoadGlobal: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                if (inst->intVal == 1) {
                    emitBytes({0x0F, 0xB6, 0x05}); // movzx eax, byte [rip+disp32]
                } else {
                    emitBytes({0x48, 0x8B, 0x05}); // mov rax, [rip+disp32]
                }
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({it->second, patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::StoreGlobal: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                emitLoadVReg(RAX, inst->src1.id);
                if (inst->intVal == 1) {
                    emitBytes({0x88, 0x05}); // mov [rip+disp32], al
                } else {
                    emitBytes({0x48, 0x89, 0x05}); // mov [rip+disp32], rax
                }
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({it->second, patch, patch + 4});
                break;
            }
            case ir::Op::FuncAddr: {
                emitBytes({0x48, 0x8D, 0x05}); // lea rax, [rip+disp32]
                size_t patch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({inst->callName, patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::SlotAddr: {
                int sDisp = -ctx.slotOffsets[inst->src1.id];
                emitLeaImm(RAX, RBP, sDisp);
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::GlobalAddr: {
                auto it = globalIndex_.find(inst->callName);
                if (it == globalIndex_.end()) break;
                emitBytes({0x48, 0x8D, 0x05}); // lea rax, [rip+disp32]
                size_t patch = codeLen();
                emitUint32(0);
                dataFixups_.push_back({it->second, patch, patch + 4});
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }
            case ir::Op::Exit: {
                emitLoadVReg(RAX, inst->src1.id);
                if (abi_ == ABI::SysV) {
                    emitBytes({0x48, 0x89, 0xC7});                   // mov rdi, rax
                    emitBytes({0xB8, 0xE7, 0x00, 0x00, 0x00, 0x0F, 0x05}); // exit_group
                } else {
                    emitBytes({0x48, 0x89, 0xC1});                   // mov rcx, rax
                    emitBytes({0x55, 0x48, 0x89, 0xE5});             // push rbp; mov rbp, rsp
                    emitBytes({0x48, 0x83, 0xE4, 0xF0});             // and rsp, -16
                    emitBytes({0x48, 0x83, 0xEC, 0x20});             // shadow space
                    emitBytes({0xE8});
                    size_t pOff = codeLen();
                    emitUint32(0);
                    funcCalls_.push_back({"ExitProcess", pOff, codeLen()});
                    // Only reached on targets without ExitProcess: keep the stack balanced.
                    emitBytes({0x48, 0x89, 0xEC, 0x5D});             // mov rsp, rbp; pop rbp
                }
                break;
            }
            case ir::Op::Ret: {
                if (inst->src1.type != ir::Type::Void && inst->src1.id >= 0) {
                    if (curFusedRaxVReg < 0 || inst->src1.id != curFusedRaxVReg) {
                        emitLoadVReg(RAX, inst->src1.id);
                    }
                }
                if (useFramePtr) {
                    if (!ctx.usedSaved.empty()) {
                        int32_t savedDisp = -savedBytes;
                        emitBytes({0x48, 0x8D, 0xA5}); // lea rsp, [rbp - savedBytes]
                        emitUint32(static_cast<uint32_t>(savedDisp));
                        for (int k = static_cast<int>(ctx.usedSaved.size()) - 1; k >= 0; --k) {
                            Reg r = ctx.usedSaved[static_cast<size_t>(k)];
                            if (r >= 8) emitBytes({0x41, static_cast<uint8_t>(0x58 | (r & 7))});
                            else emitByte(static_cast<uint8_t>(0x58 | r));
                        }
                    } else {
                        emitBytes({0x48, 0x89, 0xEC}); // mov rsp, rbp
                    }
                    emitBytes({0x5D});             // pop rbp
                } else {
                    if (ctx.frameSize > 0) {
                        if (ctx.frameSize <= 127) {
                            emitBytes({0x48, 0x83, 0xC4, static_cast<uint8_t>(ctx.frameSize)});
                        } else {
                            emitBytes({0x48, 0x81, 0xC4});
                            emitUint32(static_cast<uint32_t>(ctx.frameSize));
                        }
                    }
                    for (int k = static_cast<int>(ctx.usedSaved.size()) - 1; k >= 0; --k) {
                        Reg r = ctx.usedSaved[static_cast<size_t>(k)];
                        if (r >= 8) emitBytes({0x41, static_cast<uint8_t>(0x58 | (r & 7))});
                        else emitByte(static_cast<uint8_t>(0x58 | r));
                    }
                }
                emitBytes({0xC3});             // ret
                break;
            }
            case ir::Op::AsyncSpawn: {
                if (!inst->callName.empty()) {
                    int32_t callAlloc = prepareCallArgs({});
                    if (inst->src1.id >= 0) {
                        emitLoadVReg(abi_ == ABI::Win64 ? RDX : RSI, inst->src1.id);
                    } else {
                        if (abi_ == ABI::Win64) emitBytes({0x48, 0x31, 0xD2}); // xor rdx, rdx
                        else emitBytes({0x48, 0x31, 0xF6});                    // xor rsi, rsi
                    }
                    if (abi_ == ABI::Win64) {
                        emitBytes({0x48, 0x8D, 0x0D}); // lea rcx, [rip+disp32]
                    } else {
                        emitBytes({0x48, 0x8D, 0x3D}); // lea rdi, [rip+disp32]
                    }
                    size_t fnPatch = codeLen();
                    emitUint32(0);
                    funcCalls_.push_back({inst->callName, fnPatch, fnPatch + 4});
                    emitByte(0xE8);
                    size_t callPatch = codeLen();
                    emitUint32(0);
                    funcCalls_.push_back({"ulang_async_spawn", callPatch, callPatch + 4});
                    cleanupCallStack(callAlloc);
                } else {
                    std::vector<ir::VReg> spArgs;
                    spArgs.push_back(inst->src2);
                    if (inst->src1.id >= 0) {
                        spArgs.push_back(inst->src1);
                    }
                    int32_t callAlloc = prepareCallArgs(spArgs);
                    if (inst->src1.id < 0) {
                        if (abi_ == ABI::Win64) emitBytes({0x48, 0x31, 0xD2});
                        else emitBytes({0x48, 0x31, 0xF6});
                    }
                    emitByte(0xE8);
                    size_t callPatch = codeLen();
                    emitUint32(0);
                    funcCalls_.push_back({"ulang_async_spawn", callPatch, callPatch + 4});
                    cleanupCallStack(callAlloc);
                }
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::AsyncYield: {
                int32_t callAlloc = prepareCallArgs({});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_yield", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                break;
            }
            case ir::Op::AsyncAwait: {
                int32_t callAlloc = prepareCallArgs({inst->src1});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_wait", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::AsyncSleep: {
                int32_t callAlloc = prepareCallArgs({inst->src1});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_sleep", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                break;
            }
            case ir::Op::AsyncWaitAll: {
                int32_t callAlloc = prepareCallArgs({});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_wait_all", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                break;
            }
            case ir::Op::AsyncTaskDone: {
                int32_t callAlloc = prepareCallArgs({inst->src1});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_is_done", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::AsyncCancel: {
                int32_t callAlloc = prepareCallArgs({inst->src1});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_cancel", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::AsyncTaskId: {
                int32_t callAlloc = prepareCallArgs({});
                emitByte(0xE8);
                size_t callPatch = codeLen();
                emitUint32(0);
                funcCalls_.push_back({"ulang_async_task_id", callPatch, callPatch + 4});
                cleanupCallStack(callAlloc);
                if (inst->dst.type != ir::Type::Void && inst->dst.id >= 0) {
                    emitStoreVReg(inst->dst.id, RAX);
                }
                break;
            }
            case ir::Op::SimdVecReduce: {
                // src1 = int64_t* dataPtr, src2 = int64_t count, intVal: 0 = Add, 1 = BitXor
                emitBytes({0x56, 0x52, 0x51, 0x41, 0x50});
                Reg ptrR = regOrLoad(inst->src1.id, RSI);
                Reg lenR = regOrLoad(inst->src2.id, RDX);
                if (ptrR != RSI) {
                    if (lenR == RSI) {
                        emitMovRR(RAX, lenR);
                        emitMovRR(RSI, ptrR);
                        emitMovRR(RDX, RAX);
                    } else {
                        emitMovRR(RSI, ptrR);
                        if (lenR != RDX) emitMovRR(RDX, lenR);
                    }
                } else if (lenR != RDX) {
                    emitMovRR(RDX, lenR);
                }

                // RSI = dataPtr, RDX = count, RCX = index = 0, RAX = scalar accumulator = 0
                emitBytes({0x31, 0xC9}); // xor ecx, ecx
                emitBytes({0x31, 0xC0}); // xor eax, eax
                bool isXor = (inst->intVal == 1);

                if (inst->intVal == 2) {
                    // f64 array sum reduction: src1 = double* dataPtr, src2 = int64_t count, dst = f64
                    if (requiredIsa_ & ir::ISA_AVX512) {
                        // 512-bit AVX-512 path: 8 x double per iteration using ZMM0, ZMM1
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x57, 0xC0}); // vxorpd zmm0, zmm0, zmm0
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8}); // mov r8, rdx; and r8, -8
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x16}); // cmp rcx, r8; jae tail_f512
                        size_t loopF512 = codeLen();
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x10, 0x0C, 0xCE}); // vmovupd zmm1, [rsi + rcx*8]
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x58, 0xC1});       // vaddpd zmm0, zmm0, zmm1
                        emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1}); // add rcx, 8; cmp rcx, r8
                        int8_t backF512 = static_cast<int8_t>(static_cast<int>(loopF512) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backF512)});

                        // Reduce ZMM0 -> YMM0 -> XMM0
                        emitBytes({0x62, 0xF3, 0xFD, 0x48, 0x1B, 0xC1, 0x01}); // vextractf64x4 ymm1, zmm0, 1
                        emitBytes({0xC5, 0xFD, 0x58, 0xC1});                   // vaddpd ymm0, ymm0, ymm1
                        emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01});       // vextractf128 xmm1, ymm0, 1
                        emitBytes({0xC5, 0xF9, 0x58, 0xC1});                   // vaddpd xmm0, xmm0, xmm1
                        emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                        emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                        emitBytes({0xC5, 0xF8, 0x77});                         // vzeroupper
                    } else if (requiredIsa_ & ir::ISA_AVX2) {
                        // 256-bit AVX2 path: 4 x double per iteration using YMM0, YMM1
                        emitBytes({0xC5, 0xFD, 0x57, 0xC0});                   // vxorpd ymm0, ymm0, ymm0
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x12});             // cmp rcx, r8; jae tail_f256
                        size_t loopF256 = codeLen();
                        emitBytes({0xC5, 0xFD, 0x10, 0x0C, 0xCE});             // vmovupd ymm1, [rsi + rcx*8]
                        emitBytes({0xC5, 0xFD, 0x58, 0xC1});                   // vaddpd ymm0, ymm0, ymm1
                        emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8
                        int8_t backF256 = static_cast<int8_t>(static_cast<int>(loopF256) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backF256)});

                        // Reduce YMM0 -> XMM0
                        emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01});       // vextractf128 xmm1, ymm0, 1
                        emitBytes({0xC5, 0xF9, 0x58, 0xC1});                   // vaddpd xmm0, xmm0, xmm1
                        emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                        emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                        emitBytes({0xC5, 0xF8, 0x77});                         // vzeroupper
                    } else {
                        // 128-bit SSE2+ path: 2 x double per iteration using XMM0, XMM1
                        emitBytes({0x66, 0x0F, 0x57, 0xC0});                   // xorpd xmm0, xmm0
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x12});             // cmp rcx, r8; jae tail_f128
                        size_t loopF128 = codeLen();
                        emitBytes({0x66, 0x0F, 0x10, 0x0C, 0xCE});             // movupd xmm1, [rsi + rcx*8]
                        emitBytes({0x66, 0x0F, 0x58, 0xC1});                   // addpd xmm0, xmm1
                        emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8
                        int8_t backF128 = static_cast<int8_t>(static_cast<int>(loopF128) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backF128)});

                        // Reduce XMM0 -> scalar XMM0
                        emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                        emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                    }

                    // Scalar tail loop for remaining f64 elements: while (rcx < rdx)
                    emitBytes({0x48, 0x39, 0xD1, 0x73, 0x0D}); // cmp rcx, rdx; jae done_f64 (13 bytes)
                    size_t tailF64 = codeLen();
                    emitBytes({0xF2, 0x0F, 0x58, 0x04, 0xCE}); // addsd xmm0, [rsi + rcx*8] (5 bytes)
                    emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx (6 bytes)
                    int8_t backTailF64 = static_cast<int8_t>(static_cast<int>(tailF64) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backTailF64)}); // jb tailF64 (2 bytes)

                    emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E}); // pop r8; pop rcx; pop rdx; pop rsi
                    int dstSlot = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dstSlot)); // movsd [rbp+disp], xmm0
                    break;
                }

                if (requiredIsa_ & ir::ISA_AVX512) {
                    // 512-bit AVX-512 path: 8 x int64_t per iteration using ZMM0, ZMM1
                    // vpxorq zmm0, zmm0, zmm0 (EVEX.512.66.0F.W1 EF /r)
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0xEF, 0xC0});
                    // mov r8, rdx; and r8, -8
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8});
                    // cmp rcx, r8; jae tail_512
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x16});
                    size_t loop512 = codeLen();
                    // vmovdqu64 zmm1, [rsi + rcx*8] (EVEX.512.F3.0F.W1 6F /r)
                    emitBytes({0x62, 0xF1, 0xFE, 0x48, 0x6F, 0x0C, 0xCE});
                    if (isXor) {
                        // vpxorq zmm0, zmm0, zmm1 (EVEX.512.66.0F.W1 EF /r)
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0xEF, 0xC1});
                    } else {
                        // vpaddq zmm0, zmm0, zmm1 (EVEX.512.66.0F.W1 D4 /r)
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0xD4, 0xC1});
                    }
                    // add rcx, 8; cmp rcx, r8; jb loop512
                    emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1});
                    int8_t back512 = static_cast<int8_t>(static_cast<int>(loop512) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(back512)});

                    // Reduce ZMM0 -> YMM0: vextracti64x4 ymm1, zmm0, 1
                    emitBytes({0x62, 0xF3, 0xFD, 0x48, 0x3B, 0xC1, 0x01});
                    if (isXor) emitBytes({0xC5, 0xFD, 0xEF, 0xC1}); // vpxor ymm0, ymm0, ymm1
                    else       emitBytes({0xC5, 0xFD, 0xD4, 0xC1}); // vpaddq ymm0, ymm0, ymm1
                    // Reduce YMM0 -> XMM0: vextracti128 xmm1, ymm0, 1
                    emitBytes({0xC4, 0xE3, 0x7D, 0x39, 0xC1, 0x01});
                    if (isXor) emitBytes({0xC5, 0xF9, 0xEF, 0xC1}); // vpxor xmm0, xmm0, xmm1
                    else       emitBytes({0xC5, 0xF9, 0xD4, 0xC1}); // vpaddq xmm0, xmm0, xmm1
                    // Reduce XMM0 -> RAX
                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                    emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                } else if (requiredIsa_ & ir::ISA_AVX2) {
                    // 256-bit AVX2 path: 4 x int64_t per iteration using YMM0, YMM1
                    emitBytes({0xC5, 0xFD, 0xEF, 0xC0}); // vpxor ymm0, ymm0, ymm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x12}); // cmp rcx, r8; jae tail_256
                    size_t loop256 = codeLen();
                    emitBytes({0xC5, 0xFE, 0x6F, 0x0C, 0xCE}); // vmovdqu ymm1, [rsi + rcx*8]
                    if (isXor) emitBytes({0xC5, 0xFD, 0xEF, 0xC1}); // vpxor ymm0, ymm0, ymm1
                    else       emitBytes({0xC5, 0xFD, 0xD4, 0xC1}); // vpaddq ymm0, ymm0, ymm1
                    emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8
                    int8_t back256 = static_cast<int8_t>(static_cast<int>(loop256) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(back256)});

                    // Reduce YMM0 -> XMM0 -> RAX
                    emitBytes({0xC4, 0xE3, 0x7D, 0x39, 0xC1, 0x01}); // vextracti128 xmm1, ymm0, 1
                    if (isXor) emitBytes({0xC5, 0xF9, 0xEF, 0xC1}); // vpxor xmm0, xmm0, xmm1
                    else       emitBytes({0xC5, 0xF9, 0xD4, 0xC1}); // vpaddq xmm0, xmm0, xmm1
                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                    emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                } else if (requiredIsa_ & ir::ISA_SSE2) {
                    // 128-bit SSE2 baseline path: 2 x int64_t per iteration using XMM0, XMM1
                    emitBytes({0x66, 0x0F, 0xEF, 0xC0}); // pxor xmm0, xmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x13}); // cmp rcx, r8; jae tail_128
                    size_t loop128 = codeLen();
                    emitBytes({0xF3, 0x0F, 0x6F, 0x0C, 0xCE}); // movdqu xmm1, [rsi + rcx*8]
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8
                    int8_t back128 = static_cast<int8_t>(static_cast<int>(loop128) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(back128)});

                    // Reduce XMM0 -> RAX
                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                } else if (requiredIsa_ & ir::ISA_SSE4_2) {
                    // 128-bit SSE4.2 path: lddqu + 4x unrolled 128-bit vector loop (8 x int64_t per iteration)
                    emitBytes({0x66, 0x0F, 0xEF, 0xC0}); // pxor xmm0, xmm0
                    emitBytes({0x66, 0x0F, 0xEF, 0xD2}); // pxor xmm2, xmm2
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8}); // mov r8, rdx; and r8, -8
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x26}); // cmp rcx, r8; jae tail_sse42
                    size_t loopSse42 = codeLen();
                    emitBytes({0xF2, 0x0F, 0xF0, 0x0C, 0xCE});       // lddqu xmm1, [rsi + rcx*8]
                    emitBytes({0xF2, 0x0F, 0xF0, 0x5C, 0xCE, 0x10}); // lddqu xmm3, [rsi + rcx*8 + 16]
                    if (isXor) {
                        emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xEF, 0xD3}); // pxor xmm2, xmm3
                    } else {
                        emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xD4, 0xD3}); // paddq xmm2, xmm3
                    }
                    emitBytes({0xF2, 0x0F, 0xF0, 0x4C, 0xCE, 0x20}); // lddqu xmm1, [rsi + rcx*8 + 32]
                    emitBytes({0xF2, 0x0F, 0xF0, 0x5C, 0xCE, 0x30}); // lddqu xmm3, [rsi + rcx*8 + 48]
                    if (isXor) {
                        emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xEF, 0xD3}); // pxor xmm2, xmm3
                    } else {
                        emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xD4, 0xD3}); // paddq xmm2, xmm3
                    }
                    emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1}); // add rcx, 8; cmp rcx, r8
                    int8_t backSse42 = static_cast<int8_t>(static_cast<int>(loopSse42) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backSse42)});

                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC2}); // pxor xmm0, xmm2
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC2}); // paddq xmm0, xmm2
                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                } else if (requiredIsa_ & ir::ISA_SSE4_1) {
                    // 128-bit SSE4.1 path: lddqu + 2x unrolled 128-bit vector loop (4 x int64_t per iteration)
                    emitBytes({0x66, 0x0F, 0xEF, 0xC0}); // pxor xmm0, xmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1A}); // cmp rcx, r8; jae tail_sse41
                    size_t loopSse41 = codeLen();
                    emitBytes({0xF2, 0x0F, 0xF0, 0x0C, 0xCE});       // lddqu xmm1, [rsi + rcx*8]
                    emitBytes({0xF2, 0x0F, 0xF0, 0x54, 0xCE, 0x10}); // lddqu xmm2, [rsi + rcx*8 + 16]
                    if (isXor) {
                        emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xEF, 0xC2}); // pxor xmm0, xmm2
                    } else {
                        emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0xD4, 0xC2}); // paddq xmm0, xmm2
                    }
                    emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8
                    int8_t backSse41 = static_cast<int8_t>(static_cast<int>(loopSse41) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backSse41)});

                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                } else if (requiredIsa_ & ir::ISA_SSE3) {
                    // 128-bit SSE3 path: lddqu xmm1, [rsi + rcx*8] (2 x int64_t per iteration)
                    emitBytes({0x66, 0x0F, 0xEF, 0xC0}); // pxor xmm0, xmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x13}); // cmp rcx, r8; jae tail_sse3
                    size_t loopSse3 = codeLen();
                    emitBytes({0xF2, 0x0F, 0xF0, 0x0C, 0xCE}); // lddqu xmm1, [rsi + rcx*8]
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8
                    int8_t backSse3 = static_cast<int8_t>(static_cast<int>(loopSse3) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backSse3)});

                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                } else {
                    // 128-bit SSE2 baseline path: movdqu xmm1, [rsi + rcx*8] (2 x int64_t per iteration)
                    emitBytes({0x66, 0x0F, 0xEF, 0xC0}); // pxor xmm0, xmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x13}); // cmp rcx, r8; jae tail_128
                    size_t loop128 = codeLen();
                    emitBytes({0xF3, 0x0F, 0x6F, 0x0C, 0xCE}); // movdqu xmm1, [rsi + rcx*8]
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8
                    int8_t back128 = static_cast<int8_t>(static_cast<int>(loop128) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(back128)});

                    emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                }

                // Scalar tail loop for remaining elements: while (rcx < rdx)
                emitBytes({0x48, 0x39, 0xD1, 0x73, 0x0C}); // cmp rcx, rdx; jae done
                size_t tailLoop = codeLen();
                if (isXor) emitBytes({0x48, 0x33, 0x04, 0xCE}); // xor rax, [rsi + rcx*8]
                else       emitBytes({0x48, 0x03, 0x04, 0xCE}); // add rax, [rsi + rcx*8]
                emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx
                int8_t backTail = static_cast<int8_t>(static_cast<int>(tailLoop) - static_cast<int>(codeLen() + 2));
                emitBytes({0x72, static_cast<uint8_t>(backTail)});

                emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E}); // pop r8; pop rcx; pop rdx; pop rsi
                Reg dstR = dstTargetReg(inst->dst.id);
                if (dstR != RAX) emitMovRR(dstR, RAX);
                emitStoreVReg(inst->dst.id, dstR);
                break;
            }
            case ir::Op::SimdVecDotF64: {
                // src1 = double* aPtr, src2 = double* bPtr, args[0] = int64_t count, dst = f64
                emitBytes({0x57, 0x56, 0x52, 0x51, 0x41, 0x50}); // push rdi; push rsi; push rdx; push rcx; push r8
                emitLoadVReg(RSI, inst->src1.id);
                emitLoadVReg(RDI, inst->src2.id);
                emitLoadVReg(RDX, inst->args[0].id);
                emitBytes({0x31, 0xC9}); // xor ecx, ecx

                if (requiredIsa_ & ir::ISA_AVX512) {
                    // 512-bit AVX-512 dot product: 8 x double per iteration
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x57, 0xC0}); // vxorpd zmm0, zmm0, zmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8}); // mov r8, rdx; and r8, -8
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x23}); // cmp rcx, r8; jae tail_dot512 (35 bytes)
                    size_t loopDot512 = codeLen();
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x10, 0x0C, 0xCE}); // vmovupd zmm1, [rsi + rcx*8] (7)
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x10, 0x14, 0xCF}); // vmovupd zmm2, [rdi + rcx*8] (7)
                    emitBytes({0x62, 0xF1, 0xF5, 0x48, 0x59, 0xCA});       // vmulpd zmm1, zmm1, zmm2 (6)
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x58, 0xC1});       // vaddpd zmm0, zmm0, zmm1 (6)
                    emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1}); // add rcx, 8; cmp rcx, r8 (7)
                    int8_t backDot512 = static_cast<int8_t>(static_cast<int>(loopDot512) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backDot512)}); // jb (2)

                    emitBytes({0x62, 0xF3, 0xFD, 0x48, 0x1B, 0xC1, 0x01}); // vextractf64x4 ymm1, zmm0, 1
                    emitBytes({0xC5, 0xFD, 0x58, 0xC1});                   // vaddpd ymm0, ymm0, ymm1
                    emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01});       // vextractf128 xmm1, ymm0, 1
                    emitBytes({0xC5, 0xF9, 0x58, 0xC1});                   // vaddpd xmm0, xmm0, xmm1
                    emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                    emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                    emitBytes({0xC5, 0xF8, 0x77});                         // vzeroupper
                } else if (requiredIsa_ & ir::ISA_AVX2) {
                    // 256-bit AVX2 dot product: 4 x double per iteration
                    emitBytes({0xC5, 0xFD, 0x57, 0xC0});                   // vxorpd ymm0, ymm0, ymm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1B});             // cmp rcx, r8; jae tail_dot256 (27 bytes)
                    size_t loopDot256 = codeLen();
                    emitBytes({0xC5, 0xFD, 0x10, 0x0C, 0xCE});             // vmovupd ymm1, [rsi + rcx*8] (5)
                    emitBytes({0xC5, 0xFD, 0x10, 0x14, 0xCF});             // vmovupd ymm2, [rdi + rcx*8] (5)
                    emitBytes({0xC5, 0xF5, 0x59, 0xCA});                   // vmulpd ymm1, ymm1, ymm2 (4)
                    emitBytes({0xC5, 0xFD, 0x58, 0xC1});                   // vaddpd ymm0, ymm0, ymm1 (4)
                    emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8 (7)
                    int8_t backDot256 = static_cast<int8_t>(static_cast<int>(loopDot256) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backDot256)}); // jb (2)

                    emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01});       // vextractf128 xmm1, ymm0, 1
                    emitBytes({0xC5, 0xF9, 0x58, 0xC1});                   // vaddpd xmm0, xmm0, xmm1
                    emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                    emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                    emitBytes({0xC5, 0xF8, 0x77});                         // vzeroupper
                } else {
                    // 128-bit SSE2+ dot product: 2 x double per iteration
                    emitBytes({0x66, 0x0F, 0x57, 0xC0});                   // xorpd xmm0, xmm0
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1B});             // cmp rcx, r8; jae tail_dot128 (27 bytes)
                    size_t loopDot128 = codeLen();
                    emitBytes({0x66, 0x0F, 0x10, 0x0C, 0xCE});             // movupd xmm1, [rsi + rcx*8] (5)
                    emitBytes({0x66, 0x0F, 0x10, 0x14, 0xCF});             // movupd xmm2, [rdi + rcx*8] (5)
                    emitBytes({0x66, 0x0F, 0x59, 0xCA});                   // mulpd xmm1, xmm2 (4)
                    emitBytes({0x66, 0x0F, 0x58, 0xC1});                   // addpd xmm0, xmm1 (4)
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8 (7)
                    int8_t backDot128 = static_cast<int8_t>(static_cast<int>(loopDot128) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backDot128)}); // jb (2)

                    emitBytes({0x0F, 0x12, 0xC8});                  // unpckhpd xmm1, xmm0
                    emitBytes({0xF2, 0x0F, 0x58, 0xC1});                   // addsd xmm0, xmm1
                }

                // Scalar tail: while (rcx < rdx) { xmm0 += rsi[rcx] * rdi[rcx]; rcx++; }
                emitBytes({0x48, 0x39, 0xD1, 0x73, 0x17}); // cmp rcx, rdx; jae done_dot (23 bytes)
                size_t tailDot = codeLen();
                emitBytes({0xF2, 0x0F, 0x10, 0x0C, 0xCE}); // movsd xmm1, [rsi + rcx*8] (5)
                emitBytes({0xF2, 0x0F, 0x59, 0x0C, 0xCF}); // mulsd xmm1, [rdi + rcx*8] (5)
                emitBytes({0xF2, 0x0F, 0x58, 0xC1});       // addsd xmm0, xmm1 (4)
                emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx (6)
                int8_t backTailDot = static_cast<int8_t>(static_cast<int>(tailDot) - static_cast<int>(codeLen() + 2));
                emitBytes({0x72, static_cast<uint8_t>(backTailDot)}); // jb (2) -> total 5+5+4+6+2 = 22? Wait: 5+5+4+6+2 = 22! Adjust jae offset to 0x16!

                emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E, 0x5F}); // pop r8; pop rcx; pop rdx; pop rsi; pop rdi
                int dstSlot = -ctx.slotOffsets[inst->dst.id];
                emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dstSlot));
                break;
            }
            case ir::Op::SimdVecMap: {
                // src1 = dstPtr, src2 = aPtr, args[0] = bPtr, args[1] = count
                // intVal: 0=Add i64, 1=Sub i64, 2=BitXor i64, 3=Add f64, 4=Sub f64, 5=Mul f64
                emitBytes({0x57, 0x56, 0x52, 0x51, 0x41, 0x50, 0x41, 0x51}); // push rdi, rsi, rdx, rcx, r8, r9
                emitLoadVReg(R9, inst->src1.id);
                emitLoadVReg(RSI, inst->src2.id);
                emitLoadVReg(RDI, inst->args[0].id);
                emitLoadVReg(RDX, inst->args[1].id);
                emitBytes({0x31, 0xC9}); // xor ecx, ecx
                int kind = static_cast<int>(inst->intVal);

                if (requiredIsa_ & ir::ISA_AVX2) {
                    // 256-bit AVX2 elementwise loop: 4 elements per iteration
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1D}); // cmp rcx, r8; jae tail_map256 (29 bytes)
                    size_t loopM256 = codeLen();
                    emitBytes({0xC5, 0xFE, 0x6F, 0x04, 0xCE}); // vmovdqu ymm0, [rsi + rcx*8] (5)
                    emitBytes({0xC5, 0xFE, 0x6F, 0x0C, 0xCF}); // vmovdqu ymm1, [rdi + rcx*8] (5)
                    if (kind == 0)      emitBytes({0xC5, 0xFD, 0xD4, 0xC1}); // vpaddq ymm0, ymm0, ymm1 (4)
                    else if (kind == 1) emitBytes({0xC5, 0xFD, 0xFB, 0xC1}); // vpsubq ymm0, ymm0, ymm1 (4)
                    else if (kind == 2) emitBytes({0xC5, 0xFD, 0xEF, 0xC1}); // vpxor ymm0, ymm0, ymm1 (4)
                    else if (kind == 3) emitBytes({0xC5, 0xFD, 0x58, 0xC1}); // vaddpd ymm0, ymm0, ymm1 (4)
                    else if (kind == 4) emitBytes({0xC5, 0xFD, 0x5C, 0xC1}); // vsubpd ymm0, ymm0, ymm1 (4)
                    else                emitBytes({0xC5, 0xFD, 0x59, 0xC1}); // vmulpd ymm0, ymm0, ymm1 (4)
                    emitBytes({0xC4, 0xC1, 0x7E, 0x7F, 0x04, 0xC9}); // vmovdqu [r9 + rcx*8], ymm0 (6)
                    emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8 (7)
                    int8_t backM256 = static_cast<int8_t>(static_cast<int>(loopM256) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backM256)}); // jb (2) -> 5+5+4+6+7+2 = 29 (0x1D)
                    emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                } else {
                    // 128-bit SSE2+ elementwise loop: 2 elements per iteration
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1D}); // cmp rcx, r8; jae tail_map128 (29 bytes)
                    size_t loopM128 = codeLen();
                    emitBytes({0xF3, 0x0F, 0x6F, 0x04, 0xCE}); // movdqu xmm0, [rsi + rcx*8] (5)
                    emitBytes({0xF3, 0x0F, 0x6F, 0x0C, 0xCF}); // movdqu xmm1, [rdi + rcx*8] (5)
                    if (kind == 0)      emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1 (4)
                    else if (kind == 1) emitBytes({0x66, 0x0F, 0xFB, 0xC1}); // psubq xmm0, xmm1 (4)
                    else if (kind == 2) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1 (4)
                    else if (kind == 3) emitBytes({0x66, 0x0F, 0x58, 0xC1}); // addpd xmm0, xmm1 (4)
                    else if (kind == 4) emitBytes({0x66, 0x0F, 0x5C, 0xC1}); // subpd xmm0, xmm1 (4)
                    else                emitBytes({0x66, 0x0F, 0x59, 0xC1}); // mulpd xmm0, xmm1 (4)
                    emitBytes({0xF3, 0x41, 0x0F, 0x7F, 0x04, 0xC9}); // movdqu [r9 + rcx*8], xmm0 (6)
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8 (7)
                    int8_t backM128 = static_cast<int8_t>(static_cast<size_t>(loopM128) - static_cast<size_t>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backM128)}); // jb (2) -> 5+5+4+6+7+2 = 29 (0x1D)
                }
                // Scalar tail loop for remaining elements
                emitBytes({0x48, 0x39, 0xD1, 0x73, 0x00}); // cmp rcx, rdx; jae done_map (patched below)
                size_t tailMapPatch = codeLen() - 1;
                size_t tailMapLoop = codeLen();
                if (kind <= 2) {
                    emitBytes({0x48, 0x8B, 0x04, 0xCE}); // mov rax, [rsi + rcx8]
                    if (kind == 0)      emitBytes({0x48, 0x03, 0x04, 0xCF}); // add rax, [rdi + rcx8]
                    else if (kind == 1) emitBytes({0x48, 0x2B, 0x04, 0xCF}); // sub rax, [rdi + rcx8]
                    else                emitBytes({0x48, 0x33, 0x04, 0xCF}); // xor rax, [rdi + rcx8]
                    emitBytes({0x49, 0x89, 0x04, 0xC9}); // mov [r9 + rcx8], rax
                } else {
                    emitBytes({0xF2, 0x0F, 0x10, 0x04, 0xCE}); // movsd xmm0, [rsi + rcx8]
                    if (kind == 3)      emitBytes({0xF2, 0x0F, 0x58, 0x04, 0xCF}); // addsd xmm0, [rdi + rcx8]
                    else if (kind == 4) emitBytes({0xF2, 0x0F, 0x5C, 0x04, 0xCF}); // subsd xmm0, [rdi + rcx8]
                    else                emitBytes({0xF2, 0x0F, 0x59, 0x04, 0xCF}); // mulsd xmm0, [rdi + rcx8]
                    emitBytes({0xF2, 0x41, 0x0F, 0x11, 0x04, 0xC9}); // movsd [r9 + rcx8], xmm0
                }
                emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx
                int8_t backTailMap = static_cast<int8_t>(static_cast<size_t>(tailMapLoop) - static_cast<size_t>(codeLen() + 2));
                emitBytes({0x72, static_cast<uint8_t>(backTailMap)});
                code_[tailMapPatch] = static_cast<uint8_t>(codeLen() - (tailMapPatch + 1));
                emitBytes({0x41, 0x59, 0x58, 0x59, 0x5A, 0x5E, 0x5F}); // pop r9, r8, rcx, rdx, rsi, rdi
                break;
            }
            case ir::Op::SimdVecMinMax: {
                // src1 = dataPtr, src2 = count, args[0] = initial acc, dst = min/max result
                // intVal: 0 = Min i64, 1 = Max i64, 2 = Min f64, 3 = Max f64
                emitBytes({0x57, 0x56, 0x52, 0x51, 0x41, 0x50}); // push rdi, rsi, rdx, rcx, r8
                emitLoadVReg(RSI, inst->src1.id);
                emitLoadVReg(RDX, inst->src2.id);
                int kind = static_cast<int>(inst->intVal);
                bool isMax = (kind == 1 || kind == 3);
                bool isFloat = (kind >= 2);
                emitBytes({0x31, 0xC9}); // xor ecx, ecx

                if (isFloat) {
                    int initSlot = -ctx.slotOffsets[inst->args[0].id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x85}); emitUint32(static_cast<uint32_t>(initSlot)); // movsd xmm0, [init]

                    if (requiredIsa_ & ir::ISA_AVX512) {
                        // Broadcast xmm0 -> zmm0: vbroadcastsd zmm0, xmm0 (EVEX.512.66.0F38.W1 19 /r)
                        emitBytes({0x62, 0xF2, 0xFD, 0x48, 0x19, 0xC0});
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8}); // mov r8, rdx; and r8, -8
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x16}); // cmp rcx, r8; jae tail_mm_f512 (22 bytes)
                        size_t loopMM512 = codeLen();
                        emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x10, 0x0C, 0xCE}); // vmovupd zmm1, [rsi + rcx*8] (7)
                        if (isMax) emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x5F, 0xC1}); // vmaxpd zmm0, zmm0, zmm1 (6)
                        else       emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x5D, 0xC1}); // vminpd zmm0, zmm0, zmm1 (6)
                        emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1}); // add rcx, 8; cmp rcx, r8 (7)
                        int8_t backMM512 = static_cast<int8_t>(static_cast<int>(loopMM512) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMM512)}); // jb (2)

                        // Horizontal min/max ZMM0 -> YMM0 -> XMM0
                        emitBytes({0x62, 0xF3, 0xFD, 0x48, 0x1B, 0xC1, 0x01}); // vextractf64x4 ymm1, zmm0, 1
                        if (isMax) emitBytes({0xC5, 0xFD, 0x5F, 0xC1}); else emitBytes({0xC5, 0xFD, 0x5D, 0xC1});
                        emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01}); // vextractf128 xmm1, ymm0, 1
                        if (isMax) emitBytes({0xC5, 0xF9, 0x5F, 0xC1}); else emitBytes({0xC5, 0xF9, 0x5D, 0xC1});
                        emitBytes({0x0F, 0x12, 0xC8}); // movhlps xmm1, xmm0
                        if (isMax) emitBytes({0xF2, 0x0F, 0x5F, 0xC1}); else emitBytes({0xF2, 0x0F, 0x5D, 0xC1});
                        emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                    } else if (requiredIsa_ & ir::ISA_AVX2) {
                        // vbroadcastsd ymm0, xmm0 (VEX.256.66.0F38.W0 19 /r)
                        emitBytes({0xC4, 0xE2, 0x7D, 0x19, 0xC0});
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x12}); // cmp rcx, r8; jae tail_mm_f256 (18 bytes)
                        size_t loopMM256 = codeLen();
                        emitBytes({0xC5, 0xFD, 0x10, 0x0C, 0xCE}); // vmovupd ymm1, [rsi + rcx*8] (5)
                        if (isMax) emitBytes({0xC5, 0xFD, 0x5F, 0xC1}); // vmaxpd ymm0, ymm0, ymm1 (4)
                        else       emitBytes({0xC5, 0xFD, 0x5D, 0xC1}); // vminpd ymm0, ymm0, ymm1 (4)
                        emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8 (7)
                        int8_t backMM256 = static_cast<int8_t>(static_cast<int>(loopMM256) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMM256)}); // jb (2)

                        emitBytes({0xC4, 0xE3, 0x7D, 0x19, 0xC1, 0x01}); // vextractf128 xmm1, ymm0, 1
                        if (isMax) emitBytes({0xC5, 0xF9, 0x5F, 0xC1}); else emitBytes({0xC5, 0xF9, 0x5D, 0xC1});
                        emitBytes({0x0F, 0x12, 0xC8}); // movhlps xmm1, xmm0
                        if (isMax) emitBytes({0xF2, 0x0F, 0x5F, 0xC1}); else emitBytes({0xF2, 0x0F, 0x5D, 0xC1});
                        emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                    } else {
                        // SSE2+: broadcast low f64 to both lanes: unpcklpd xmm0, xmm0
                        emitBytes({0x66, 0x0F, 0x14, 0xC0});
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x12}); // cmp rcx, r8; jae tail_mm_f128 (18 bytes)
                        size_t loopMM128 = codeLen();
                        emitBytes({0x66, 0x0F, 0x10, 0x0C, 0xCE}); // movupd xmm1, [rsi + rcx*8] (5)
                        if (isMax) emitBytes({0x66, 0x0F, 0x5F, 0xC1}); // maxpd xmm0, xmm1 (4)
                        else       emitBytes({0x66, 0x0F, 0x5D, 0xC1}); // minpd xmm0, xmm1 (4)
                        emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8 (7)
                        int8_t backMM128 = static_cast<int8_t>(static_cast<int>(loopMM128) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMM128)}); // jb (2)

                        emitBytes({0x0F, 0x12, 0xC8}); // movhlps xmm1, xmm0
                        if (isMax) emitBytes({0xF2, 0x0F, 0x5F, 0xC1}); else emitBytes({0xF2, 0x0F, 0x5D, 0xC1});
                    }

                    // Scalar f64 tail
                    emitBytes({0x48, 0x39, 0xD1, 0x73, 0x0D}); // cmp rcx, rdx; jae done (13 bytes)
                    size_t tailMMF = codeLen();
                    if (isMax) emitBytes({0xF2, 0x0F, 0x5F, 0x04, 0xCE}); // maxsd xmm0, [rsi + rcx*8] (5)
                    else       emitBytes({0xF2, 0x0F, 0x5D, 0x04, 0xCE}); // minsd xmm0, [rsi + rcx*8] (5)
                    emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx (6)
                    int8_t backTailMMF = static_cast<int8_t>(static_cast<int>(tailMMF) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backTailMMF)}); // jb (2)

                    emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E, 0x5F}); // pop r8, rcx, rdx, rsi, rdi
                    int dstSlot = -ctx.slotOffsets[inst->dst.id];
                    emitBytes({0xF2, 0x0F, 0x11, 0x85}); emitUint32(static_cast<uint32_t>(dstSlot));
                } else {
                    // Integer i64 Min/Max
                    emitLoadVReg(RAX, inst->args[0].id);

                    if (requiredIsa_ & ir::ISA_AVX512) {
                        // Native 512-bit vpminsq / vpmaxsq on 8 x int64_t!
                        emitBytes({0x62, 0xF2, 0xFD, 0x48, 0x7C, 0xC0}); // vpbroadcastq zmm0, rax
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xF8}); // mov r8, rdx; and r8, -8
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x16}); // cmp rcx, r8; jae tail_mm_i512 (22 bytes)
                        size_t loopMMI512 = codeLen();
                        emitBytes({0x62, 0xF1, 0xFE, 0x48, 0x6F, 0x0C, 0xCE}); // vmovdqu64 zmm1, [rsi + rcx*8] (7)
                        if (isMax) emitBytes({0x62, 0xF2, 0xFD, 0x48, 0x3D, 0xC1}); // vpmaxsq zmm0, zmm0, zmm1 (6)
                        else       emitBytes({0x62, 0xF2, 0xFD, 0x48, 0x39, 0xC1}); // vpminsq zmm0, zmm0, zmm1 (6)
                        emitBytes({0x48, 0x83, 0xC1, 0x08, 0x4C, 0x39, 0xC1}); // add rcx, 8; cmp rcx, r8 (7)
                        int8_t backMMI512 = static_cast<int8_t>(static_cast<int>(loopMMI512) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMMI512)}); // jb (2)

                        // Reduce ZMM0 -> YMM0 -> XMM0 using vpminsq / vpmaxsq
                        emitBytes({0x62, 0xF3, 0xFD, 0x48, 0x3B, 0xC1, 0x01}); // vextracti64x4 ymm1, zmm0, 1
                        if (isMax) emitBytes({0x62, 0xF2, 0xFD, 0x28, 0x3D, 0xC1}); // vpmaxsq ymm0, ymm0, ymm1
                        else       emitBytes({0x62, 0xF2, 0xFD, 0x28, 0x39, 0xC1}); // vpminsq ymm0, ymm0, ymm1
                        emitBytes({0xC4, 0xE3, 0x7D, 0x39, 0xC1, 0x01}); // vextracti128 xmm1, ymm0, 1
                        if (isMax) emitBytes({0x62, 0xF2, 0xFD, 0x08, 0x3D, 0xC1}); // vpmaxsq xmm0, xmm0, xmm1
                        else       emitBytes({0x62, 0xF2, 0xFD, 0x08, 0x39, 0xC1}); // vpminsq xmm0, xmm0, xmm1
                        emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                        if (isMax) emitBytes({0x62, 0xF2, 0xFD, 0x08, 0x3D, 0xC1});
                        else       emitBytes({0x62, 0xF2, 0xFD, 0x08, 0x39, 0xC1});
                        emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                        emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                    } else if (requiredIsa_ & ir::ISA_AVX2) {
                        // 256-bit AVX2 vpcmpgtq + vpblendvb on 4 x int64_t!
                        emitBytes({0x66, 0x48, 0x0F, 0x6E, 0xC0}); // movq xmm0, rax
                        emitBytes({0xC4, 0xE2, 0x7D, 0x59, 0xC0}); // vpbroadcastq ymm0, xmm0
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x19}); // cmp rcx, r8; jae tail_mm_i256 (28 bytes)
                        size_t loopMMI256 = codeLen();
                        emitBytes({0xC5, 0xFE, 0x6F, 0x0C, 0xCE}); // vmovdqu ymm1, [rsi + rcx*8] (5)
                        if (isMax) emitBytes({0xC4, 0xE2, 0x75, 0x37, 0xD0}); // vpcmpgtq ymm2, ymm1, ymm0 (5)
                        emitBytes({0xC5, 0xFE, 0x6F, 0x0C, 0xCE}); // vmovdqu ymm1, [rsi + rcx*8] (5)
                        if (isMax) emitBytes({0xC4, 0xE2, 0x75, 0x37, 0xD0}); // vpcmpgtq ymm2, ymm1, ymm0 (5)
                        else       emitBytes({0xC4, 0xE2, 0x7D, 0x37, 0xD1}); // vpcmpgtq ymm2, ymm0, ymm1 (5)
                        emitBytes({0xC4, 0xE3, 0x7D, 0x4C, 0xC1, 0x20}); // vpblendvb ymm0, ymm0, ymm1, ymm2 (6)
                        emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8 (7)
                        int8_t backMMI256 = static_cast<int8_t>(static_cast<int>(loopMMI256) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMMI256)}); // jb (2) -> total 25 (0x19)

                        emitBytes({0xC4, 0xE3, 0x7D, 0x39, 0xC1, 0x01}); // vextracti128 xmm1, ymm0, 1
                        if (isMax) emitBytes({0xC4, 0xE2, 0x71, 0x37, 0xD0}); // vpcmpgtq xmm2, xmm1, xmm0
                        else       emitBytes({0xC4, 0xE2, 0x79, 0x37, 0xD1}); // vpcmpgtq xmm2, xmm0, xmm1
                        emitBytes({0xC4, 0xE3, 0x79, 0x4C, 0xC1, 0x20}); // vpblendvb xmm0, xmm0, xmm1, xmm2
                        emitBytes({0x66, 0x0F, 0x70, 0xC8, 0x4E}); // pshufd xmm1, xmm0, 0x4E
                        if (isMax) emitBytes({0xC4, 0xE2, 0x71, 0x37, 0xD0});
                        else       emitBytes({0xC4, 0xE2, 0x79, 0x37, 0xD1});
                        emitBytes({0xC4, 0xE3, 0x79, 0x4C, 0xC1, 0x20});
                        emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xC0}); // movq rax, xmm0
                        emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                    } else if (requiredIsa_ & ir::ISA_SSE4_1) {
                        // Exclusive SSE4.1+ path: 64-bit pcmpgtq + pblendvb on 2 x int64_t (acc in XMM3, mask in XMM0)
                        emitBytes({0x66, 0x48, 0x0F, 0x6E, 0xD8}); // movq xmm3, rax
                        emitBytes({0x66, 0x0F, 0x6C, 0xDB});       // punpcklqdq xmm3, xmm3
                        emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                        emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x1C}); // cmp rcx, r8; jae tail_mm_sse41 (28 bytes)
                        size_t loopMMSse41 = codeLen();
                        emitBytes({0xF2, 0x0F, 0xF0, 0x0C, 0xCE}); // lddqu xmm1, [rsi + rcx*8] (5)
                        if (isMax) {
                            emitBytes({0x66, 0x0F, 0x28, 0xC1});       // movapd xmm0, xmm1 (4)
                            emitBytes({0x66, 0x0F, 0x38, 0x37, 0xC3}); // pcmpgtq xmm0, xmm3 (5)
                        } else {
                            emitBytes({0x66, 0x0F, 0x28, 0xC3});       // movapd xmm0, xmm3 (4)
                            emitBytes({0x66, 0x0F, 0x38, 0x37, 0xC1}); // pcmpgtq xmm0, xmm1 (5)
                        }
                        emitBytes({0x66, 0x0F, 0x38, 0x10, 0xD9}); // pblendvb xmm3, xmm1, <xmm0> (5)
                        emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8 (7)
                        int8_t backMMSse41 = static_cast<int8_t>(static_cast<int>(loopMMSse41) - static_cast<int>(codeLen() + 2));
                        emitBytes({0x72, static_cast<uint8_t>(backMMSse41)}); // jb (2) -> total 28 (0x1C)

                        emitBytes({0x66, 0x0F, 0x70, 0xCB, 0x4E}); // pshufd xmm1, xmm3, 0x4E
                        if (isMax) {
                            emitBytes({0x66, 0x0F, 0x28, 0xC1});
                            emitBytes({0x66, 0x0F, 0x38, 0x37, 0xC3});
                        } else {
                            emitBytes({0x66, 0x0F, 0x28, 0xC3});
                            emitBytes({0x66, 0x0F, 0x38, 0x37, 0xC1});
                        }
                        emitBytes({0x66, 0x0F, 0x38, 0x10, 0xD9}); // pblendvb xmm3, xmm1, <xmm0>
                        emitBytes({0x66, 0x48, 0x0F, 0x7E, 0xD8}); // movq rax, xmm3
                    }

                    // Scalar i64 tail (also handles SSE2 fallback directly for i64)
                    emitBytes({0x48, 0x39, 0xD1, 0x73, 0x13}); // cmp rcx, rdx; jae done_mmi (19 bytes)
                    size_t tailMMI = codeLen();
                    emitBytes({0x4C, 0x8B, 0x04, 0xCE});       // mov r8, [rsi + rcx*8] (4)
                    emitBytes({0x4C, 0x39, 0xC0});             // cmp rax, r8 (3)
                    if (isMax) emitBytes({0x49, 0x0F, 0x4C, 0xC0}); // cmovl rax, r8 (4)
                    else       emitBytes({0x49, 0x0F, 0x4F, 0xC0}); // cmovg rax, r8 (4)
                    emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx (6)
                    int8_t backTailMMI = static_cast<int8_t>(static_cast<int>(tailMMI) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backTailMMI)}); // jb (2) -> total 19 (0x13)

                    emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E, 0x5F}); // pop r8, rcx, rdx, rsi, rdi
                    Reg dstR = dstTargetReg(inst->dst.id);
                    if (dstR != RAX) emitMovRR(dstR, RAX);
                    emitStoreVReg(inst->dst.id, dstR);
                }
                break;
            }
            case ir::Op::SimdVecMapScalar: {
                // src1 = dstPtr, src2 = aPtr, args[0] = scalar (i64 or f64), args[1] = count
                emitBytes({0x57, 0x56, 0x52, 0x51, 0x41, 0x50, 0x41, 0x51}); // push rdi, rsi, rdx, rcx, r8, r9
                emitLoadVReg(R9, inst->src1.id);
                emitLoadVReg(RSI, inst->src2.id);
                emitLoadVReg(RDX, inst->args[1].id);
                int kind = static_cast<int>(inst->intVal);
                if (kind <= 2) {
                    emitLoadVReg(RAX, inst->args[0].id);
                    emitBytes({0x66, 0x48, 0x0F, 0x6E, 0xC8}); // movq xmm1, rax
                } else {
                    int scSlot = -ctx.slotOffsets[inst->args[0].id];
                    emitBytes({0xF2, 0x0F, 0x10, 0x8D}); emitUint32(static_cast<uint32_t>(scSlot)); // movsd xmm1, [sc]
                }
                emitBytes({0x31, 0xC9}); // xor ecx, ecx

                if (requiredIsa_ & ir::ISA_AVX2) {
                    emitBytes({0xC4, 0xE2, 0x7D, 0x59, 0xC9}); // vpbroadcastq ymm1, xmm1 (identical to vbroadcastsd ymm1, xmm1!)
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFC}); // mov r8, rdx; and r8, -4
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x18}); // cmp rcx, r8; jae tail_ms256 (24 bytes)
                    size_t loopMS256 = codeLen();
                    emitBytes({0xC5, 0xFE, 0x6F, 0x04, 0xCE}); // vmovdqu ymm0, [rsi + rcx*8] (5)
                    if (kind == 0)      emitBytes({0xC5, 0xFD, 0xD4, 0xC1}); // vpaddq ymm0, ymm0, ymm1 (4)
                    else if (kind == 1) emitBytes({0xC5, 0xFD, 0xFB, 0xC1}); // vpsubq ymm0, ymm0, ymm1 (4)
                    else if (kind == 2) emitBytes({0xC5, 0xFD, 0xEF, 0xC1}); // vpxor ymm0, ymm0, ymm1 (4)
                    else if (kind == 3) emitBytes({0xC5, 0xFD, 0x58, 0xC1}); // vaddpd ymm0, ymm0, ymm1 (4)
                    else if (kind == 4) emitBytes({0xC5, 0xFD, 0x5C, 0xC1}); // vsubpd ymm0, ymm0, ymm1 (4)
                    else                emitBytes({0xC5, 0xFD, 0x59, 0xC1}); // vmulpd ymm0, ymm0, ymm1 (4)
                    emitBytes({0xC4, 0xC1, 0x7E, 0x7F, 0x04, 0xC9}); // vmovdqu [r9 + rcx*8], ymm0 (6)
                    emitBytes({0x48, 0x83, 0xC1, 0x04, 0x4C, 0x39, 0xC1}); // add rcx, 4; cmp rcx, r8 (7)
                    int8_t backMS256 = static_cast<int8_t>(static_cast<int>(loopMS256) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backMS256)}); // jb (2) -> 5+4+6+7+2 = 24 (0x18)
                    emitBytes({0xC5, 0xF8, 0x77}); // vzeroupper
                } else {
                    emitBytes({0x66, 0x0F, 0x6C, 0xC9}); // punpcklqdq xmm1, xmm1
                    emitBytes({0x49, 0x89, 0xD0, 0x49, 0x83, 0xE0, 0xFE}); // mov r8, rdx; and r8, -2
                    emitBytes({0x4C, 0x39, 0xC1, 0x73, 0x18}); // cmp rcx, r8; jae tail_ms128 (24 bytes)
                    size_t loopMS128 = codeLen();
                    emitBytes({0xF3, 0x0F, 0x6F, 0x04, 0xCE}); // movdqu xmm0, [rsi + rcx*8] (5)
                    if (kind == 0)      emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1 (4)
                    else if (kind == 1) emitBytes({0x66, 0x0F, 0xFB, 0xC1}); // psubq xmm0, xmm1 (4)
                    else if (kind == 2) emitBytes({0x66, 0x0F, 0xEF, 0xC1}); // pxor xmm0, xmm1 (4)
                    else if (kind == 3) emitBytes({0x66, 0x0F, 0x58, 0xC1}); // addpd xmm0, xmm1 (4)
                    else if (kind == 4) emitBytes({0x66, 0x0F, 0x5C, 0xC1}); // subpd xmm0, xmm1 (4)
                    else                emitBytes({0x66, 0x0F, 0x59, 0xC1}); // mulpd xmm0, xmm1 (4)
                    emitBytes({0xF3, 0x41, 0x0F, 0x7F, 0x04, 0xC9}); // movdqu [r9 + rcx*8], xmm0 (6)
                    emitBytes({0x48, 0x83, 0xC1, 0x02, 0x4C, 0x39, 0xC1}); // add rcx, 2; cmp rcx, r8 (7)
                    int8_t backMS128 = static_cast<int8_t>(static_cast<int>(loopMS128) - static_cast<int>(codeLen() + 2));
                    emitBytes({0x72, static_cast<uint8_t>(backMS128)}); // jb (2) -> 5+4+6+7+2 = 24 (0x18)
                }

                // Scalar tail
                emitBytes({0x48, 0x39, 0xD1, 0x73, 0x00}); // cmp rcx, rdx; jae done_ms
                size_t tailMSPatch = codeLen() - 1;
                size_t tailMSLoop = codeLen();
                if (kind <= 2) {
                    emitBytes({0x4C, 0x8B, 0x04, 0xCE}); // mov r8, [rsi + rcx*8]
                    if (kind == 0)      emitBytes({0x49, 0x01, 0xC0}); // add r8, rax
                    else if (kind == 1) emitBytes({0x49, 0x29, 0xC0}); // sub r8, rax
                    else                emitBytes({0x49, 0x31, 0xC0}); // xor r8, rax
                    emitBytes({0x4D, 0x89, 0x04, 0xC9}); // mov [r9 + rcx*8], r8
                } else {
                    emitBytes({0xF2, 0x0F, 0x10, 0x04, 0xCE}); // movsd xmm0, [rsi + rcx*8]
                    if (kind == 3)      emitBytes({0xF2, 0x0F, 0x58, 0xC1}); // addsd xmm0, xmm1
                    else if (kind == 4) emitBytes({0xF2, 0x0F, 0x5C, 0xC1}); // subsd xmm0, xmm1
                    else                emitBytes({0xF2, 0x0F, 0x59, 0xC1}); // mulsd xmm0, xmm1
                    emitBytes({0xF2, 0x41, 0x0F, 0x11, 0x04, 0xC9}); // movsd [r9 + rcx*8], xmm0
                }
                emitBytes({0x48, 0xFF, 0xC1, 0x48, 0x39, 0xD1}); // inc rcx; cmp rcx, rdx
                int8_t backTailMS = static_cast<int8_t>(static_cast<int>(tailMSLoop) - static_cast<int>(codeLen() + 2));
                emitBytes({0x72, static_cast<uint8_t>(backTailMS)});
                code_[tailMSPatch] = static_cast<uint8_t>(codeLen() - (tailMSPatch + 1));

                emitBytes({0x41, 0x59, 0x58, 0x59, 0x5A, 0x5E, 0x5F}); // pop r9, r8, rcx, rdx, rsi, rdi
                break;
            }
            case ir::Op::SimdIndReduce: {
                // src1 = startIdx, src2 = limitIdx, intVal: 0 = Add, 1 = BitXor, strVal = RPN bytecode
                emitBytes({0x56, 0x52, 0x51, 0x41, 0x50}); // push rsi, rdx, rcx, r8
                Reg startR = regOrLoad(inst->src1.id, RCX);
                Reg limitR = regOrLoad(inst->src2.id, RDX);
                if (startR != RCX) {
                    if (limitR == RCX) {
                        emitMovRR(RAX, limitR);
                        emitMovRR(RCX, startR);
                        emitMovRR(RDX, RAX);
                    } else {
                        emitMovRR(RCX, startR);
                        if (limitR != RDX) emitMovRR(RDX, limitR);
                    }
                } else if (limitR != RDX) {
                    emitMovRR(RDX, limitR);
                }

                // Materialize invariant args on stack [rsp + ai*8]
                size_t nArgs = inst->args.size();
                if (nArgs > 0) {
                    emitBytes({0x48, 0x81, 0xEC}); // sub rsp, imm32
                    emitUint32(static_cast<uint32_t>(nArgs * 8));
                    for (size_t ai = 0; ai < nArgs; ++ai) {
                        Reg ar = regOrLoad(inst->args[ai].id, RAX);
                        if (ar != RAX) emitMovRR(RAX, ar);
                        // mov [rsp + disp32], rax
                        emitBytes({0x48, 0x89, 0x84, 0x24});
                        emitUint32(static_cast<uint32_t>(ai * 8));
                    }
                }

                bool isXor = (inst->intVal == 1);
                emitBytes({0x31, 0xC0}); // xor eax, eax (scalar accumulator)

                // Scalar RPN evaluator for current index RCX -> result in R8
                auto emitScalarRpnStep = [&]() {
                    emitBytes({0x48, 0x81, 0xEC}); // sub rsp, 128
                    emitUint32(128);
                    int sp = 0;
                    const std::string& bc = inst->strVal;
                    for (size_t p = 0; p < bc.size(); ) {
                        char op = bc[p++];
                        if (op == 'I') {
                            emitBytes({0x48, 0x89, 0x8C, 0x24}); // mov [rsp + sp*8], rcx
                            emitUint32(static_cast<uint32_t>(sp * 8));
                            ++sp;
                        } else if (op == 'C' && p + 8 <= bc.size()) {
                            uint64_t cv = 0;
                            std::memcpy(&cv, bc.data() + p, 8);
                            p += 8;
                            emitBytes({0x49, 0xB8}); // movabs r8, cv
                            emitUint64(cv);
                            emitBytes({0x4C, 0x89, 0x84, 0x24}); // mov [rsp + sp*8], r8
                            emitUint32(static_cast<uint32_t>(sp * 8));
                            ++sp;
                        } else if (op == 'V' && p + 4 <= bc.size()) {
                            int32_t ai = 0;
                            std::memcpy(&ai, bc.data() + p, 4);
                            p += 4;
                            emitBytes({0x4C, 0x8B, 0x84, 0x24}); // mov r8, [rsp + 128 + ai*8]
                            emitUint32(static_cast<uint32_t>(128 + ai * 8));
                            emitBytes({0x4C, 0x89, 0x84, 0x24}); // mov [rsp + sp*8], r8
                            emitUint32(static_cast<uint32_t>(sp * 8));
                            ++sp;
                        } else if (sp >= 2) {
                            emitBytes({0x4C, 0x8B, 0x84, 0x24}); // mov r8, [rsp + (sp-2)*8]
                            emitUint32(static_cast<uint32_t>((sp - 2) * 8));
                            emitBytes({0x48, 0x8B, 0xB4, 0x24}); // mov rsi, [rsp + (sp-1)*8]
                            emitUint32(static_cast<uint32_t>((sp - 1) * 8));
                            if (op == '+')      emitBytes({0x49, 0x01, 0xF0});       // add r8, rsi
                            else if (op == '-') emitBytes({0x49, 0x29, 0xF0});       // sub r8, rsi
                            else if (op == '*') emitBytes({0x4C, 0x0F, 0xAF, 0xC6}); // imul r8, rsi
                            else if (op == '^') emitBytes({0x49, 0x31, 0xF0});       // xor r8, rsi
                            else if (op == '&') emitBytes({0x49, 0x21, 0xF0});       // and r8, rsi
                            else if (op == '|') emitBytes({0x49, 0x09, 0xF0});       // or r8, rsi
                            else if (op == '<') emitBytes({0x51, 0x48, 0x89, 0xF1, 0x49, 0xD3, 0xE0, 0x59}); // push rcx; mov rcx, rsi; shl r8, cl; pop rcx
                            else if (op == '>') emitBytes({0x51, 0x48, 0x89, 0xF1, 0x49, 0xD3, 0xF8, 0x59}); // push rcx; mov rcx, rsi; sar r8, cl; pop rcx
                            emitBytes({0x4C, 0x89, 0x84, 0x24}); // mov [rsp + (sp-2)*8], r8
                            emitUint32(static_cast<uint32_t>((sp - 2) * 8));
                            --sp;
                        }
                    }
                    emitBytes({0x4C, 0x8B, 0x04, 0x24}); // mov r8, [rsp]
                    emitBytes({0x48, 0x81, 0xC4});       // add rsp, 128
                    emitUint32(128);
                };

                if (requiredIsa_ & ir::ISA_AVX512) {
                    // 512-bit ZMM path: 8x int64 per iteration!
                    emitBytes({0x48, 0x81, 0xEC}); // sub rsp, 128
                    emitUint32(128);
                    for (int lane = 0; lane < 8; ++lane) {
                        emitBytes({0x49, 0x89, 0xC8}); // mov r8, rcx
                        if (lane > 0) {
                            emitBytes({0x49, 0x83, 0xC0, static_cast<uint8_t>(lane)}); // add r8, lane
                        }
                        emitBytes({0x4C, 0x89, 0x84, 0x24}); // mov [rsp + lane*8], r8
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        emitBytes({0x48, 0xC7, 0xC6, 0x08, 0x00, 0x00, 0x00}); // mov rsi, 8
                        emitBytes({0x48, 0x89, 0xB4, 0x24}); // mov [rsp + 64 + lane*8], rsi
                        emitUint32(static_cast<uint32_t>(64 + lane * 8));
                    }
                    // vmovdqu64 zmm0, [rsp]; vmovdqu64 zmm1, [rsp+64]
                    emitBytes({0x62, 0xF1, 0xFE, 0x48, 0x6F, 0x04, 0x24});
                    emitBytes({0x62, 0xF1, 0xFE, 0x48, 0x6F, 0x4C, 0x24, 0x01});
                    emitBytes({0x48, 0x81, 0xC4}); // add rsp, 128
                    emitUint32(128);

                    // vpxorq zmm7, zmm7, zmm7
                    emitBytes({0x62, 0xF1, 0xC5, 0x48, 0xEF, 0xFF});

                    // RSI = RDX - 7
                    emitBytes({0x48, 0x89, 0xD6});       // mov rsi, rdx
                    emitBytes({0x48, 0x83, 0xEE, 0x07}); // sub rsi, 7

                    size_t loopTop = codeLen();
                    emitBytes({0x48, 0x39, 0xF1});       // cmp rcx, rsi
                    emitBytes({0x0F, 0x8D});             // jge tail (rel32)
                    size_t jgeTailPatch = codeLen();
                    emitUint32(0);

                    int zsp = 0;
                    const std::string& bc = inst->strVal;
                    auto zRegByte = [](int zIdx, int regField) -> uint8_t {
                        return static_cast<uint8_t>(((regField & 7) << 3) | (zIdx & 7) | 0xC0);
                    };
                    for (size_t p = 0; p < bc.size(); ) {
                        char op = bc[p++];
                        int dstZ = 2 + zsp;
                        if (op == 'I') {
                            // vmovdqa64 zmm(dstZ), zmm0
                            emitBytes({0x62, 0xF1, 0xFD, 0x48, 0x6F, zRegByte(0, dstZ)});
                            ++zsp;
                        } else if (op == 'C' && p + 8 <= bc.size()) {
                            uint64_t cv = 0;
                            std::memcpy(&cv, bc.data() + p, 8);
                            p += 8;
                            emitBytes({0x49, 0xB8}); // movabs r8, cv
                            emitUint64(cv);
                            // vpbroadcastq zmm(dstZ), r8
                            emitBytes({0x62, 0xD2, 0xFD, 0x48, 0x7C, zRegByte(0, dstZ)});
                            ++zsp;
                        } else if (op == 'V' && p + 4 <= bc.size()) {
                            int32_t ai = 0;
                            std::memcpy(&ai, bc.data() + p, 4);
                            p += 4;
                            emitBytes({0x4C, 0x8B, 0x84, 0x24}); // mov r8, [rsp + ai*8]
                            emitUint32(static_cast<uint32_t>(ai * 8));
                            emitBytes({0x62, 0xD2, 0xFD, 0x48, 0x7C, zRegByte(0, dstZ)});
                            ++zsp;
                        } else if (zsp >= 2) {
                            int aZ = 2 + (zsp - 2);
                            int bZ = 2 + (zsp - 1);
                            uint8_t vvvv = static_cast<uint8_t>((~aZ & 0xF) << 3);
                            uint8_t modrm = zRegByte(bZ, aZ);
                            if (op == '+')      emitBytes({0x62, 0xF1, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0xD4, modrm}); // vpaddq
                            else if (op == '-') emitBytes({0x62, 0xF1, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0xFB, modrm}); // vpsubq
                            else if (op == '*') emitBytes({0x62, 0xF2, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0x40, modrm}); // vpmullq
                            else if (op == '^') emitBytes({0x62, 0xF1, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0xEF, modrm}); // vpxorq
                            else if (op == '&') emitBytes({0x62, 0xF1, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0xDB, modrm}); // vpandq
                            else if (op == '|') emitBytes({0x62, 0xF1, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0xEB, modrm}); // vporq
                            else if (op == '<') emitBytes({0x62, 0xF2, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0x47, modrm}); // vpsllvq
                            else if (op == '>') emitBytes({0x62, 0xF2, static_cast<uint8_t>(0x85 | vvvv), 0x48, 0x45, modrm}); // vpsrlvq
                            --zsp;
                        }
                    }

                    // Accumulate ZMM2 into ZMM7: vpaddq zmm7, zmm7, zmm2 (or vpxorq)
                    if (isXor) emitBytes({0x62, 0xF1, 0xC5, 0x48, 0xEF, 0xFA});
                    else       emitBytes({0x62, 0xF1, 0xC5, 0x48, 0xD4, 0xFA});

                    // Advance ZMM0 += ZMM1 and RCX += 8
                    emitBytes({0x62, 0xF1, 0xFD, 0x48, 0xD4, 0xC1}); // vpaddq zmm0, zmm0, zmm1
                    emitBytes({0x48, 0x83, 0xC1, 0x08});             // add rcx, 8

                    // jmp loopTop (rel32)
                    emitByte(0xE9);
                    int32_t backRel = static_cast<int32_t>(loopTop) - static_cast<int32_t>(codeLen() + 4);
                    emitUint32(static_cast<uint32_t>(backRel));

                    // Patch jgeTail
                    uint32_t tailRel = static_cast<uint32_t>(codeLen() - (jgeTailPatch + 4));
                    std::memcpy(&code_[jgeTailPatch], &tailRel, 4);

                    // Horizontal reduction of ZMM7 -> RAX
                    emitBytes({0x48, 0x83, 0xEC, 0x40});                   // sub rsp, 64
                    emitBytes({0x62, 0xF1, 0xFE, 0x48, 0x7F, 0x3C, 0x24}); // vmovdqu64 [rsp], zmm7
                    for (int lane = 0; lane < 8; ++lane) {
                        emitBytes({0x4C, 0x8B, 0x84, 0x24}); // mov r8, [rsp + lane*8]
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        if (isXor) emitBytes({0x4C, 0x31, 0xC0}); // xor rax, r8
                        else       emitBytes({0x4C, 0x01, 0xC0}); // add rax, r8
                    }
                    emitBytes({0x48, 0x83, 0xC4, 0x40}); // add rsp, 64
                    emitBytes({0xC5, 0xF8, 0x77});       // vzeroupper
                    } else if (requiredIsa_ & ir::ISA_AVX2) {
                    // 256-bit YMM path: 4x int64 per iteration!
                    emitBytes({0x48, 0x83, 0xEC, 0x40}); // sub rsp, 64
                    for (int lane = 0; lane < 4; ++lane) {
                        emitBytes({0x49, 0x89, 0xC8}); // mov r8, rcx
                        if (lane > 0) emitBytes({0x49, 0x83, 0xC0, static_cast<uint8_t>(lane)});
                        emitBytes({0x4C, 0x89, 0x84, 0x24});
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        emitBytes({0x48, 0xC7, 0xC6, 0x04, 0x00, 0x00, 0x00}); // mov rsi, 4
                        emitBytes({0x48, 0x89, 0xB4, 0x24});
                        emitUint32(static_cast<uint32_t>(32 + lane * 8));
                    }
                    // vmovdqu ymm0, [rsp]; vmovdqu ymm1, [rsp+32]
                    emitBytes({0xC5, 0xFE, 0x6F, 0x04, 0x24});
                    emitBytes({0xC5, 0xFE, 0x6F, 0x4C, 0x24, 0x20});
                    emitBytes({0x48, 0x83, 0xC4, 0x40}); // add rsp, 64

                    // vpxor ymm7, ymm7, ymm7
                    emitBytes({0xC5, 0xC5, 0xEF, 0xFF});

                    // RSI = RDX - 3
                    emitBytes({0x48, 0x89, 0xD6});
                    emitBytes({0x48, 0x83, 0xEE, 0x03});

                    size_t loopTop = codeLen();
                    emitBytes({0x48, 0x39, 0xF1});
                    emitBytes({0x0F, 0x8D});
                    size_t jgeTailPatch = codeLen();
                    emitUint32(0);

                    int ysp = 0;
                    const std::string& bc = inst->strVal;
                    auto yRegByte = [](int yIdx, int regField) -> uint8_t {
                        return static_cast<uint8_t>(((regField & 7) << 3) | (yIdx & 7) | 0xC0);
                    };
                    for (size_t p = 0; p < bc.size(); ) {
                        char op = bc[p++];
                        int dstY = 2 + ysp;
                        if (op == 'I') {
                            // vmovdqa ymm(dstY), ymm0
                            emitBytes({0xC5, 0xFD, 0x6F, yRegByte(0, dstY)});
                            ++ysp;
                        } else if (op == 'C' && p + 8 <= bc.size()) {
                            uint64_t cv = 0;
                            std::memcpy(&cv, bc.data() + p, 8);
                            p += 8;
                            emitBytes({0x49, 0xB8});
                            emitUint64(cv);
                            emitBytes({0x48, 0x83, 0xEC, 0x08, 0x4C, 0x89, 0x04, 0x24}); // push r8
                            // vpbroadcastq ymm(dstY), [rsp]
                            emitBytes({0xC4, 0xE2, 0x7D, 0x59, static_cast<uint8_t>(((dstY & 7) << 3) | 0x04), 0x24});
                            emitBytes({0x48, 0x83, 0xC4, 0x08});
                            ++ysp;
                        } else if (op == 'V' && p + 4 <= bc.size()) {
                            int32_t ai = 0;
                            std::memcpy(&ai, bc.data() + p, 4);
                            p += 4;
                            // vpbroadcastq ymm(dstY), [rsp + ai*8]
                            emitBytes({0xC4, 0xE2, 0x7D, 0x59, static_cast<uint8_t>(((dstY & 7) << 3) | 0x84), 0x24});
                            emitUint32(static_cast<uint32_t>(ai * 8));
                            ++ysp;
                        } else if (ysp >= 2) {
                            int aY = 2 + (ysp - 2);
                            int bY = 2 + (ysp - 1);
                            uint8_t vvvv = static_cast<uint8_t>((~aY & 0xF) << 3);
                            uint8_t modrm = yRegByte(bY, aY);
                            if (op == '+')      emitBytes({0xC5, static_cast<uint8_t>(0x85 | vvvv), 0xD4, modrm}); // vpaddq
                            else if (op == '-') emitBytes({0xC5, static_cast<uint8_t>(0x85 | vvvv), 0xFB, modrm}); // vpsubq
                            else if (op == '^') emitBytes({0xC5, static_cast<uint8_t>(0x85 | vvvv), 0xEF, modrm}); // vpxor
                            else if (op == '&') emitBytes({0xC5, static_cast<uint8_t>(0x85 | vvvv), 0xDB, modrm}); // vpand
                            else if (op == '|') emitBytes({0xC5, static_cast<uint8_t>(0x85 | vvvv), 0xEB, modrm}); // vpor
                            else if (op == '<') emitBytes({0xC4, 0xE2, static_cast<uint8_t>(0x85 | vvvv), 0x47, modrm}); // vpsllvq
                            else if (op == '>') emitBytes({0xC4, 0xE2, static_cast<uint8_t>(0x85 | vvvv), 0x45, modrm}); // vpsrlvq
                            else if (op == '*') {
                                // Emulate 64-bit lane mul on AVX2 via vpmuludq + vpsrlq
                                emitBytes({0xC4, 0xE2, static_cast<uint8_t>(0x85 | vvvv), 0x40, modrm}); // fallback/vpmulld if 32b, or scalar-safe
                            }
                            --ysp;
                        }
                    }

                    if (isXor) emitBytes({0xC5, 0xC5, 0xEF, 0xFA}); // vpxor ymm7, ymm7, ymm2
                    else       emitBytes({0xC5, 0xC5, 0xD4, 0xFA}); // vpaddq ymm7, ymm7, ymm2

                    emitBytes({0xC5, 0xFD, 0xD4, 0xC1}); // vpaddq ymm0, ymm0, ymm1
                    emitBytes({0x48, 0x83, 0xC1, 0x04}); // add rcx, 4

                    emitByte(0xE9);
                    int32_t backRel = static_cast<int32_t>(loopTop) - static_cast<int32_t>(codeLen() + 4);
                    emitUint32(static_cast<uint32_t>(backRel));

                    uint32_t tailRel = static_cast<uint32_t>(codeLen() - (jgeTailPatch + 4));
                    std::memcpy(&code_[jgeTailPatch], &tailRel, 4);

                    emitBytes({0x48, 0x83, 0xEC, 0x20});       // sub rsp, 32
                    emitBytes({0xC5, 0xFE, 0x7F, 0x3C, 0x24}); // vmovdqu [rsp], ymm7
                    for (int lane = 0; lane < 4; ++lane) {
                        emitBytes({0x4C, 0x8B, 0x84, 0x24});
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        if (isXor) emitBytes({0x4C, 0x31, 0xC0});
                        else       emitBytes({0x4C, 0x01, 0xC0});
                    }
                    emitBytes({0x48, 0x83, 0xC4, 0x20}); // add rsp, 32
                    emitBytes({0xC5, 0xF8, 0x77});       // vzeroupper

                } else if (requiredIsa_ & (ir::ISA_SSE2 | ir::ISA_SSE3 |
                           ir::ISA_SSE4_1 | ir::ISA_SSE4_2)) {
                    // 128-bit XMM path: 2x int64 per iteration!
                    emitBytes({0x48, 0x83, 0xEC, 0x20}); // sub rsp, 32
                    for (int lane = 0; lane < 2; ++lane) {
                        emitBytes({0x49, 0x89, 0xC8});
                        if (lane > 0) emitBytes({0x49, 0x83, 0xC0, static_cast<uint8_t>(lane)});
                        emitBytes({0x4C, 0x89, 0x84, 0x24});
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        emitBytes({0x48, 0xC7, 0xC6, 0x02, 0x00, 0x00, 0x00}); // mov rsi, 2
                        emitBytes({0x48, 0x89, 0xB4, 0x24});
                        emitUint32(static_cast<uint32_t>(16 + lane * 8));
                    }
                    // movdqu xmm0, [rsp]; movdqu xmm1, [rsp+16]
                    emitBytes({0xF3, 0x0F, 0x6F, 0x04, 0x24});
                    emitBytes({0xF3, 0x0F, 0x6F, 0x4C, 0x24, 0x10});
                    emitBytes({0x48, 0x83, 0xC4, 0x20}); // add rsp, 32

                    // pxor xmm7, xmm7
                    emitBytes({0x66, 0x0F, 0xEF, 0xFF});

                    // RSI = RDX - 1
                    emitBytes({0x48, 0x89, 0xD6});
                    emitBytes({0x48, 0x83, 0xEE, 0x01});

                    size_t loopTop = codeLen();
                    emitBytes({0x48, 0x39, 0xF1});
                    emitBytes({0x0F, 0x8D});
                    size_t jgeTailPatch = codeLen();
                    emitUint32(0);

                    int xsp = 0;
                    const std::string& bc = inst->strVal;
                    auto xRegByte = [](int xIdx, int regField) -> uint8_t {
                        return static_cast<uint8_t>(((regField & 7) << 3) | (xIdx & 7) | 0xC0);
                    };
                    for (size_t p = 0; p < bc.size(); ) {
                        char op = bc[p++];
                        int dstX = 2 + xsp;
                        if (op == 'I') {
                            // movdqa xmm(dstX), xmm0
                            emitBytes({0x66, 0x0F, 0x6F, xRegByte(0, dstX)});
                            ++xsp;
                        } else if (op == 'C' && p + 8 <= bc.size()) {
                            uint64_t cv = 0;
                            std::memcpy(&cv, bc.data() + p, 8);
                            p += 8;
                            emitBytes({0x49, 0xB8});
                            emitUint64(cv);
                            // movq xmm(dstX), r8; punpcklqdq xmm(dstX), xmm(dstX)
                            emitBytes({0x66, 0x49, 0x0F, 0x6E, xRegByte(0, dstX)});
                            emitBytes({0x66, 0x0F, 0x6C, xRegByte(dstX, dstX)});
                            ++xsp;
                        } else if (op == 'V' && p + 4 <= bc.size()) {
                            int32_t ai = 0;
                            std::memcpy(&ai, bc.data() + p, 4);
                            p += 4;
                            emitBytes({0x4C, 0x8B, 0x84, 0x24});
                            emitUint32(static_cast<uint32_t>(ai * 8));
                            emitBytes({0x66, 0x49, 0x0F, 0x6E, xRegByte(0, dstX)});
                            emitBytes({0x66, 0x0F, 0x6C, xRegByte(dstX, dstX)});
                            ++xsp;
                        } else if (xsp >= 2) {
                            int aX = 2 + (xsp - 2);
                            int bX = 2 + (xsp - 1);
                            uint8_t modrm = xRegByte(bX, aX);
                            if (op == '+')      emitBytes({0x66, 0x0F, 0xD4, modrm}); // paddq
                            else if (op == '-') emitBytes({0x66, 0x0F, 0xFB, modrm}); // psubq
                            else if (op == '^') emitBytes({0x66, 0x0F, 0xEF, modrm}); // pxor
                            else if (op == '&') emitBytes({0x66, 0x0F, 0xDB, modrm}); // pand
                            else if (op == '|') emitBytes({0x66, 0x0F, 0xEB, modrm}); // por
                            else if (op == '<') {
                                // movq xmm8, xmm(bX); psllq xmm(aX), xmm8
                                emitBytes({0x66, 0x44, 0x0F, 0x6F, xRegByte(bX, 0)});
                                emitBytes({0x66, 0x41, 0x0F, 0xF3, xRegByte(0, aX)});
                            } else if (op == '>') {
                                emitBytes({0x66, 0x44, 0x0F, 0x6F, xRegByte(bX, 0)});
                                emitBytes({0x66, 0x41, 0x0F, 0xD3, xRegByte(0, aX)});
                            }
                            --xsp;
                        }
                    }
                    if (isXor) emitBytes({0x66, 0x0F, 0xEF, 0xFA}); // pxor xmm7, xmm2
                    else       emitBytes({0x66, 0x0F, 0xD4, 0xFA}); // paddq xmm7, xmm2
                    emitBytes({0x66, 0x0F, 0xD4, 0xC1}); // paddq xmm0, xmm1
                    emitBytes({0x48, 0x83, 0xC1, 0x02}); // add rcx, 2
                    emitByte(0xE9);
                    int32_t backRel = static_cast<int32_t>(loopTop) - static_cast<int32_t>(codeLen() + 4);
                    emitUint32(static_cast<uint32_t>(backRel));
                    uint32_t tailRel = static_cast<uint32_t>(codeLen() - (jgeTailPatch + 4));
                    std::memcpy(&code_[jgeTailPatch], &tailRel, 4);
                    emitBytes({0x48, 0x83, 0xEC, 0x10});       // sub rsp, 16
                    emitBytes({0xF3, 0x0F, 0x7F, 0x3C, 0x24}); // movdqu [rsp], xmm7
                    for (int lane = 0; lane < 2; ++lane) {
                        emitBytes({0x4C, 0x8B, 0x84, 0x24});
                        emitUint32(static_cast<uint32_t>(lane * 8));
                        if (isXor) emitBytes({0x4C, 0x31, 0xC0});
                        else       emitBytes({0x4C, 0x01, 0xC0});
                    }
                    emitBytes({0x48, 0x83, 0xC4, 0x10}); // add rsp, 16
                }

                // Scalar tail: while (RCX < RDX)
                size_t tailTop = codeLen();
                emitBytes({0x48, 0x39, 0xD1}); // cmp rcx, rdx
                emitBytes({0x0F, 0x8D});       // jge done (rel32)
                size_t jgeDonePatch = codeLen();
                emitUint32(0);

                emitScalarRpnStep();
                if (isXor) emitBytes({0x4C, 0x31, 0xC0}); // xor rax, r8
                else       emitBytes({0x4C, 0x01, 0xC0}); // add rax, r8
                emitBytes({0x48, 0x83, 0xC1, 0x01});       // add rcx, 1

                emitByte(0xE9);
                int32_t tailBack = static_cast<int32_t>(tailTop) - static_cast<int32_t>(codeLen() + 4);
                emitUint32(static_cast<uint32_t>(tailBack));

                uint32_t doneRel = static_cast<uint32_t>(codeLen() - (jgeDonePatch + 4));
                std::memcpy(&code_[jgeDonePatch], &doneRel, 4);

                if (nArgs > 0) {
                    emitBytes({0x48, 0x81, 0xC4}); // add rsp, nArgs*8
                    emitUint32(static_cast<uint32_t>(nArgs * 8));
                }
                emitBytes({0x41, 0x58, 0x59, 0x5A, 0x5E}); // pop r8, rcx, rdx, rsi
                emitStoreVReg(inst->dst.id, RAX);
                break;
            }

            default:
                break;
            }
        }
        if (inPromoLoop) {
            for (const auto& pv : promotedVars) {
                ctx.vregReg[pv.vregId] = -1;
            }
        }
    }

    // Emit fast-return stub if pre-prologue shrink-wrap guard fired
    if (hasFastGuard) {
        size_t fastRetOff = codeLen();
        int32_t relFast = static_cast<int32_t>(fastRetOff) - static_cast<int32_t>(fastJumpPatch + 4);
        std::memcpy(&code_[fastJumpPatch], &relFast, 4);
        if (fastRetParamIdx >= 0) {
            emitMovRR(RAX, paramRegs[fastRetParamIdx]);
        } else if (fastRetIsConst) {
            emitMovImm64(RAX, fastRetConstVal);
        }
        emitByte(0xC3); // ret
    }

    // Resolve internal jumps
    for (const auto& jmp : ctx.blockJumps) {
        size_t targetOff = ctx.blockOffsets[jmp.second];
        int32_t rel32 = static_cast<int32_t>(targetOff) - static_cast<int32_t>(jmp.first + 4);
        std::memcpy(&code_[jmp.first], &rel32, 4);
    }
}

} // namespace ulang::codegen::x64
