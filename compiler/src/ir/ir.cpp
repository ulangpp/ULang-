// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Ever wondered why the IR layer is always full of edge cases and pain?
// Because IR literally stands for "Impossible Rule".

#include "ir.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace ulang::ir {

std::string_view typeToString(Type t) {
    switch (t) {
    case Type::Void: return "void";
    case Type::U8:   return "u8";
    case Type::U16:  return "u16";
    case Type::U32:  return "u32";
    case Type::U64:  return "u64";
    case Type::I8:   return "i8";
    case Type::I16:  return "i16";
    case Type::I32:  return "i32";
    case Type::I64:  return "i64";
    case Type::F64:  return "f64";
    case Type::Ptr:  return "ptr";
    }
    return "unknown";
}

std::string VReg::toString() const {
    std::ostringstream ss;
    ss << "v" << id << ":" << typeToString(type);
    return ss.str();
}

std::string_view opToString(Op op) {
    switch (op) {
    case Op::Nop:        return "nop";
    case Op::ConstInt:   return "const_int";
    case Op::ConstFloat: return "const_float";
    case Op::ConstBool:  return "const_bool";
    case Op::ConstStr:   return "const_str";
    case Op::Print:      return "print";
    case Op::Println:    return "println";
    case Op::ConcatStr:  return "concat_str";
    case Op::IntToStr:   return "int_to_str";
    case Op::FloatToStr: return "float_to_str";
    case Op::IntToFloat: return "int_to_float";
    case Op::FloatToInt: return "float_to_int";
    case Op::MathUnary:  return "math_unary";
    case Op::MathBinary: return "math_binary";
    case Op::Alloc:      return "alloc";
    case Op::Load:       return "load";
    case Op::Store:      return "store";
    case Op::CallPtr:    return "call_ptr";
    case Op::SetErr:     return "set_err";
    case Op::GetErr:     return "get_err";
    case Op::CpuCli:     return "cpu_cli";
    case Op::CpuSti:     return "cpu_sti";
    case Op::CpuHlt:     return "cpu_hlt";
    case Op::CpuPause:   return "cpu_pause";
    case Op::CpuIn:      return "cpu_in";
    case Op::CpuOut:     return "cpu_out";
    case Op::CpuReadCr:  return "cpu_read_cr";
    case Op::CpuWriteCr: return "cpu_write_cr";
    case Op::CpuInvlpg:  return "cpu_invlpg";
    case Op::CpuRdmsr:   return "cpu_rdmsr";
    case Op::CpuWrmsr:   return "cpu_wrmsr";
    case Op::CpuCpuid:   return "cpu_cpuid";
    case Op::CpuLidt:    return "cpu_lidt";
    case Op::CpuIret:    return "cpu_iret";
    case Op::CpuBarrier: return "cpu_barrier";
    case Op::CpuSysReg:  return "cpu_sysreg";
    case Op::CpuAtomic:  return "cpu_atomic";
    case Op::CpuSyscall: return "cpu_syscall";
    case Op::CpuLgdt:    return "cpu_lgdt";
    case Op::CpuLtr:     return "cpu_ltr";
    case Op::CpuSwapgs:  return "cpu_swapgs";
    case Op::CpuSysretq: return "cpu_sysretq";
    case Op::CpuEret:    return "cpu_eret";
    case Op::CpuRdtsc:   return "cpu_rdtsc";
    case Op::CpuIsrStub: return "cpu_isr_stub";
    case Op::CpuSyscallStub: return "cpu_syscall_stub";
    case Op::CpuEnterUser:   return "cpu_enter_user";
    case Op::CpuUD2:     return "cpu_ud2";
    case Op::Exit:       return "exit";
    case Op::RawLoad:    return "raw_load";
    case Op::RawStore:   return "raw_store";
    case Op::LoadGlobal: return "load_global";
    case Op::StoreGlobal: return "store_global";
    case Op::GlobalAddr: return "global_addr";
    case Op::SlotAddr:   return "slot_addr";
    case Op::FuncAddr:   return "func_addr";
    case Op::ClearErr:   return "clear_err";
    case Op::GetErrValue: return "get_err_value";
    case Op::SetErrType: return "set_err_type";
    case Op::GetErrType: return "get_err_type";
    case Op::AsyncSpawn: return "async_spawn";
    case Op::AsyncYield: return "async_yield";
    case Op::AsyncAwait: return "async_await";
    case Op::AsyncSleep: return "async_sleep";
    case Op::AsyncWaitAll: return "async_wait_all";
    case Op::AsyncTaskDone: return "async_done";
    case Op::AsyncCancel: return "async_cancel";
    case Op::AsyncTaskId: return "async_task_id";
    case Op::SimdVecReduce: return "simd_vec_reduce";
    case Op::SimdVecDotF64: return "simd_vec_dot_f64";
    case Op::SimdVecMap:    return "simd_vec_map";
    case Op::SimdVecMinMax:  return "simd_vec_minmax";
    case Op::SimdVecMapScalar: return "simd_vec_map_scalar";
    case Op::SimdIndReduce: return "simd_ind_reduce";
    case Op::Copy:       return "copy";
    case Op::Add:        return "add";
    case Op::Sub:        return "sub";
    case Op::Mul:        return "mul";
    case Op::Div:        return "div";
    case Op::Mod:        return "mod";
    case Op::Pow:        return "pow";
    case Op::Shl:        return "shl";
    case Op::Shr:        return "shr";
    case Op::BitAnd:     return "bit_and";
    case Op::BitOr:      return "bit_or";
    case Op::BitXor:     return "bit_xor";
    case Op::BitNot:     return "bit_not";
    case Op::Neg:        return "neg";
    case Op::Not:        return "not";
    case Op::Eq:         return "eq";
    case Op::Ne:         return "ne";
    case Op::Lt:         return "lt";
    case Op::Le:         return "le";
    case Op::Gt:         return "gt";
    case Op::Ge:         return "ge";
    case Op::Jmp:        return "jmp";
    case Op::Branch:     return "branch";
    case Op::Call:       return "call";
    case Op::Ret:        return "ret";
    }
    return "unknown_op";
}

static std::string escapeString(const std::string& s) {
    std::ostringstream ss;
    ss << '"';
    for (char c : s) {
        if (c == '"') ss << "\\\"";
        else if (c == '\\') ss << "\\\\";
        else if (c == '\n') ss << "\\n";
        else if (c == '\t') ss << "\\t";
        else if (c == '\r') ss << "\\r";
        else ss << c;
    }
    ss << '"';
    return ss.str();
}

std::string Instruction::toString() const {
    std::ostringstream ss;
    switch (op) {
    case Op::ConstInt:
        ss << "  " << dst.toString() << " = const_int " << intVal;
        break;
    case Op::ConstFloat:
        ss << "  " << dst.toString() << " = const_float " << floatVal;
        break;
    case Op::ConstBool:
        ss << "  " << dst.toString() << " = const_bool " << (intVal != 0 ? 1 : 0);
        break;
    case Op::ConstStr:
        ss << "  " << dst.toString() << " = const_str " << escapeString(strVal);
        break;
    case Op::Print:
        ss << "  print " << src1.toString();
        break;
    case Op::Println:
        ss << "  println " << src1.toString();
        break;
    case Op::ConcatStr:
        ss << "  " << dst.toString() << " = concat_str " << src1.toString() << ", " << src2.toString();
        break;
    case Op::IntToStr:
        ss << "  " << dst.toString() << " = int_to_str " << src1.toString();
        break;
    case Op::FloatToStr:
        ss << "  " << dst.toString() << " = float_to_str " << src1.toString();
        break;
    case Op::IntToFloat:
    case Op::FloatToInt:
        ss << "  " << dst.toString() << " = " << opToString(op) << " " << src1.toString();
        break;
    case Op::MathUnary:
        ss << "  " << dst.toString() << " = " << callName << " " << src1.toString();
        break;
    case Op::MathBinary:
        ss << "  " << dst.toString() << " = " << callName << " " << src1.toString() << ", " << src2.toString();
        break;
    case Op::Copy:
        ss << "  " << dst.toString() << " = copy " << src1.toString();
        break;
    case Op::Add:
    case Op::Sub:
    case Op::Mul:
    case Op::Div:
    case Op::Mod:
    case Op::Pow:
    case Op::Shl:
    case Op::Shr:
    case Op::BitAnd:
    case Op::BitOr:
    case Op::BitXor:
    case Op::Eq:
    case Op::Ne:
    case Op::Lt:
    case Op::Le:
    case Op::Gt:
    case Op::Ge:
        ss << "  " << dst.toString() << " = " << opToString(op) << " " << src1.toString() << ", " << src2.toString();
        break;
    case Op::Neg:
    case Op::Not:
    case Op::BitNot:
        ss << "  " << dst.toString() << " = " << opToString(op) << " " << src1.toString();
        break;
    case Op::Jmp:
        ss << "  jmp " << (target ? target->name : "<?null>");
        break;
    case Op::Branch:
        ss << "  branch " << src1.toString()
           << ", then " << (target ? target->name : "<?null>")
           << ", else " << (elseTgt ? elseTgt->name : "<?null>");
        break;
    case Op::Call: {
        ss << "  ";
        if (dst.type != Type::Void) {
            ss << dst.toString() << " = ";
        }
        ss << "call @" << callName << "(";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << args[i].toString();
        }
        ss << ")";
        break;
    }
    case Op::Alloc:
        ss << "  " << dst.toString() << " = alloc " << src1.toString() << " bytes";
        break;
    case Op::Load:
        ss << "  " << dst.toString() << " = load " << src1.toString() << "[" << intVal << "]";
        break;
    case Op::Store:
        ss << "  store " << src1.toString() << "[" << intVal << "] = " << src2.toString();
        break;
    case Op::CallPtr: {
        ss << "  ";
        if (dst.type != Type::Void) {
            ss << dst.toString() << " = ";
        }
        ss << "call_ptr " << src1.toString() << "(";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << args[i].toString();
        }
        ss << ")";
        break;
    }
    case Op::SetErr:
        ss << "  set_err " << src1.toString();
        break;
    case Op::GetErr:
        ss << "  " << dst.toString() << " = get_err";
        break;
    case Op::CpuCli:
    case Op::CpuSti:
    case Op::CpuHlt:
    case Op::CpuPause:
        ss << "  " << opToString(op);
        break;
    case Op::CpuIn:
        ss << "  " << dst.toString() << " = in" << intVal << " " << src1.toString();
        break;
    case Op::CpuOut:
        ss << "  out" << intVal << " " << src1.toString() << ", " << src2.toString();
        break;
    case Op::CpuReadCr:
        ss << "  " << dst.toString() << " = read_cr" << intVal;
        break;
    case Op::CpuWriteCr:
        ss << "  write_cr" << intVal << " " << src1.toString();
        break;
    case Op::CpuInvlpg:
        ss << "  invlpg " << src1.toString();
        break;
    case Op::CpuRdmsr:
        ss << "  " << dst.toString() << " = rdmsr " << src1.toString();
        break;
    case Op::CpuWrmsr:
        ss << "  wrmsr " << src1.toString() << ", " << src2.toString();
        break;
    case Op::CpuCpuid:
        ss << "  " << dst.toString() << " = cpuid" << intVal << " " << src1.toString() << ", " << src2.toString();
        break;
    case Op::CpuLidt:
        ss << "  lidt [" << src1.toString() << "]";
        break;
    case Op::CpuIret:
        ss << "  iret";
        break;
    case Op::CpuBarrier:
        ss << "  cpu_barrier " << intVal;
        break;
    case Op::CpuSysReg:
        if (dst.type != Type::Void) ss << "  " << dst.toString() << " = read_sysreg " << intVal;
        else ss << "  write_sysreg " << intVal << ", " << src1.toString();
        break;
    case Op::CpuAtomic:
        ss << "  ";
        if (dst.type != Type::Void) ss << dst.toString() << " = ";
        ss << "cpu_atomic(" << intVal << ") " << src1.toString();
        break;
    case Op::CpuSyscall:
        ss << "  " << dst.toString() << " = syscall(" << src1.toString() << ")";
        break;
    case Op::RawLoad:
        ss << "  " << dst.toString() << " = raw_load" << (isSigned ? "_i" : "") << intVal
           << " [" << src1.toString() << "]";
        break;
    case Op::RawStore:
        ss << "  raw_store" << intVal << " [" << src1.toString() << "] = " << src2.toString();
        break;
    case Op::LoadGlobal:
        ss << "  " << dst.toString() << " = load_global @" << callName;
        break;
    case Op::StoreGlobal:
        ss << "  store_global @" << callName << " = " << src1.toString();
        break;
    case Op::GlobalAddr:
        ss << "  " << dst.toString() << " = global_addr @" << callName;
        break;
    case Op::SlotAddr:
        ss << "  " << dst.toString() << " = slot_addr " << src1.toString();
        break;
    case Op::FuncAddr:
        ss << "  " << dst.toString() << " = func_addr @" << callName;
        break;
    case Op::ClearErr:
        ss << "  clear_err";
        break;
    case Op::GetErrValue:
        ss << "  " << dst.toString() << " = get_err_value";
        break;
    case Op::SetErrType:
        ss << "  set_err_type " << intVal;
        break;
    case Op::GetErrType:
        ss << "  " << dst.toString() << " = get_err_type";
        break;
    case Op::AsyncSpawn:
        ss << "  " << dst.toString() << " = async_spawn @" << callName << " " << src1.toString();
        break;
    case Op::AsyncYield:
        ss << "  async_yield";
        break;
    case Op::AsyncAwait:
        ss << "  " << dst.toString() << " = async_await " << src1.toString();
        break;
    case Op::AsyncSleep:
        ss << "  async_sleep " << src1.toString();
        break;
    case Op::AsyncWaitAll:
        ss << "  async_wait_all";
        break;
    case Op::AsyncTaskDone:
        ss << "  " << dst.toString() << " = async_done " << src1.toString();
        break;
    case Op::AsyncCancel:
        ss << "  " << dst.toString() << " = async_cancel " << src1.toString();
        break;
    case Op::AsyncTaskId:
        ss << "  " << dst.toString() << " = async_task_id";
        break;
    
    case Op::CpuLgdt:
        ss << "  cpu_lgdt [" << src1.toString() << "]";
        break;
    case Op::CpuLtr:
        ss << "  cpu_ltr " << src1.toString();
        break;
    case Op::CpuSwapgs:
        ss << "  cpu_swapgs";
        break;
    case Op::CpuSysretq:
        ss << "  cpu_sysretq";
        break;
    case Op::CpuEret:
        ss << "  cpu_eret";
        break;
    case Op::CpuRdtsc:
        ss << "  " << dst.toString() << " = cpu_rdtsc";
        break;
    case Op::CpuIsrStub:
        ss << "  " << dst.toString() << " = cpu_isr_stub(" << src1.toString() << ", has_err=" << intVal << ")";
        break;
    case Op::CpuSyscallStub:
        ss << "  " << dst.toString() << " = cpu_syscall_stub(" << src1.toString() << ", " << src2.toString() << ")";
        break;
    case Op::CpuEnterUser:
        ss << "  cpu_enter_user";
        break;
    case Op::Ret:
        if (src1.type != Type::Void && src1.id >= 0) {
            ss << "  ret " << src1.toString();
        } else {
            ss << "  ret";
        }
        break;
    default:
        ss << "  nop";
        break;
    }
    return ss.str();
}

std::string Function::toString() const {
    std::ostringstream ss;
    ss << "fn @" << name << "(";
    for (size_t i = 0; i < params.size(); ++i) {
        if (i > 0) ss << ", ";
        ss << params[i].toString();
    }
    ss << ") -> " << typeToString(returnType) << " {\n";
    for (const auto& b : blocks) {
        ss << b->name << ":\n";
        for (const auto& inst : b->instructions) {
            ss << inst->toString() << "\n";
        }
    }
    ss << "}\n";
    return ss.str();
}

std::string Program::toString() const {
    std::ostringstream ss;
    for (const auto& g : globals) {
        ss << "global @" << g.name << " = " << g.initValue << "\n";
    }
    for (const auto& f : functions) {
        ss << f->toString() << "\n";
    }
    return ss.str();
}

namespace {

struct ConstVal {
    bool valid{false};
    bool isBool{false};
    int64_t val{0};
};

bool isPureRemovableOp(Op op) {
    switch (op) {
    case Op::ConstInt:
    case Op::ConstFloat:
    case Op::ConstBool:
    case Op::ConstStr:
    case Op::Copy:
    case Op::Add:
    case Op::Sub:
    case Op::Mul:
    case Op::Pow:
    case Op::Shl:
    case Op::Shr:
    case Op::BitAnd:
    case Op::BitOr:
    case Op::BitXor:
    case Op::BitNot:
    case Op::Neg:
    case Op::Not:
    case Op::Eq:
    case Op::Ne:
    case Op::Lt:
    case Op::Le:
    case Op::Gt:
    case Op::Ge:
    case Op::IntToFloat:
    case Op::FloatToInt:
    case Op::FuncAddr:
        return true;
    default:
        return false;
    }
}

void removeUnreachableBlocks(Function& fn) {
    if (fn.blocks.empty()) return;
    std::unordered_set<Block*> visited;
    std::vector<Block*> work;
    work.push_back(fn.blocks[0].get());
    visited.insert(fn.blocks[0].get());
    while (!work.empty()) {
        Block* b = work.back();
        work.pop_back();
        for (const auto& inst : b->instructions) {
            if (inst->target && visited.insert(inst->target).second) {
                work.push_back(inst->target);
            }
            if (inst->elseTgt && visited.insert(inst->elseTgt).second) {
                work.push_back(inst->elseTgt);
            }
        }
    }
    if (visited.size() == fn.blocks.size()) return;
    fn.blocks.erase(
        std::remove_if(fn.blocks.begin(), fn.blocks.end(),
                       [&](const std::unique_ptr<Block>& b) { return visited.count(b.get()) == 0; }),
        fn.blocks.end());
}

void unrollConstantLoops(Function& fn) {
    if (fn.blocks.size() < 3) return;

    std::vector<bool> isConst(fn.nextVRegId, false);
    std::vector<int64_t> constVal(fn.nextVRegId, 0);
    std::vector<int> defCount(fn.nextVRegId, 0);
    for (const auto& param : fn.params) {
        if (param.id >= 0 && param.id < fn.nextVRegId) {
            defCount[param.id]++;
        }
    }
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                defCount[inst->dst.id]++;
                if (inst->op == Op::ConstInt) {
                    isConst[inst->dst.id] = true;
                    constVal[inst->dst.id] = inst->intVal;
                }
            }
        }
    }
    for (int v = 0; v < fn.nextVRegId; ++v) {
        if (defCount[v] != 1) isConst[v] = false;
    }

    std::unordered_map<const Block*, std::vector<Block*>> preds;
    for (const auto& b : fn.blocks) {
        if (b->instructions.empty()) continue;
        const Instruction* term = b->instructions.back().get();
        if (term->op == Op::Jmp && term->target) preds[term->target].push_back(b.get());
        else if (term->op == Op::Branch) {
            if (term->target) preds[term->target].push_back(b.get());
            if (term->elseTgt) preds[term->elseTgt].push_back(b.get());
        }
    }

    for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
        Block* header = fn.blocks[bi].get();
        if (header->instructions.size() < 2) continue;
        const Instruction* br = header->instructions.back().get();
        const Instruction* cmp = header->instructions[header->instructions.size() - 2].get();
        if (br->op != Op::Branch || !br->target || !br->elseTgt) continue;
        if (cmp->op != Op::Lt && cmp->op != Op::Le) continue;
        if (cmp->dst.id != br->src1.id) continue;
        if (cmp->src1.type != Type::I64) continue;

        int idxVReg = cmp->src1.id;
        int limitVReg = cmp->src2.id;
        if (idxVReg < 0 || limitVReg < 0 || limitVReg >= fn.nextVRegId || !isConst[limitVReg]) continue;
        int64_t limitVal = constVal[limitVReg];
        int64_t tripCount = (cmp->op == Op::Lt) ? limitVal : (limitVal + 1);
        if (tripCount <= 0 || tripCount > 16) continue;

        auto itPreds = preds.find(header);
        if (itPreds == preds.end() || itPreds->second.size() != 2) continue;
        Block* blk1 = br->target;
        Block* exitBlk = br->elseTgt;
        if (blk1 == header || blk1 == exitBlk) continue;
        if (preds[blk1].size() != 1 || preds[blk1][0] != header) continue;
        if (blk1->instructions.empty()) continue;

        // Collect body instructions from either 1-block or 2-block (bounds-checked) loop body
        Block* blk2 = nullptr;
        Block* latchBlk = blk1;
        std::vector<const Instruction*> bodyInsts;

        const Instruction* term1 = blk1->instructions.back().get();
        if (term1->op == Op::Jmp && term1->target == header) {
            for (size_t k = 0; k + 1 < blk1->instructions.size(); ++k) {
                bodyInsts.push_back(blk1->instructions[k].get());
            }
        } else if (term1->op == Op::Branch && term1->target && term1->elseTgt) {
            Block* nextB = term1->elseTgt;  // else branch is list_ok
            Block* panicB = term1->target;  // then branch is list_oob
            if (preds[nextB].size() != 1 || preds[nextB][0] != blk1) continue;
            if (nextB->instructions.empty() || nextB->instructions.back()->op != Op::Jmp ||
                nextB->instructions.back()->target != header) continue;
            bool isPanic = false;
            for (const auto& pi : panicB->instructions) {
                if (pi->op == Op::SetErr || (pi->op == Op::Call && pi->callName.find("panic") != std::string::npos)) {
                    isPanic = true;
                    break;
                }
            }
            if (!isPanic) continue;

            blk2 = nextB;
            latchBlk = blk2;
            for (size_t k = 0; k + 1 < blk1->instructions.size(); ++k) {
                bodyInsts.push_back(blk1->instructions[k].get());
            }
            for (size_t k = 0; k + 1 < blk2->instructions.size(); ++k) {
                bodyInsts.push_back(blk2->instructions[k].get());
            }
        } else {
            continue;
        }

        if (bodyInsts.empty() || bodyInsts.size() > 48) continue;

        Block* preheader = (itPreds->second[0] == latchBlk) ? itPreds->second[1]
                         : (itPreds->second[1] == latchBlk ? itPreds->second[0] : nullptr);
        if (!preheader) continue;
        if (preheader->instructions.empty() || preheader->instructions.back()->op != Op::Jmp) continue;

        bool initZero = false;
        for (int k = static_cast<int>(preheader->instructions.size()) - 2; k >= 0; --k) {
            const Instruction* pi = preheader->instructions[k].get();
            if (pi->dst.id == idxVReg) {
                if (pi->op == Op::ConstInt && pi->intVal == 0) initZero = true;
                else if (pi->op == Op::Copy && pi->src1.id >= 0 && pi->src1.id < fn.nextVRegId &&
                         isConst[pi->src1.id] && constVal[pi->src1.id] == 0) initZero = true;
                break;
            }
        }
        if (!initZero) continue;

        int stepIdx = -1;
        bool bodyClean = true;
        for (size_t k = 0; k < bodyInsts.size(); ++k) {
            const Instruction* biInst = bodyInsts[k];
            if (biInst->op == Op::Call || biInst->op == Op::CallPtr ||
                biInst->op == Op::Branch || biInst->op == Op::Jmp ||
                biInst->op == Op::Ret || biInst->op == Op::SetErr) {
                bodyClean = false;
                break;
            }
            if (biInst->dst.id == idxVReg) {
                if (stepIdx != -1) { bodyClean = false; break; }
                if (biInst->op == Op::Add && biInst->src1.id == idxVReg &&
                    biInst->src2.id >= 0 && biInst->src2.id < fn.nextVRegId &&
                    isConst[biInst->src2.id] && constVal[biInst->src2.id] == 1) {
                    stepIdx = static_cast<int>(k);
                } else if (biInst->op == Op::Copy && k > 0 &&
                           bodyInsts[k - 1]->op == Op::Add &&
                           bodyInsts[k - 1]->dst.id == biInst->src1.id &&
                           bodyInsts[k - 1]->src1.id == idxVReg &&
                           bodyInsts[k - 1]->src2.id >= 0 &&
                           bodyInsts[k - 1]->src2.id < fn.nextVRegId &&
                           isConst[bodyInsts[k - 1]->src2.id] &&
                           constVal[bodyInsts[k - 1]->src2.id] == 1) {
                    stepIdx = static_cast<int>(k);
                } else {
                    bodyClean = false;
                    break;
                }
            }
        }
        if (!bodyClean || stepIdx < 0) continue;

        // Unroll directly into preheader
        preheader->instructions.pop_back(); // remove Jmp header

        for (int64_t iter = 0; iter < tripCount; ++iter) {
            auto setIdx = std::make_unique<Instruction>();
            setIdx->op = Op::ConstInt;
            setIdx->dst = VReg{idxVReg, Type::I64};
            setIdx->intVal = iter;
            preheader->instructions.push_back(std::move(setIdx));

            std::unordered_map<int, int> localMap;
            for (size_t k = 0; k < bodyInsts.size(); ++k) {
                const Instruction* src = bodyInsts[k];
                if (static_cast<int>(k) == stepIdx) continue;
                if (src->dst.id >= 0 && src->dst.id != idxVReg && defCount[src->dst.id] == 1) {
                    localMap[src->dst.id] = fn.nextVRegId++;
                }
            }
            auto remap = [&](VReg r) -> VReg {
                auto it = localMap.find(r.id);
                if (it != localMap.end()) r.id = it->second;
                return r;
            };

            for (size_t k = 0; k < bodyInsts.size(); ++k) {
                if (static_cast<int>(k) == stepIdx) continue;
                auto cloned = std::make_unique<Instruction>(*bodyInsts[k]);
                cloned->dst = remap(cloned->dst);
                cloned->src1 = remap(cloned->src1);
                cloned->src2 = remap(cloned->src2);
                for (auto& a : cloned->args) a = remap(a);
                preheader->instructions.push_back(std::move(cloned));
            }
        }

        auto finalIdx = std::make_unique<Instruction>();
        finalIdx->op = Op::ConstInt;
        finalIdx->dst = VReg{idxVReg, Type::I64};
        finalIdx->intVal = tripCount;
        preheader->instructions.push_back(std::move(finalIdx));

        auto jmpExit = std::make_unique<Instruction>();
        jmpExit->op = Op::Jmp;
        jmpExit->target = exitBlk;
        preheader->instructions.push_back(std::move(jmpExit));

        header->instructions.clear();
        blk1->instructions.clear();
        if (blk2) blk2->instructions.clear();
    }
}

void unrollLargeScalarLoops(Function& fn) {
    if (fn.blocks.size() < 3) return;

    std::vector<bool> isConst(fn.nextVRegId, false);
    std::vector<int64_t> constVal(fn.nextVRegId, 0);
    std::vector<int> defCount(fn.nextVRegId, 0);
    for (const auto& param : fn.params) {
        if (param.id >= 0 && param.id < fn.nextVRegId) {
            defCount[param.id]++;
        }
    }
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                defCount[inst->dst.id]++;
                if (inst->op == Op::ConstInt) {
                    isConst[inst->dst.id] = true;
                    constVal[inst->dst.id] = inst->intVal;
                }
            }
        }
    }
    for (int v = 0; v < fn.nextVRegId; ++v) {
        if (defCount[v] != 1) isConst[v] = false;
    }

    std::unordered_map<const Block*, std::vector<Block*>> preds;
    for (const auto& b : fn.blocks) {
        if (b->instructions.empty()) continue;
        const Instruction* term = b->instructions.back().get();
        if (term->op == Op::Jmp && term->target) preds[term->target].push_back(b.get());
        else if (term->op == Op::Branch) {
            if (term->target) preds[term->target].push_back(b.get());
            if (term->elseTgt) preds[term->elseTgt].push_back(b.get());
        }
    }

    size_t origSize = fn.blocks.size();
    for (size_t bi = 0; bi < origSize; ++bi) {
        Block* header = fn.blocks[bi].get();
        if (header->instructions.size() < 2) continue;
        const Instruction* br = header->instructions.back().get();
        const Instruction* cmp = header->instructions[header->instructions.size() - 2].get();
        if (br->op != Op::Branch || !br->target || !br->elseTgt) continue;
        if (cmp->op != Op::Lt && cmp->op != Op::Le) continue;
        if (cmp->dst.id != br->src1.id || cmp->src1.type != Type::I64) continue;

        int idxVReg = cmp->src1.id;
        int limitVReg = cmp->src2.id;
        if (idxVReg < 0 || limitVReg < 0 || limitVReg >= fn.nextVRegId) continue;
        if (defCount[limitVReg] != 1) continue;
        if (isConst[limitVReg] && constVal[limitVReg] <= 16) continue;

        auto itPreds = preds.find(header);
        if (itPreds == preds.end() || itPreds->second.size() != 2) continue;
        Block* bodyBlk = br->target;
        Block* exitBlk = br->elseTgt;
        if (bodyBlk == header || bodyBlk == exitBlk) continue;
        if (preds[bodyBlk].size() != 1 || preds[bodyBlk][0] != header) continue;
        if (bodyBlk->instructions.size() < 2) continue;

        const Instruction* term = bodyBlk->instructions.back().get();
        if (term->op != Op::Jmp || term->target != header) continue;

        std::vector<const Instruction*> bodyInsts;
        for (size_t k = 0; k + 1 < bodyBlk->instructions.size(); ++k) {
            bodyInsts.push_back(bodyBlk->instructions[k].get());
        }
        if (bodyInsts.empty() || bodyInsts.size() > 32) continue;

        Block* preheader = (itPreds->second[0] == bodyBlk) ? itPreds->second[1]
                         : (itPreds->second[1] == bodyBlk ? itPreds->second[0] : nullptr);
        if (!preheader || preheader->instructions.empty() || preheader->instructions.back()->op != Op::Jmp) continue;

        int stepIdx = -1;
        bool bodyClean = true;
        for (size_t k = 0; k < bodyInsts.size(); ++k) {
            const Instruction* biInst = bodyInsts[k];
            if (biInst->op == Op::Call || biInst->op == Op::CallPtr ||
                biInst->op == Op::Branch || biInst->op == Op::Jmp ||
                biInst->op == Op::Ret || biInst->op == Op::SetErr ||
                biInst->op == Op::Alloc || biInst->op == Op::Load ||
                biInst->op == Op::Store || biInst->op == Op::SlotAddr) {
                bodyClean = false;
                break;
            }
            if (biInst->dst.id == idxVReg) {
                if (stepIdx != -1) { bodyClean = false; break; }
                if (biInst->op == Op::Add && biInst->src1.id == idxVReg &&
                    biInst->src2.id >= 0 && biInst->src2.id < fn.nextVRegId &&
                    isConst[biInst->src2.id] && constVal[biInst->src2.id] == 1) {
                    stepIdx = static_cast<int>(k);
                } else if (biInst->op == Op::Copy && k > 0 &&
                           bodyInsts[k - 1]->op == Op::Add &&
                           bodyInsts[k - 1]->dst.id == biInst->src1.id &&
                           bodyInsts[k - 1]->src1.id == idxVReg &&
                           bodyInsts[k - 1]->src2.id >= 0 &&
                           bodyInsts[k - 1]->src2.id < fn.nextVRegId &&
                           isConst[bodyInsts[k - 1]->src2.id] &&
                           constVal[bodyInsts[k - 1]->src2.id] == 1) {
                    stepIdx = static_cast<int>(k);
                } else {
                    bodyClean = false;
                    break;
                }
            }
        }
        if (!bodyClean || stepIdx < 0) continue;

        // Build 4x unrolled loop before `header` (which remains as the 0..3 tail loop)
        Block* unrollCond = fn.newBlock(header->name + "_u4_cond");
        Block* unrollBody = fn.newBlock(bodyBlk->name + "_u4_body");

        // Redirect preheader -> unrollCond
        preheader->instructions.back()->target = unrollCond;

        // unrollCond: uLimit = limit - (cmp->op == Op::Lt ? 3 : 4); if (idx < uLimit) goto unrollBody else goto header
        VReg subConst = fn.newVReg(Type::I64);
        auto cInst = std::make_unique<Instruction>();
        cInst->op = Op::ConstInt;
        cInst->dst = subConst;
        cInst->intVal = (cmp->op == Op::Lt) ? 3 : 4;
        unrollCond->instructions.push_back(std::move(cInst));

        VReg uLimit = fn.newVReg(Type::I64);
        auto subInst = std::make_unique<Instruction>();
        subInst->op = Op::Sub;
        subInst->dst = uLimit;
        subInst->src1 = cmp->src2;
        subInst->src2 = subConst;
        unrollCond->instructions.push_back(std::move(subInst));

        VReg uCondReg = fn.newVReg(cmp->dst.type);
        auto uCmp = std::make_unique<Instruction>();
        uCmp->op = Op::Lt;
        uCmp->dst = uCondReg;
        uCmp->src1 = cmp->src1;
        uCmp->src2 = uLimit;
        unrollCond->instructions.push_back(std::move(uCmp));

        auto uBr = std::make_unique<Instruction>();
        uBr->op = Op::Branch;
        uBr->src1 = uCondReg;
        uBr->target = unrollBody;
        uBr->elseTgt = header;
        unrollCond->instructions.push_back(std::move(uBr));

        // Populate unrollBody with 4 copies of bodyInsts
        for (int lane = 0; lane < 4; ++lane) {
            std::unordered_map<int, int> localMap;
            for (const Instruction* src : bodyInsts) {
                if (src->dst.id >= 0 && src->dst.id != idxVReg && defCount[src->dst.id] == 1) {
                    localMap[src->dst.id] = fn.nextVRegId++;
                }
            }
            auto remap = [&](VReg r) -> VReg {
                auto it = localMap.find(r.id);
                if (it != localMap.end()) r.id = it->second;
                return r;
            };
            for (const Instruction* src : bodyInsts) {
                auto cloned = std::make_unique<Instruction>(*src);
                cloned->dst = remap(cloned->dst);
                cloned->src1 = remap(cloned->src1);
                cloned->src2 = remap(cloned->src2);
                for (auto& a : cloned->args) a = remap(a);
                unrollBody->instructions.push_back(std::move(cloned));
            }
        }

        auto backJmp = std::make_unique<Instruction>();
        backJmp->op = Op::Jmp;
        backJmp->target = unrollCond;
        unrollBody->instructions.push_back(std::move(backJmp));
    }
}

static void vectorizeInductionLoopsInFunc(Function& fn) {
    if (fn.blocks.size() < 3 || fn.isExtern || fn.isAsync) return;

    std::vector<bool> isConst(fn.nextVRegId, false);
    std::vector<int64_t> constVal(fn.nextVRegId, 0);
    std::vector<int> defCount(fn.nextVRegId, 0);
    std::vector<const Instruction*> singleDef(fn.nextVRegId, nullptr);

    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                defCount[inst->dst.id]++;
                singleDef[inst->dst.id] = inst.get();
                if (inst->op == Op::ConstInt) {
                    isConst[inst->dst.id] = true;
                    constVal[inst->dst.id] = inst->intVal;
                }
            }
        }
    }
    for (int v = 0; v < fn.nextVRegId; ++v) {
        if (defCount[v] != 1) {
            isConst[v] = false;
            singleDef[v] = nullptr;
        }
    }

    std::unordered_map<const Block*, std::vector<Block*>> preds;
    for (const auto& b : fn.blocks) {
        if (b->instructions.empty()) continue;
        const Instruction* term = b->instructions.back().get();
        if (term->op == Op::Jmp && term->target) preds[term->target].push_back(b.get());
        else if (term->op == Op::Branch) {
            if (term->target) preds[term->target].push_back(b.get());
            if (term->elseTgt) preds[term->elseTgt].push_back(b.get());
        }
    }

    for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
        Block* header = fn.blocks[bi].get();
        if (header->instructions.size() < 2) continue;
        const Instruction* br = header->instructions.back().get();
        const Instruction* cmp = header->instructions[header->instructions.size() - 2].get();
        if (br->op != Op::Branch || !br->target || !br->elseTgt) continue;
        if (cmp->op != Op::Lt) continue;
        if (cmp->dst.id != br->src1.id || cmp->src1.type != Type::I64) continue;

        int idxVReg = cmp->src1.id;
        int limitVReg = cmp->src2.id;
        if (idxVReg < 0 || limitVReg < 0 || limitVReg >= fn.nextVRegId) continue;
        if (defCount[limitVReg] != 1) continue;

        auto itPreds = preds.find(header);
        if (itPreds == preds.end() || itPreds->second.size() != 2) continue;
        Block* bodyBlk = br->target;
        Block* exitBlk = br->elseTgt;
        if (bodyBlk == header || bodyBlk == exitBlk) continue;
        if (preds[bodyBlk].size() != 1 || preds[bodyBlk][0] != header) continue;

        // Follow linear chain of single-predecessor Jmp blocks back to `header`
        std::vector<Block*> chainBlocks;
        std::vector<const Instruction*> chainInsts;
        Block* curB = bodyBlk;
        bool validChain = false;
        for (int hops = 0; hops < 8 && curB; ++hops) {
            if (curB->instructions.empty()) break;
            if (curB != bodyBlk && (preds[curB].size() != 1 || preds[curB][0] != chainBlocks.back())) break;
            chainBlocks.push_back(curB);
            for (size_t k = 0; k + 1 < curB->instructions.size(); ++k) {
                chainInsts.push_back(curB->instructions[k].get());
            }
            const Instruction* term = curB->instructions.back().get();
            if (term->op != Op::Jmp || !term->target) break;
            if (term->target == header) {
                validChain = true;
                break;
            }
            curB = term->target;
        }

        if (!validChain || chainInsts.size() < 2) continue;

        Block* latchBlk = chainBlocks.back();
        Block* preheader = (itPreds->second[0] == latchBlk) ? itPreds->second[1]
                         : (itPreds->second[1] == latchBlk ? itPreds->second[0] : nullptr);
        if (!preheader || preheader->instructions.empty() || preheader->instructions.back()->op != Op::Jmp) continue;

        // Verify body has only pure arithmetic, idx += 1, and acc = acc + val (or acc ^ val)
        int accVReg = -1;
        int accOp = -1; // 0 = Add, 1 = BitXor
        int accValVReg = -1;
        bool hasStep = false;
        bool ok = true;
        std::unordered_map<int, const Instruction*> bodyDefs;

        for (size_t k = 0; k < chainInsts.size(); ++k) {
            const Instruction* ins = chainInsts[k];
            if (ins->op == Op::Call || ins->op == Op::CallPtr || ins->op == Op::Load ||
                ins->op == Op::Store || ins->op == Op::Alloc || ins->op == Op::SlotAddr ||
                ins->op == Op::Branch || ins->op == Op::Jmp || ins->op == Op::Ret ||
                ins->op == Op::SetErr) {
                ok = false;
                break;
            }
            if (ins->dst.id == idxVReg) {
                if (ins->op == Op::Add && ins->src1.id == idxVReg &&
                    ins->src2.id >= 0 && ins->src2.id < fn.nextVRegId &&
                    isConst[ins->src2.id] && constVal[ins->src2.id] == 1) {
                    hasStep = true;
                } else if (ins->op == Op::Copy && k > 0 &&
                           chainInsts[k - 1]->op == Op::Add &&
                           chainInsts[k - 1]->dst.id == ins->src1.id &&
                           chainInsts[k - 1]->src1.id == idxVReg &&
                           chainInsts[k - 1]->src2.id >= 0 &&
                           chainInsts[k - 1]->src2.id < fn.nextVRegId &&
                           isConst[chainInsts[k - 1]->src2.id] &&
                           constVal[chainInsts[k - 1]->src2.id] == 1) {
                    hasStep = true;
                } else {
                    ok = false;
                    break;
                }
            } else if ((ins->op == Op::Add || ins->op == Op::BitXor) &&
                       (ins->src1.id == ins->dst.id || ins->src2.id == ins->dst.id) &&
                       defCount[ins->dst.id] == 2) {
                if (accVReg != -1) { ok = false; break; }
                accVReg = ins->dst.id;
                accOp = (ins->op == Op::Add) ? 0 : 1;
                accValVReg = (ins->src1.id == accVReg) ? ins->src2.id : ins->src1.id;
            } else if (ins->op == Op::Copy && ins->dst.id >= 0 &&
                       bodyDefs.count(ins->src1.id) &&
                       (bodyDefs[ins->src1.id]->op == Op::Add ||
                        bodyDefs[ins->src1.id]->op == Op::BitXor) &&
                       (bodyDefs[ins->src1.id]->src1.id == ins->dst.id ||
                        bodyDefs[ins->src1.id]->src2.id == ins->dst.id)) {
                const Instruction* srcAdd = bodyDefs[ins->src1.id];
                if (accVReg != -1) { ok = false; break; }
                accVReg = ins->dst.id;
                accOp = (srcAdd->op == Op::Add) ? 0 : 1;
                accValVReg = (srcAdd->src1.id == accVReg) ? srcAdd->src2.id : srcAdd->src1.id;
                bodyDefs.erase(ins->src1.id);
            } else if (ins->dst.id >= 0 && ins->dst.id != limitVReg) {
                if (defCount[ins->dst.id] > 2) { ok = false; break; }
                bodyDefs[ins->dst.id] = ins;
            }
        }
        if (!ok || !hasStep || accVReg < 0 || accValVReg < 0) continue;

        // Serialize expression DAG rooted at `accValVReg` into RPN bytecode
        std::string rpn;
        std::vector<VReg> invArgs;
        std::unordered_map<int, int> invArgIdx;

        auto emitConst = [&](int64_t c) {
            rpn.push_back('C');
            const char* p = reinterpret_cast<const char*>(&c);
            rpn.append(p, 8);
        };
        auto emitInv = [&](VReg r) {
            int idx = 0;
            auto it = invArgIdx.find(r.id);
            if (it != invArgIdx.end()) idx = it->second;
            else {
                idx = static_cast<int>(invArgs.size());
                invArgIdx[r.id] = idx;
                invArgs.push_back(r);
            }
            rpn.push_back('V');
            const char* p = reinterpret_cast<const char*>(&idx);
            rpn.append(p, 4);
        };

        auto serialize = [&](auto& self, int vId, int depth) -> bool {
            if (depth > 32 || vId < 0 || vId >= fn.nextVRegId) return false;
            if (vId == idxVReg) {
                rpn.push_back('I');
                return true;
            }
            if (isConst[vId]) {
                emitConst(constVal[vId]);
                return true;
            }
            auto bIt = bodyDefs.find(vId);
            if (bIt == bodyDefs.end()) {
                if (defCount[vId] == 1) {
                    emitInv(VReg{vId, Type::I64});
                    return true;
                }
                return false;
            }
            const Instruction* d = bIt->second;
            if (d->op == Op::ConstInt) {
                emitConst(d->intVal);
                return true;
            }
            if (d->op == Op::Copy) {
                return self(self, d->src1.id, depth + 1);
            }
            char opCh = 0;
            if (d->op == Op::Add) opCh = '+';
            else if (d->op == Op::Sub) opCh = '-';
            else if (d->op == Op::Mul) opCh = '*';
            else if (d->op == Op::BitXor) opCh = '^';
            else if (d->op == Op::BitAnd) opCh = '&';
            else if (d->op == Op::BitOr) opCh = '|';
            else if (d->op == Op::Shl) opCh = '<';
            else if (d->op == Op::Shr) opCh = '>';
            else return false;

            if (!self(self, d->src1.id, depth + 1)) return false;
            if (!self(self, d->src2.id, depth + 1)) return false;
            rpn.push_back(opCh);
            return true;
        };

        if (!serialize(serialize, accValVReg, 0)) continue;

        // Ensure limitVReg is defined in `preheader` if it lived inside `header`
        if (singleDef[limitVReg]) {
            for (const auto& hi : header->instructions) {
                if (hi.get() == singleDef[limitVReg]) {
                    preheader->instructions.insert(
                        preheader->instructions.end() - 1,
                        std::make_unique<Instruction>(*hi));
                    break;
                }
            }
        }

        // Replace loop with Op::SimdIndReduce in preheader
        preheader->instructions.pop_back(); // remove Jmp header

        VReg deltaReg = fn.newVReg(Type::I64);
        auto simdInst = std::make_unique<Instruction>();
        simdInst->op = Op::SimdIndReduce;
        simdInst->dst = deltaReg;
        simdInst->src1 = VReg{idxVReg, Type::I64};
        simdInst->src2 = VReg{limitVReg, Type::I64};
        simdInst->intVal = accOp;
        simdInst->strVal = std::move(rpn);
        simdInst->args = std::move(invArgs);
        preheader->instructions.push_back(std::move(simdInst));

        auto combineAcc = std::make_unique<Instruction>();
        combineAcc->op = (accOp == 0) ? Op::Add : Op::BitXor;
        combineAcc->dst = VReg{accVReg, Type::I64};
        combineAcc->src1 = VReg{accVReg, Type::I64};
        combineAcc->src2 = deltaReg;
        preheader->instructions.push_back(std::move(combineAcc));

        auto setIdxDone = std::make_unique<Instruction>();
        setIdxDone->op = Op::Copy;
        setIdxDone->dst = VReg{idxVReg, Type::I64};
        setIdxDone->src1 = VReg{limitVReg, Type::I64};
        preheader->instructions.push_back(std::move(setIdxDone));

        auto jmpExit = std::make_unique<Instruction>();
        jmpExit->op = Op::Jmp;
        jmpExit->target = exitBlk;
        preheader->instructions.push_back(std::move(jmpExit));

        header->instructions.clear();
        for (Block* cb : chainBlocks) cb->instructions.clear();
        bodyBlk->instructions.clear();
    }
}

// Vectorizes simple array reduction loops: while i < n { acc = acc + arr[i]; i = i + 1 }
void vectorizeReductionLoops(Function& fn) {
    if (fn.blocks.size() < 4) return;

    std::vector<bool> isConst(fn.nextVRegId, false);
    std::vector<int64_t> constVal(fn.nextVRegId, 0);
    std::vector<int> defCount(fn.nextVRegId, 0);
    std::vector<const Instruction*> singleDef(fn.nextVRegId, nullptr);

    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                defCount[inst->dst.id]++;
                singleDef[inst->dst.id] = inst.get();
                if (inst->op == Op::ConstInt) {
                    isConst[inst->dst.id] = true;
                    constVal[inst->dst.id] = inst->intVal;
                }
            }
        }
    }
    for (int v = 0; v < fn.nextVRegId; ++v) {
        if (defCount[v] != 1) {
            isConst[v] = false;
            singleDef[v] = nullptr;
        }
    }

    std::unordered_map<const Block*, std::vector<Block*>> preds;
    for (const auto& b : fn.blocks) {
        if (b->instructions.empty()) continue;
        const Instruction* term = b->instructions.back().get();
        if (term->op == Op::Jmp && term->target) preds[term->target].push_back(b.get());
        else if (term->op == Op::Branch) {
            if (term->target) preds[term->target].push_back(b.get());
            if (term->elseTgt) preds[term->elseTgt].push_back(b.get());
        }
    }

    for (size_t bi = 0; bi < fn.blocks.size(); ++bi) {
        Block* header = fn.blocks[bi].get();
        if (header->instructions.size() < 2) continue;
        const Instruction* br = header->instructions.back().get();
        const Instruction* cmp = header->instructions[header->instructions.size() - 2].get();
        if (br->op != Op::Branch || !br->target || !br->elseTgt) continue;
        if (cmp->op != Op::Lt || cmp->dst.id != br->src1.id || cmp->src1.type != Type::I64) continue;

        int idxVReg = cmp->src1.id;
        int boundVReg = cmp->src2.id;
        if (idxVReg < 0 || boundVReg < 0 || boundVReg >= fn.nextVRegId) continue;
\
        Block* chkBlk = br->target;   // while_body_2
        Block* exitBlk = br->elseTgt; // while_after_3
        if (preds[chkBlk].size() != 1 || preds[chkBlk][0] != header || chkBlk->instructions.empty()) continue;

        const Instruction* chkTerm = chkBlk->instructions.back().get();
        if (chkTerm->op != Op::Branch || !chkTerm->target || !chkTerm->elseTgt) continue;

        // Follow linear chain of bounds-check blocks (1 for a[i], 2 for a[i]*b[i], 3 for dst[i]=a[i]+b[i])
        std::vector<Block*> chkBlocks;
        std::vector<int> listVRegs;
        Block* curChk = br->target; // while_body_2
        Block* panicBlk = nullptr;
        Block* bodyBlk = nullptr;
        bool chainOk = true;

        while (curChk && chkBlocks.size() < 4) {
            if (curChk == header || curChk == exitBlk || curChk->instructions.empty()) {
                chainOk = false;
                break;
            }
            if (chkBlocks.empty()) {
                if (preds[curChk].size() != 1 || preds[curChk][0] != header) { chainOk = false; break; }
            } else {
                if (preds[curChk].size() != 1 || preds[curChk][0] != chkBlocks.back()) { chainOk = false; break; }
            }
            const Instruction* cterm = curChk->instructions.back().get();
            if (cterm->op != Op::Branch || !cterm->target || !cterm->elseTgt) { chainOk = false; break; }

            // Check if cterm->target is an out-of-bounds block (contains SetErr)
            bool targetIsOob = false;
            for (const auto& pi : cterm->target->instructions) {
                if (pi->op == Op::SetErr) { targetIsOob = true; break; }
            }
            if (!targetIsOob) { chainOk = false; break; }

            int lenVReg = -1;
            for (const auto& ci : curChk->instructions) {
                if (ci->op == Op::Ge && ci->src1.id == idxVReg) {
                    lenVReg = ci->src2.id;
                    break;
                }
            }
            if (lenVReg < 0 || lenVReg >= fn.nextVRegId || !singleDef[lenVReg] ||
                singleDef[lenVReg]->op != Op::Load || singleDef[lenVReg]->intVal != 8) {
                chainOk = false;
                break;
            }

            if (!panicBlk) panicBlk = cterm->target;
            chkBlocks.push_back(curChk);
            listVRegs.push_back(singleDef[lenVReg]->src1.id);

            Block* nextB = cterm->elseTgt;
            if (preds[nextB].size() != 1 || preds[nextB][0] != curChk || nextB->instructions.empty()) {
                chainOk = false;
                break;
            }
            if (nextB->instructions.back()->op == Op::Jmp && nextB->instructions.back()->target == header) {
                bodyBlk = nextB;
                break;
            }
            curChk = nextB;
        }

        if (!chainOk || !bodyBlk || chkBlocks.empty() || chkBlocks.size() > 3) continue;

        auto itPreds = preds.find(header);
        if (itPreds == preds.end() || itPreds->second.size() != 2) continue;
        Block* preheader = (itPreds->second[0] == bodyBlk) ? itPreds->second[1]
                         : (itPreds->second[1] == bodyBlk ? itPreds->second[0] : nullptr);
        if (!preheader || preheader->instructions.empty() || preheader->instructions.back()->op != Op::Jmp) continue;

        // Verify idxVReg starts at 0 in preheader
        bool initZero = false;
        for (int k = static_cast<int>(preheader->instructions.size()) - 2; k >= 0; --k) {
            const Instruction* pi = preheader->instructions[k].get();
            if (pi->dst.id == idxVReg) {
                if (pi->op == Op::ConstInt && pi->intVal == 0) initZero = true;
                else if (pi->op == Op::Copy && pi->src1.id >= 0 && pi->src1.id < fn.nextVRegId &&
                         isConst[pi->src1.id] && constVal[pi->src1.id] == 0) initZero = true;
                break;
            }
        }
        if (!initZero) continue;

        // Helper to emit multi-list bounds guard: if (n <= 0) goto exitBlk; if (n > list_k.len) goto panicBlk
        auto emitMultiBoundsGuard = [&](Block* targetSimdBlk) {
            preheader->instructions.pop_back(); // remove Jmp header
            VReg boundReg{boundVReg, Type::I64};
            VReg zeroReg = fn.newVReg(Type::I64);
            auto cZero = std::make_unique<Instruction>();
            cZero->op = Op::ConstInt;
            cZero->dst = zeroReg;
            cZero->intVal = 0;
            preheader->instructions.push_back(std::move(cZero));

            VReg posCmp = fn.newVReg(Type::I8);
            auto cmpPos = std::make_unique<Instruction>();
            cmpPos->op = Op::Gt;
            cmpPos->dst = posCmp;
            cmpPos->src1 = boundReg;
            cmpPos->src2 = zeroReg;
            preheader->instructions.push_back(std::move(cmpPos));

            Block* curGuardBlk = fn.newBlock("simd_guard_0");
            auto posBr = std::make_unique<Instruction>();
            posBr->op = Op::Branch;
            posBr->src1 = posCmp;
            posBr->target = curGuardBlk;
            posBr->elseTgt = exitBlk;
            preheader->instructions.push_back(std::move(posBr));

            for (size_t li = 0; li < listVRegs.size(); ++li) {
                VReg listReg{listVRegs[li], Type::Ptr};
                VReg lenReg = fn.newVReg(Type::I64);
                auto ldLen = std::make_unique<Instruction>();
                ldLen->op = Op::Load;
                ldLen->dst = lenReg;
                ldLen->src1 = listReg;
                ldLen->intVal = 8;
                curGuardBlk->instructions.push_back(std::move(ldLen));

                VReg okCmp = fn.newVReg(Type::I8);
                auto cmpBound = std::make_unique<Instruction>();
                cmpBound->op = Op::Le;
                cmpBound->dst = okCmp;
                cmpBound->src1 = boundReg;
                cmpBound->src2 = lenReg;
                curGuardBlk->instructions.push_back(std::move(cmpBound));

                Block* nextStepBlk = (li + 1 == listVRegs.size())
                                         ? targetSimdBlk
                                         : fn.newBlock("simd_guard_" + std::to_string(li + 1));
                auto guardBr = std::make_unique<Instruction>();
                guardBr->op = Op::Branch;
                guardBr->src1 = okCmp;
                guardBr->target = nextStepBlk;
                guardBr->elseTgt = panicBlk;
                curGuardBlk->instructions.push_back(std::move(guardBr));
                curGuardBlk = nextStepBlk;
            }
        };

        auto clearOldLoop = [&]() {
            header->instructions.clear();
            for (Block* cb : chkBlocks) cb->instructions.clear();
            bodyBlk->instructions.clear();
        };

        // Collect all non-branch instructions across the entire linear chain (chkBlocks + bodyBlk)
        std::vector<const Instruction*> loopInsts;
        for (Block* cb : chkBlocks) {
            for (size_t k = 0; k + 1 < cb->instructions.size(); ++k) {
                loopInsts.push_back(cb->instructions[k].get());
            }
        }
        for (size_t k = 0; k + 1 < bodyBlk->instructions.size(); ++k) {
            loopInsts.push_back(bodyBlk->instructions[k].get());
        }

        // Case 1: Single-array reduction (i64 Add/BitXor or f64 Add)
        if (chkBlocks.size() == 1 && bodyBlk->instructions.size() <= 14) {
            int loadedValVReg = -1;
            Type loadedType = Type::Void;
            int accVReg = -1;
            int reduceKind = -1; // 0 = Add i64, 1 = BitXor i64, 2 = Add f64
            bool hasStep = false;
            bool validBody = true;

            for (size_t k = 0; k < loopInsts.size(); ++k) {
                const Instruction* inst = loopInsts[k];
                if (inst->op == Op::Call || inst->op == Op::CallPtr || inst->op == Op::Store ||
                    inst->op == Op::Branch || inst->op == Op::Jmp || inst->op == Op::Ret) {
                    validBody = false;
                    break;
                }
                if (inst->op == Op::Load && inst->intVal == 0 &&
                    (inst->dst.type == Type::I64 || inst->dst.type == Type::F64)) {
                    loadedValVReg = inst->dst.id;
                    loadedType = inst->dst.type;
                } else if ((inst->op == Op::Add || inst->op == Op::BitXor) && inst->dst.type == loadedType &&
                           inst->dst.id != idxVReg && loadedValVReg >= 0) {
                    if ((inst->src1.id == inst->dst.id && inst->src2.id == loadedValVReg) ||
                        (inst->src2.id == inst->dst.id && inst->src1.id == loadedValVReg)) {
                        accVReg = inst->dst.id;
                        if (loadedType == Type::F64 && inst->op == Op::Add) reduceKind = 2;
                        else if (loadedType == Type::I64) reduceKind = (inst->op == Op::BitXor) ? 1 : 0;
                    }
                } else if (inst->op == Op::Copy && loadedValVReg >= 0 && k > 0) {
                    const Instruction* prev = loopInsts[k - 1];
                    if ((prev->op == Op::Add || prev->op == Op::BitXor) && prev->dst.id == inst->src1.id &&
                        prev->dst.type == loadedType && inst->dst.id != idxVReg) {
                        if ((prev->src1.id == inst->dst.id && prev->src2.id == loadedValVReg) ||
                            (prev->src2.id == inst->dst.id && prev->src1.id == loadedValVReg)) {
                            accVReg = inst->dst.id;
                            if (loadedType == Type::F64 && prev->op == Op::Add) reduceKind = 2;
                            else if (loadedType == Type::I64) reduceKind = (prev->op == Op::BitXor) ? 1 : 0;
                        }
                    }
                }
                if (inst->dst.id == idxVReg) hasStep = true;
            }

            if (validBody && accVReg >= 0 && reduceKind >= 0 && hasStep) {
                Block* simdBlk = fn.newBlock("simd_reduce");
                emitMultiBoundsGuard(simdBlk);

                VReg dataPtr = fn.newVReg(Type::Ptr);
                auto ldPtr = std::make_unique<Instruction>();
                ldPtr->op = Op::Load;
                ldPtr->dst = dataPtr;
                ldPtr->src1 = VReg{listVRegs[0], Type::Ptr};
                ldPtr->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldPtr));

                VReg vecRes = fn.newVReg(loadedType);
                auto simdInst = std::make_unique<Instruction>();
                simdInst->op = Op::SimdVecReduce;
                simdInst->dst = vecRes;
                simdInst->src1 = dataPtr;
                simdInst->src2 = VReg{boundVReg, Type::I64};
                simdInst->intVal = reduceKind;
                simdBlk->instructions.push_back(std::move(simdInst));
                auto combineInst = std::make_unique<Instruction>();
                combineInst->op = (reduceKind == 1) ? Op::BitXor : Op::Add;
                combineInst->dst = VReg{accVReg, loadedType};
                combineInst->src1 = VReg{accVReg, loadedType};
                combineInst->src2 = vecRes;
                simdBlk->instructions.push_back(std::move(combineInst));
                auto setFinalIdx = std::make_unique<Instruction>();
                setFinalIdx->op = Op::Copy;
                setFinalIdx->dst = VReg{idxVReg, Type::I64};
                setFinalIdx->src1 = VReg{boundVReg, Type::I64};
                simdBlk->instructions.push_back(std::move(setFinalIdx));
                auto jmpDone = std::make_unique<Instruction>();
                jmpDone->op = Op::Jmp;
                jmpDone->target = exitBlk;
                simdBlk->instructions.push_back(std::move(jmpDone));
                clearOldLoop();
                continue;
            }
        }
        // Case 2: Two-array f64 dot product: while i < n { acc = acc + a[i] * b[i]; i = i + 1 }
        if (chkBlocks.size() == 2 && bodyBlk->instructions.size() <= 20) {
            std::vector<int> f64Loads;
            int mulVReg = -1;
            int accVReg = -1;
            bool hasStep = false;
            bool validBody = true;
            for (size_t k = 0; k < loopInsts.size(); ++k) {
                const Instruction* inst = loopInsts[k];
                if (inst->op == Op::Call || inst->op == Op::CallPtr || inst->op == Op::Store ||
                    inst->op == Op::Branch || inst->op == Op::Jmp || inst->op == Op::Ret) {
                    validBody = false;
                    break;
                }
                if (inst->op == Op::Load && inst->intVal == 0 && inst->dst.type == Type::F64) {
                    f64Loads.push_back(inst->dst.id);
                } else if (inst->op == Op::Mul && inst->dst.type == Type::F64 && f64Loads.size() == 2) {
                    if ((inst->src1.id == f64Loads[0] && inst->src2.id == f64Loads[1]) ||
                    (inst->src1.id == f64Loads[1] && inst->src2.id == f64Loads[0])) {
                        mulVReg = inst->dst.id;
                    }
                } else if (inst->op == Op::Add && inst->dst.type == Type::F64 && mulVReg >= 0) {
                    if (inst->src1.id == inst->dst.id && inst->src2.id == mulVReg) accVReg = inst->dst.id;
                    else if (inst->src2.id == inst->dst.id && inst->src1.id == mulVReg) accVReg = inst->dst.id;
                } else if (inst->op == Op::Copy && mulVReg >= 0 && k > 0) {
                    const Instruction* prev = loopInsts[k - 1];
                    if (prev->op == Op::Add && prev->dst.id == inst->src1.id && prev->dst.type == Type::F64) {
                    if ((prev->src1.id == inst->dst.id && prev->src2.id == mulVReg) ||
                        (prev->src2.id == inst->dst.id && prev->src1.id == mulVReg)) {
                            accVReg = inst->dst.id;
                    }
                }
                }
                if (inst->dst.id == idxVReg) hasStep = true;
            }   
            if (validBody && f64Loads.size() == 2 && mulVReg >= 0 && accVReg >= 0 && hasStep) {
                Block* simdBlk = fn.newBlock("simd_dot_f64");
                emitMultiBoundsGuard(simdBlk);
                VReg aPtr = fn.newVReg(Type::Ptr);
                auto ldA = std::make_unique<Instruction>();
                ldA->op = Op::Load; ldA->dst = aPtr; ldA->src1 = VReg{listVRegs[0], Type::Ptr}; ldA->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldA));
                VReg bPtr = fn.newVReg(Type::Ptr);
                auto ldB = std::make_unique<Instruction>();
                ldB->op = Op::Load; ldB->dst = bPtr; ldB->src1 = VReg{listVRegs[1], Type::Ptr}; ldB->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldB));
                VReg dotRes = fn.newVReg(Type::F64);
                auto dotInst = std::make_unique<Instruction>();
                dotInst->op = Op::SimdVecDotF64;
                dotInst->dst = dotRes;
                dotInst->src1 = aPtr;
                dotInst->src2 = bPtr;
                dotInst->args.push_back(VReg{boundVReg, Type::I64});
                simdBlk->instructions.push_back(std::move(dotInst));
                auto addAcc = std::make_unique<Instruction>();
                addAcc->op = Op::Add;
                addAcc->dst = VReg{accVReg, Type::F64};
                addAcc->src1 = VReg{accVReg, Type::F64};
                addAcc->src2 = dotRes;
                simdBlk->instructions.push_back(std::move(addAcc));
                auto setFinalIdx = std::make_unique<Instruction>();
                setFinalIdx->op = Op::Copy;
                setFinalIdx->dst = VReg{idxVReg, Type::I64};
                setFinalIdx->src1 = VReg{boundVReg, Type::I64};
                simdBlk->instructions.push_back(std::move(setFinalIdx));
                auto jmpDone = std::make_unique<Instruction>();
                jmpDone->op = Op::Jmp;
                jmpDone->target = exitBlk;
                simdBlk->instructions.push_back(std::move(jmpDone));
                clearOldLoop();
                continue;
            }
        }
        // Case 3: Elementwise array map store: while i < n { dst[i] = a[i] op b[i]; i = i + 1 }
        if (chkBlocks.size() == 3 && bodyBlk->instructions.size() <= 24) {
            std::vector<std::pair<int, Type>> loads;
            int aluVReg = -1;
            int mapKind = -1; // 0=Add i64, 1=Sub i64, 2=BitXor i64, 3=Add f64, 4=Sub f64, 5=Mul f64
            bool hasStore = false;
            bool hasStep = false;
            bool validBody = true;
            for (size_t k = 0; k < loopInsts.size(); ++k) {
                const Instruction* inst = loopInsts[k];
                if (inst->op == Op::Call || inst->op == Op::CallPtr ||
                    inst->op == Op::Branch || inst->op == Op::Jmp || inst->op == Op::Ret) {
                    validBody = false;
                    break;
                }
                if (inst->op == Op::Load && inst->intVal == 0 &&
                    (inst->dst.type == Type::I64 || inst->dst.type == Type::F64)) {
                    loads.push_back({inst->dst.id, inst->dst.type});
                } else if (loads.size() == 2 && loads[0].second == loads[1].second &&
                        inst->dst.type == loads[0].second &&
                        inst->src1.id == loads[0].first && inst->src2.id == loads[1].first) {
                    Type elemT = loads[0].second;
                    if (elemT == Type::I64) {
                        if (inst->op == Op::Add) { aluVReg = inst->dst.id; mapKind = 0; }
                        else if (inst->op == Op::Sub) { aluVReg = inst->dst.id; mapKind = 1; }
                        else if (inst->op == Op::BitXor) { aluVReg = inst->dst.id; mapKind = 2; }
                    } else if (elemT == Type::F64) {
                        if (inst->op == Op::Add) { aluVReg = inst->dst.id; mapKind = 3; }
                        else if (inst->op == Op::Sub) { aluVReg = inst->dst.id; mapKind = 4; }
                        else if (inst->op == Op::Mul) { aluVReg = inst->dst.id; mapKind = 5; }
                    }
                } else if (inst->op == Op::Store && inst->intVal == 0 && aluVReg >= 0 &&
                inst->src2.id == aluVReg) {
                hasStore = true;
                }
                if (inst->dst.id == idxVReg) hasStep = true;
            }
            if (validBody && loads.size() == 2 && mapKind >= 0 && hasStore && hasStep) {
                Block* simdBlk = fn.newBlock("simd_map");
                emitMultiBoundsGuard(simdBlk);
                VReg aPtr = fn.newVReg(Type::Ptr);
                auto ldA = std::make_unique<Instruction>();
                ldA->op = Op::Load; ldA->dst = aPtr; ldA->src1 = VReg{listVRegs[0], Type::Ptr}; ldA->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldA));

                VReg bPtr = fn.newVReg(Type::Ptr);
                auto ldB = std::make_unique<Instruction>();
                ldB->op = Op::Load; ldB->dst = bPtr; ldB->src1 = VReg{listVRegs[1], Type::Ptr}; ldB->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldB));

                VReg dstPtr = fn.newVReg(Type::Ptr);
                auto ldDst = std::make_unique<Instruction>();
                ldDst->op = Op::Load; ldDst->dst = dstPtr; ldDst->src1 = VReg{listVRegs[2], Type::Ptr}; ldDst->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldDst));
                auto mapInst = std::make_unique<Instruction>();
                mapInst->op = Op::SimdVecMap;
                mapInst->src1 = dstPtr;
                mapInst->src2 = aPtr;
                mapInst->args.push_back(bPtr);
                mapInst->args.push_back(VReg{boundVReg, Type::I64});
                mapInst->intVal = mapKind;
                simdBlk->instructions.push_back(std::move(mapInst));
                auto setFinalIdx = std::make_unique<Instruction>();
                setFinalIdx->op = Op::Copy;
                setFinalIdx->dst = VReg{idxVReg, Type::I64};
                setFinalIdx->src1 = VReg{boundVReg, Type::I64};
                simdBlk->instructions.push_back(std::move(setFinalIdx));
                auto jmpDone = std::make_unique<Instruction>();
                jmpDone->op = Op::Jmp;
                jmpDone->target = exitBlk;
                simdBlk->instructions.push_back(std::move(jmpDone));
                clearOldLoop();
                continue;
            }
        }

        // Case 4: Scalar-vector elementwise map: while i < n { dst[i] = a[i] op scalar; i = i + 1 }
        if (chkBlocks.size() == 2 && loopInsts.size() <= 20) {
            int loadedVReg = -1;
            Type loadedType = Type::Void;
            int aluVReg = -1;
            int scalarVReg = -1;
            int mapKind = -1; // 0=Add i64, 1=Sub i64, 2=BitXor i64, 3=Add f64, 4=Sub f64, 5=Mul f64
            bool hasStore = false;
            bool hasStep = false;
            bool validBody = true;

            for (size_t k = 0; k < loopInsts.size(); ++k) {
                const Instruction* inst = loopInsts[k];
                if (inst->op == Op::Call || inst->op == Op::CallPtr ||
                    inst->op == Op::Branch || inst->op == Op::Jmp || inst->op == Op::Ret) {
                    validBody = false;
                    break;
                }
                if (inst->op == Op::Load && inst->intVal == 0 &&
                    (inst->dst.type == Type::I64 || inst->dst.type == Type::F64)) {
                    loadedVReg = inst->dst.id;
                    loadedType = inst->dst.type;
                } else if (loadedVReg >= 0 && inst->dst.type == loadedType &&
                           (inst->src1.id == loadedVReg || inst->src2.id == loadedVReg)) {
                    int other = (inst->src1.id == loadedVReg) ? inst->src2.id : inst->src1.id;
                    if (other != idxVReg && other != loadedVReg) {
                        if (loadedType == Type::I64) {
                            if (inst->op == Op::Add) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 0; }
                            else if (inst->op == Op::Sub && inst->src1.id == loadedVReg) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 1; }
                            else if (inst->op == Op::BitXor) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 2; }
                        } else if (loadedType == Type::F64) {
                            if (inst->op == Op::Add) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 3; }
                            else if (inst->op == Op::Sub && inst->src1.id == loadedVReg) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 4; }
                            else if (inst->op == Op::Mul) { aluVReg = inst->dst.id; scalarVReg = other; mapKind = 5; }
                        }
                    }
                } else if (inst->op == Op::Store && inst->intVal == 0 && aluVReg >= 0 && inst->src2.id == aluVReg) {
                    hasStore = true;
                }
                if (inst->dst.id == idxVReg) hasStep = true;
            }

            if (validBody && mapKind >= 0 && scalarVReg >= 0 && hasStore && hasStep) {
                Block* simdBlk = fn.newBlock("simd_map_scalar");
                emitMultiBoundsGuard(simdBlk);

                // In `dst[i] = a[i] op scalar`, listVRegs[0] is a, listVRegs[1] is dst
                VReg aPtr = fn.newVReg(Type::Ptr);
                auto ldA = std::make_unique<Instruction>();
                ldA->op = Op::Load; ldA->dst = aPtr; ldA->src1 = VReg{listVRegs[0], Type::Ptr}; ldA->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldA));

                VReg dstPtr = fn.newVReg(Type::Ptr);
                auto ldDst = std::make_unique<Instruction>();
                ldDst->op = Op::Load; ldDst->dst = dstPtr; ldDst->src1 = VReg{listVRegs[1], Type::Ptr}; ldDst->intVal = 0;
                simdBlk->instructions.push_back(std::move(ldDst));

                auto msInst = std::make_unique<Instruction>();
                msInst->op = Op::SimdVecMapScalar;
                msInst->src1 = dstPtr;
                msInst->src2 = aPtr;
                msInst->args.push_back(VReg{scalarVReg, loadedType});
                msInst->args.push_back(VReg{boundVReg, Type::I64});
                msInst->intVal = mapKind;
                simdBlk->instructions.push_back(std::move(msInst));

                auto setFinalIdx = std::make_unique<Instruction>();
                setFinalIdx->op = Op::Copy;
                setFinalIdx->dst = VReg{idxVReg, Type::I64};
                setFinalIdx->src1 = VReg{boundVReg, Type::I64};
                simdBlk->instructions.push_back(std::move(setFinalIdx));

                auto jmpDone = std::make_unique<Instruction>();
                jmpDone->op = Op::Jmp;
                jmpDone->target = exitBlk;
                simdBlk->instructions.push_back(std::move(jmpDone));

                clearOldLoop();
                continue;
            }
        }
        vectorizeInductionLoopsInFunc(fn);
    }
}

bool scalarReplaceAllocas(Function& fn) {
    if (fn.blocks.empty() || fn.isExtern || fn.isAsync) return false;

    std::vector<int> defCount(static_cast<size_t>(fn.nextVRegId) + 1, 0);
    for (const auto& p : fn.params) {
        if (p.id >= 0 && p.id < fn.nextVRegId) defCount[p.id]++;
    }
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                defCount[inst->dst.id]++;
            }
        }
    }

    struct AllocaCandidate {
        int rootId{-1};
        bool escapes{false};
        std::unordered_map<int64_t, Type> fieldTypes;
    };

    std::unordered_map<int, AllocaCandidate> cands;
    std::unordered_map<int, int> regToRoot; // vreg id -> root alloca ptr id

    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->op == Op::Alloc && inst->dst.id >= 0 &&
                inst->dst.id < fn.nextVRegId && defCount[inst->dst.id] == 1) {
                AllocaCandidate ac;
                ac.rootId = inst->dst.id;
                cands[ac.rootId] = std::move(ac);
                regToRoot[inst->dst.id] = inst->dst.id;
            }
        }
    }
    if (cands.empty()) return false;

    // Propagate single-def Copy aliases: `v2 = Copy v1`
    bool aliasChanged = true;
    while (aliasChanged) {
        aliasChanged = false;
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->op == Op::Copy && inst->dst.id >= 0 &&
                    inst->dst.id < fn.nextVRegId && defCount[inst->dst.id] == 1) {
                    auto it = regToRoot.find(inst->src1.id);
                    if (it != regToRoot.end() && regToRoot.find(inst->dst.id) == regToRoot.end()) {
                        regToRoot[inst->dst.id] = it->second;
                        aliasChanged = true;
                    }
                }
            }
        }
    }

    auto markEscape = [&](int id) {
        auto it = regToRoot.find(id);
        if (it != regToRoot.end()) {
            cands[it->second].escapes = true;
        }
    };

    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            if (inst->op == Op::Alloc && regToRoot.count(inst->dst.id)) {
                continue;
            }
            if (inst->op == Op::Copy && regToRoot.count(inst->src1.id) &&
                regToRoot.count(inst->dst.id) &&
                regToRoot[inst->src1.id] == regToRoot[inst->dst.id]) {
                continue;
            }
            if (inst->op == Op::Store && regToRoot.count(inst->src1.id)) {
                markEscape(inst->src2.id);
                for (const auto& a : inst->args) markEscape(a.id);
                int root = regToRoot[inst->src1.id];
                auto& ac = cands[root];
                if (ac.fieldTypes.find(inst->intVal) == ac.fieldTypes.end()) {
                    ac.fieldTypes[inst->intVal] = (inst->src2.type != Type::Void) ? inst->src2.type : Type::I64;
                }
                continue;
            }
            if (inst->op == Op::Load && regToRoot.count(inst->src1.id)) {
                markEscape(inst->src2.id);
                for (const auto& a : inst->args) markEscape(a.id);
                int root = regToRoot[inst->src1.id];
                auto& ac = cands[root];
                if (inst->dst.type == Type::Ptr) {
                    ac.escapes = true;
                }
                Type lt = (inst->dst.type != Type::Void) ? inst->dst.type : Type::I64;
                ac.fieldTypes[inst->intVal] = lt;
                continue;
            }
            markEscape(inst->src1.id);
            markEscape(inst->src2.id);
            for (const auto& a : inst->args) markEscape(a.id);
        }
    }

    std::unordered_map<int, std::unordered_map<int64_t, VReg>> scalarMap;
    std::vector<Instruction> initZeroInsts;
    for (auto& [rootId, ac] : cands) {
        if (ac.escapes || ac.fieldTypes.empty()) continue;
        for (const auto& [off, fType] : ac.fieldTypes) {
            VReg sr = fn.newVReg(fType);
            scalarMap[rootId][off] = sr;
            Instruction z;
            z.op = (fType == Type::F64) ? Op::ConstFloat : Op::ConstInt;
            z.dst = sr;
            z.intVal = 0;
            z.floatVal = 0.0;
            initZeroInsts.push_back(std::move(z));
        }
    }
    if (scalarMap.empty()) return false;

    for (auto it = initZeroInsts.rbegin(); it != initZeroInsts.rend(); ++it) {
        auto ins = std::make_unique<Instruction>(std::move(*it));
        fn.blocks[0]->instructions.insert(fn.blocks[0]->instructions.begin(), std::move(ins));
    }

    for (auto& b : fn.blocks) {
        for (auto& inst : b->instructions) {
            if (inst->op == Op::Alloc && scalarMap.count(inst->dst.id)) {
                inst->op = Op::ConstInt;
                inst->src1 = VReg{};
                inst->src2 = VReg{};
                inst->intVal = 0;
            } else if (inst->op == Op::Copy && regToRoot.count(inst->dst.id) &&
                       scalarMap.count(regToRoot[inst->dst.id])) {
                inst->op = Op::ConstInt;
                inst->src1 = VReg{};
                inst->src2 = VReg{};
                inst->intVal = 0;
            } else if (inst->op == Op::Store && regToRoot.count(inst->src1.id) &&
                       scalarMap.count(regToRoot[inst->src1.id])) {
                int root = regToRoot[inst->src1.id];
                VReg targetReg = scalarMap[root][inst->intVal];
                VReg valReg = inst->src2;
                inst->op = Op::Copy;
                inst->dst = targetReg;
                inst->src1 = valReg;
                inst->src2 = VReg{};
                inst->intVal = 0;
            } else if (inst->op == Op::Load && regToRoot.count(inst->src1.id) &&
                       scalarMap.count(regToRoot[inst->src1.id])) {
                int root = regToRoot[inst->src1.id];
                VReg srcReg = scalarMap[root][inst->intVal];
                inst->op = Op::Copy;
                inst->src1 = srcReg;
                inst->src2 = VReg{};
                inst->intVal = 0;
            }
        }
    }

    return true;
}

void optimizeFunction(Function& fn) {
    for (int iter = 0; iter < 4; ++iter) {
        bool changed = false;

        removeUnreachableBlocks(fn);

        if (scalarReplaceAllocas(fn)) changed = true;

        // Count definitions per VReg to identify immutable (single-def) values.
        std::vector<int> defCount(static_cast<size_t>(fn.nextVRegId) + 1, 0);
        std::vector<const Instruction*> singleDefInst(static_cast<size_t>(fn.nextVRegId) + 1, nullptr);
        for (const auto& p : fn.params) {
            if (p.id >= 0 && p.id < fn.nextVRegId) {
                defCount[p.id]++;
            }
        }
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->dst.id >= 0 && inst->dst.id < fn.nextVRegId) {
                    defCount[inst->dst.id]++;
                    singleDefInst[inst->dst.id] = inst.get();
                }
            }
        }

        std::vector<ConstVal> globalConsts(static_cast<size_t>(fn.nextVRegId) + 1);
        for (int id = 0; id < fn.nextVRegId; ++id) {
            if (defCount[id] == 1 && singleDefInst[id]) {
                const Instruction* di = singleDefInst[id];
                if (di->op == Op::ConstInt) {
                    globalConsts[id] = {true, false, di->intVal};
                } else if (di->op == Op::ConstBool) {
                    globalConsts[id] = {true, true, di->intVal != 0 ? 1 : 0};
                }
            }
        }
        auto resolveAlias = [&](VReg r) -> VReg {
            if (r.id < 0 || r.id >= fn.nextVRegId || defCount[r.id] != 1) return r;
            VReg cur = r;
            for (int hop = 0; hop < 8; ++hop) {
                if (cur.id < 0 || cur.id >= fn.nextVRegId || defCount[cur.id] != 1) break;
                const Instruction* di = singleDefInst[cur.id];
                if (!di || di->op != Op::Copy) break;
                if (di->src1.id < 0 || di->src1.id >= fn.nextVRegId) break;
                if (defCount[di->src1.id] != 1 || di->src1.type != cur.type) break;
                cur = di->src1;
                changed = true;
            }
            return cur;
        };

        // Pass 1: Copy propagation + local constant folding + algebraic identities.
        for (const auto& b : fn.blocks) {
            std::unordered_map<int, ConstVal> localConsts;
            auto getConst = [&](const VReg& r) -> ConstVal {
                if (r.id < 0 || r.id >= static_cast<int>(globalConsts.size())) return {};
                if (globalConsts[r.id].valid) return globalConsts[r.id];
                auto it = localConsts.find(r.id);
                if (it != localConsts.end()) return it->second;
                return {};
            };

            for (size_t idx = 0; idx < b->instructions.size(); ++idx) {
                Instruction* inst = b->instructions[idx].get();
                if (inst->src1.id >= 0) {
                    VReg nr = resolveAlias(inst->src1);
                    if (nr.id != inst->src1.id) inst->src1 = nr;
                }
                if (inst->src2.id >= 0) {
                    VReg nr = resolveAlias(inst->src2);
                    if (nr.id != inst->src2.id) inst->src2 = nr;
                }
                for (auto& a : inst->args) {
                    if (a.id >= 0) {
                        VReg nr = resolveAlias(a);
                        if (nr.id != a.id) a = nr;
                    }
                }

                bool dstIsFloat = (inst->dst.type == Type::F64 ||
                                   inst->src1.type == Type::F64 ||
                                   inst->src2.type == Type::F64);

                if (inst->op == Op::Branch) {
                    ConstVal cv = getConst(inst->src1);
                    if (cv.valid) {
                        Block* chosen = (cv.val != 0) ? inst->target : inst->elseTgt;
                        inst->op = Op::Jmp;
                        inst->src1 = VReg{};
                        inst->target = chosen;
                        inst->elseTgt = nullptr;
                        changed = true;
                    }
                } else if (!dstIsFloat) {
                    ConstVal c1 = getConst(inst->src1);
                    ConstVal c2 = getConst(inst->src2);
                    Type opType = (inst->op == Op::Eq || inst->op == Op::Ne ||
                                   inst->op == Op::Lt || inst->op == Op::Le ||
                                   inst->op == Op::Gt || inst->op == Op::Ge)
                                      ? inst->src1.type
                                      : inst->dst.type;
                    auto maskVal = [&](int64_t v) -> int64_t {
                        return (opType == Type::U32)
                                   ? static_cast<int64_t>(static_cast<uint32_t>(v))
                                   : v;
                    };

                    if (inst->op == Op::Copy && c1.valid) {
                        inst->op = c1.isBool ? Op::ConstBool : Op::ConstInt;
                        inst->intVal = c1.isBool ? c1.val : maskVal(c1.val);
                        inst->src1 = VReg{};
                        changed = true;
                    } else if (inst->op == Op::Neg && c1.valid) {
                        int64_t r = (c1.val == std::numeric_limits<int64_t>::min())
                                        ? c1.val
                                        : -c1.val;
                        inst->op = Op::ConstInt;
                        inst->intVal = maskVal(r);
                        inst->src1 = VReg{};
                        changed = true;
                    } else if (inst->op == Op::Not && c1.valid) {
                        inst->op = Op::ConstBool;
                        inst->intVal = (c1.val == 0) ? 1 : 0;
                        inst->src1 = VReg{};
                        changed = true;
                    } else if (inst->op == Op::BitNot && c1.valid) {
                        inst->op = Op::ConstInt;
                        inst->intVal = maskVal(~c1.val);
                        inst->src1 = VReg{};
                        changed = true;
                    } else if (c1.valid && c2.valid) {
                        bool folded = false;
                        bool outBool = false;
                        int64_t r = 0;

                        if (opType == Type::U32) {
                            uint32_t a32 = static_cast<uint32_t>(c1.val);
                            uint32_t b32 = static_cast<uint32_t>(c2.val);
                            switch (inst->op) {
                            case Op::Add:    r = a32 + b32; folded = true; break;
                            case Op::Sub:    r = a32 - b32; folded = true; break;
                            case Op::Mul:    r = a32 * b32; folded = true; break;
                            case Op::Div:    if (b32 != 0) { r = a32 / b32; folded = true; } break;
                            case Op::Mod:    if (b32 != 0) { r = a32 % b32; folded = true; } break;
                            case Op::Shl:    if (c2.val >= 0 && c2.val < 32) { r = a32 << c2.val; folded = true; } break;
                            case Op::Shr:    if (c2.val >= 0 && c2.val < 32) { r = a32 >> c2.val; folded = true; } break;
                            case Op::BitAnd: r = a32 & b32; folded = true; break;
                            case Op::BitOr:  r = a32 | b32; folded = true; break;
                            case Op::BitXor: r = a32 ^ b32; folded = true; break;
                            case Op::Eq:     r = (a32 == b32) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ne:     r = (a32 != b32) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Lt:     r = (a32 < b32) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Le:     r = (a32 <= b32) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Gt:     r = (a32 > b32) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ge:     r = (a32 >= b32) ? 1 : 0; folded = true; outBool = true; break;
                            default: break;
                            }
                        } else if (opType == Type::U64) {
                            uint64_t u1 = static_cast<uint64_t>(c1.val);
                            uint64_t u2 = static_cast<uint64_t>(c2.val);
                            switch (inst->op) {
                            case Op::Add:    r = static_cast<int64_t>(u1 + u2); folded = true; break;
                            case Op::Sub:    r = static_cast<int64_t>(u1 - u2); folded = true; break;
                            case Op::Mul:    r = static_cast<int64_t>(u1 * u2); folded = true; break;
                            case Op::Div:    if (u2 != 0) { r = static_cast<int64_t>(u1 / u2); folded = true; } break;
                            case Op::Mod:    if (u2 != 0) { r = static_cast<int64_t>(u1 % u2); folded = true; } break;
                            case Op::Shl:    if (c2.val >= 0 && c2.val < 64) { r = static_cast<int64_t>(u1 << c2.val); folded = true; } break;
                            case Op::Shr:    if (c2.val >= 0 && c2.val < 64) { r = static_cast<int64_t>(u1 >> c2.val); folded = true; } break;
                            case Op::BitAnd: r = static_cast<int64_t>(u1 & u2); folded = true; break;
                            case Op::BitOr:  r = static_cast<int64_t>(u1 | u2); folded = true; break;
                            case Op::BitXor: r = static_cast<int64_t>(u1 ^ u2); folded = true; break;
                            case Op::Eq:     r = (u1 == u2) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ne:     r = (u1 != u2) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Lt:     r = (u1 < u2) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Le:     r = (u1 <= u2) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Gt:     r = (u1 > u2) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ge:     r = (u1 >= u2) ? 1 : 0; folded = true; outBool = true; break;
                            default: break;
                            }
                        } else {
                            uint64_t u1 = static_cast<uint64_t>(c1.val);
                            uint64_t u2 = static_cast<uint64_t>(c2.val);
                            switch (inst->op) {
                            case Op::Add: r = static_cast<int64_t>(u1 + u2); folded = true; break;
                            case Op::Sub: r = static_cast<int64_t>(u1 - u2); folded = true; break;
                            case Op::Mul: r = static_cast<int64_t>(u1 * u2); folded = true; break;
                            case Op::Div:
                                if (c2.val != 0 && !(c1.val == std::numeric_limits<int64_t>::min() && c2.val == -1)) {
                                    r = c1.val / c2.val;
                                    folded = true;
                                }
                                break;
                            case Op::Mod:
                                if (c2.val != 0 && !(c1.val == std::numeric_limits<int64_t>::min() && c2.val == -1)) {
                                    r = c1.val % c2.val;
                                    folded = true;
                                }
                                break;
                            case Op::Shl:
                                if (c2.val >= 0 && c2.val < 64) { r = static_cast<int64_t>(u1 << c2.val); folded = true; }
                                break;
                            case Op::Shr:
                                if (c2.val >= 0 && c2.val < 64) { r = c1.val >> c2.val; folded = true; }
                                break;
                            case Op::BitAnd: r = c1.val & c2.val; folded = true; break;
                            case Op::BitOr:  r = c1.val | c2.val; folded = true; break;
                            case Op::BitXor: r = c1.val ^ c2.val; folded = true; break;
                            case Op::Eq: r = (c1.val == c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ne: r = (c1.val != c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Lt: r = (c1.val < c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Le: r = (c1.val <= c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Gt: r = (c1.val > c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            case Op::Ge: r = (c1.val >= c2.val) ? 1 : 0; folded = true; outBool = true; break;
                            default: break;
                            }
                        }

                        if (folded) {
                            inst->op = outBool ? Op::ConstBool : Op::ConstInt;
                            inst->intVal = outBool ? r : maskVal(r);
                            inst->src1 = VReg{};
                            inst->src2 = VReg{};
                            changed = true;
                        }
                    } else {
                        // Algebraic identities with one constant or identical operands
                        auto makeCopy = [&](VReg src) {
                            inst->op = Op::Copy;
                            inst->src1 = src;
                            inst->src2 = VReg{};
                            changed = true;
                        };
                        auto makeConst = [&](int64_t v, bool isB = false) {
                            inst->op = isB ? Op::ConstBool : Op::ConstInt;
                            inst->intVal = v;
                            inst->src1 = VReg{};
                            inst->src2 = VReg{};
                            changed = true;
                        };
                        int64_t allOnes = (opType == Type::U32) ? 0xFFFFFFFFLL : -1LL;
                        switch (inst->op) {
                        case Op::Add:
                            if (c2.valid && c2.val == 0) makeCopy(inst->src1);
                            else if (c1.valid && c1.val == 0) makeCopy(inst->src2);
                            break;
                        case Op::Sub:
                            if (c2.valid && c2.val == 0) makeCopy(inst->src1);
                            else if (inst->src1.id == inst->src2.id) makeConst(0);
                            break;
                        case Op::Mul:
                            if ((c2.valid && c2.val == 0) || (c1.valid && c1.val == 0)) makeConst(0);
                            else if (c2.valid && c2.val == 1) makeCopy(inst->src1);
                            else if (c1.valid && c1.val == 1) makeCopy(inst->src2);
                            // Strength reduction: multiply by power of 2 -> shift
                            else if (c2.valid && c2.val > 0 && (c2.val & (c2.val - 1)) == 0) {
                                int shift = 0;
                                uint64_t val = static_cast<uint64_t>(c2.val);
                                while ((val & 1) == 0) { val >>= 1; shift++; }
                                if (val == 1) {
                                    VReg shiftReg = fn.newVReg(inst->dst.type);
                                    auto shiftConst = std::make_unique<Instruction>();
                                    shiftConst->op = Op::ConstInt;
                                    shiftConst->dst = shiftReg;
                                    shiftConst->intVal = shift;
                                    localConsts[shiftReg.id] = {true, false, shift};
                                    b->instructions.insert(b->instructions.begin() + static_cast<ptrdiff_t>(idx),
                                                           std::move(shiftConst));
                                    ++idx;
                                    inst = b->instructions[idx].get();
                                    inst->op = Op::Shl;
                                    inst->src2 = shiftReg;
                                    inst->intVal = 0;
                                    changed = true;
                                }
                            }
                            break;
                        case Op::Div:
                            if (c2.valid && c2.val == 1) makeCopy(inst->src1);
                            break;
                        case Op::Mod:
                            if (c2.valid && c2.val == 1) makeConst(0);
                            break;
                        case Op::Shl:
                        case Op::Shr:
                            if (c2.valid && c2.val == 0) makeCopy(inst->src1);
                            break;
                        case Op::BitAnd:
                            if ((c2.valid && c2.val == 0) || (c1.valid && c1.val == 0)) makeConst(0);
                            else if (c2.valid && c2.val == allOnes) makeCopy(inst->src1);
                            else if (c1.valid && c1.val == allOnes) makeCopy(inst->src2);
                            else if (inst->src1.id == inst->src2.id) makeCopy(inst->src1);
                            break;
                        case Op::BitOr:
                            if (c2.valid && c2.val == 0) makeCopy(inst->src1);
                            else if (c1.valid && c1.val == 0) makeCopy(inst->src2);
                            else if ((c2.valid && c2.val == allOnes) || (c1.valid && c1.val == allOnes)) makeConst(allOnes);
                            else if (inst->src1.id == inst->src2.id) makeCopy(inst->src1);
                            break;
                        case Op::BitXor:
                            if (c2.valid && c2.val == 0) makeCopy(inst->src1);
                            else if (c1.valid && c1.val == 0) makeCopy(inst->src2);
                            else if (inst->src1.id == inst->src2.id) makeConst(0);
                            break;
                        case Op::Eq:
                            if (inst->src1.id == inst->src2.id) makeConst(1, true);
                            break;
                        case Op::Ne:
                            if (inst->src1.id == inst->src2.id) makeConst(0, true);
                            break;
                        default:
                            break;
                        }
                    }
                }

                // Update local constant map for dst
                if (inst->dst.id >= 0) {
                    if (inst->op == Op::ConstInt) {
                        localConsts[inst->dst.id] = {true, false, inst->intVal};
                    } else if (inst->op == Op::ConstBool) {
                        localConsts[inst->dst.id] = {true, true, inst->intVal != 0 ? 1 : 0};
                    } else if (inst->op == Op::Copy && getConst(inst->src1).valid) {
                        localConsts[inst->dst.id] = getConst(inst->src1);
                    } else {
                        localConsts.erase(inst->dst.id);
                    }
                }
            }
        }

        // Pass 2: Dead code elimination (pure ops whose dst is never read).
        std::vector<uint8_t> used(static_cast<size_t>(fn.nextVRegId) + 1, 0);
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->src1.id >= 0 && inst->src1.id < fn.nextVRegId) used[inst->src1.id] = 1;
                if (inst->src2.id >= 0 && inst->src2.id < fn.nextVRegId) used[inst->src2.id] = 1;
                for (const auto& a : inst->args) {
                    if (a.id >= 0 && a.id < fn.nextVRegId) used[a.id] = 1;
                }
            }
        }
        for (const auto& b : fn.blocks) {
            auto oldSize = b->instructions.size();
            b->instructions.erase(
                std::remove_if(b->instructions.begin(), b->instructions.end(),
                               [&](const std::unique_ptr<Instruction>& inst) {
                                   if (inst->op == Op::Nop) return true;
                                   if (inst->op == Op::Copy && inst->dst.id == inst->src1.id) return true;
                                   if (isPureRemovableOp(inst->op) && inst->dst.id >= 0 &&
                                       inst->dst.id < fn.nextVRegId && !used[inst->dst.id]) {
                                       return true;
                                   }
                                   return false;
                               }),
                b->instructions.end());
            if (b->instructions.size() != oldSize) changed = true;
        }

        if (!changed) break;
    }

    // Thread trivial unconditional-jump forwarding blocks (except entry block 0).
    if (fn.blocks.size() > 1) {
        std::unordered_set<Block*> isFwd;
        for (size_t bi = 1; bi < fn.blocks.size(); ++bi) {
            Block* b = fn.blocks[bi].get();
            if (b->instructions.size() == 1 && b->instructions[0]->op == Op::Jmp &&
                b->instructions[0]->target && b->instructions[0]->target != b) {
                isFwd.insert(b);
            }
        }
        if (!isFwd.empty()) {
            auto follow = [&](Block* tgt) -> Block* {
                Block* cur = tgt;
                for (size_t hops = 0; hops < fn.blocks.size() && cur && isFwd.count(cur); ++hops) {
                    cur = cur->instructions[0]->target;
                }
                return cur;
            };
            for (const auto& b : fn.blocks) {
                for (const auto& inst : b->instructions) {
                    if (inst->target) inst->target = follow(inst->target);
                    if (inst->elseTgt) inst->elseTgt = follow(inst->elseTgt);
                }
            }
        }
    }

    removeUnreachableBlocks(fn);

    // Local Common Subexpression Elimination (CSE) within each basic block.
    // Clears at block boundaries and invalidates cached entries whenever any
    // operand or cached result VReg is redefined (since IR is not strict SSA).
    struct CSEKey {
        Op op;
        int s1;
        int s2;
        Type type;
        bool operator==(const CSEKey& o) const {
            return op == o.op && s1 == o.s1 && s2 == o.s2 && type == o.type;
        }
    };
    struct CSEHash {
        size_t operator()(const CSEKey& k) const {
            size_t h = static_cast<size_t>(k.op);
            h ^= static_cast<size_t>(k.s1) * 2654435761u;
            h ^= static_cast<size_t>(k.s2) * 2246822519u;
            h ^= static_cast<size_t>(k.type) << 24;
            return h;
        }
    };

    for (auto& b : fn.blocks) {
        std::unordered_map<CSEKey, VReg, CSEHash> cseMap;
        auto invalidateVReg = [&](int vregId) {
            if (vregId < 0) return;
            for (auto it = cseMap.begin(); it != cseMap.end(); ) {
                if (it->first.s1 == vregId || it->first.s2 == vregId || it->second.id == vregId) {
                    it = cseMap.erase(it);
                } else {
                    ++it;
                }
            }
        };

        for (auto& inst : b->instructions) {
            bool isPureCSE = (inst->op == Op::Add || inst->op == Op::Mul ||
                              inst->op == Op::Sub || inst->op == Op::BitAnd ||
                              inst->op == Op::BitOr || inst->op == Op::BitXor);
            if (isPureCSE && inst->dst.id >= 0 && inst->dst.type != Type::F64) {
                CSEKey key{inst->op, inst->src1.id, inst->src2.id, inst->dst.type};
                auto it = cseMap.find(key);
                if (it != cseMap.end()) {
                    VReg cached = it->second;
                    invalidateVReg(inst->dst.id);
                    inst->op = Op::Copy;
                    inst->src1 = cached;
                    inst->src2 = VReg{};
                    continue;
                }
                invalidateVReg(inst->dst.id);
                if (inst->dst.id != inst->src1.id && inst->dst.id != inst->src2.id) {
                    cseMap[key] = inst->dst;
                }
            } else {
                invalidateVReg(inst->dst.id);
            }
        }
    }

    // Direct Tail Call Optimization (TCO):
    // Converts tail-recursive calls `return fn(a0, a1, ...)` (including void tail calls
    // and calls followed by a Copy or jump to a pure Ret block) into parameter updates + Jmp to entry.
    if (!fn.blocks.empty() && !fn.isAsync && !fn.isExtern) {
        bool hasSlotAddr = false;
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->op == Op::SlotAddr) {
                    hasSlotAddr = true;
                    break;
                }
            }
            if (hasSlotAddr) break;
        }

        if (!hasSlotAddr) {
            Block* loopTarget = fn.blocks[0].get();
            bool didDirectTco = false;

            for (auto& b : fn.blocks) {
                size_t n = b->instructions.size();
                if (n < 2) continue;

                // Resolve effective terminator (either b ends with Ret, or jumps to a single-instruction Ret block)
                const Instruction* term = b->instructions[n - 1].get();
                const Instruction* effectiveRet = nullptr;
                size_t callSearchEnd = n - 1;
                if (term->op == Op::Ret) {
                    effectiveRet = term;
                } else if (term->op == Op::Jmp && term->target &&
                           term->target->instructions.size() == 1 &&
                           term->target->instructions[0]->op == Op::Ret) {
                    effectiveRet = term->target->instructions[0].get();
                }
                if (!effectiveRet) continue;

                // Check for optional Copy between Call and Ret: Call -> [Copy] -> Ret
                size_t callIdx = callSearchEnd - 1;
                int expectedRetId = effectiveRet->src1.id;
                if (callIdx >= 1 && b->instructions[callIdx]->op == Op::Copy &&
                    b->instructions[callIdx]->dst.id == expectedRetId) {
                    expectedRetId = b->instructions[callIdx]->src1.id;
                    --callIdx;
                }

                auto& iCall = b->instructions[callIdx];
                if (iCall->op != Op::Call || iCall->callName != fn.name ||
                    iCall->args.size() != fn.params.size()) {
                    continue;
                }

                bool isTailMatch = false;
                if (fn.returnType == Type::Void && expectedRetId < 0) {
                    isTailMatch = true;
                } else if (iCall->dst.id >= 0 && iCall->dst.id == expectedRetId) {
                    isTailMatch = true;
                }
                if (!isTailMatch) continue;

                std::vector<VReg> callArgs = std::move(iCall->args);
                b->instructions.resize(callIdx);

                std::vector<VReg> temps;
                temps.reserve(callArgs.size());
                for (size_t i = 0; i < callArgs.size(); ++i) {
                    VReg tmp = fn.newVReg(fn.params[i].type);
                    auto cp = std::make_unique<Instruction>();
                    cp->op = Op::Copy;
                    cp->dst = tmp;
                    cp->src1 = callArgs[i];
                    b->instructions.push_back(std::move(cp));
                    temps.push_back(tmp);
                }
                for (size_t i = 0; i < temps.size(); ++i) {
                    auto cp = std::make_unique<Instruction>();
                    cp->op = Op::Copy;
                    cp->dst = fn.params[i];
                    cp->src1 = temps[i];
                    b->instructions.push_back(std::move(cp));
                }
                auto jmp = std::make_unique<Instruction>();
                jmp->op = Op::Jmp;
                jmp->target = loopTarget;
                b->instructions.push_back(std::move(jmp));
                didDirectTco = true;
            }
            (void)didDirectTco;
        }
    }

    // Tail Recursion Modulo Addition: convert `return other + fn(args)` / `return fn(args) + other`
    // into an accumulator loop so tree/linear recursions (e.g. fib, sum) halve their call depth.
    if (!fn.blocks.empty() && !fn.isAsync && !fn.isExtern &&
        (fn.returnType == Type::I64 || fn.returnType == Type::U32 || fn.returnType == Type::U64)) {
        bool hasSlotOrErr = false;
        std::vector<int> vregUses(static_cast<size_t>(fn.nextVRegId) + 1, 0);
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->op == Op::SlotAddr || inst->op == Op::SetErr || inst->op == Op::GetErr) {
                    hasSlotOrErr = true;
                }
                if (inst->src1.id >= 0 && inst->src1.id < fn.nextVRegId) vregUses[inst->src1.id]++;
                if (inst->src2.id >= 0 && inst->src2.id < fn.nextVRegId) vregUses[inst->src2.id]++;
                for (const auto& a : inst->args) {
                    if (a.id >= 0 && a.id < fn.nextVRegId) vregUses[a.id]++;
                }
            }
        }
        if (!hasSlotOrErr) {
            bool hasModuloAddTail = false;
            for (const auto& b : fn.blocks) {
                size_t n = b->instructions.size();
                if (n < 3) continue;
                const auto& iCall = b->instructions[n - 3];
                const auto& iAdd  = b->instructions[n - 2];
                const auto& iRet  = b->instructions[n - 1];
                if (iCall->op == Op::Call && iCall->callName == fn.name &&
                    iCall->args.size() == fn.params.size() &&
                    iAdd->op == Op::Add && iRet->op == Op::Ret &&
                    iCall->dst.id >= 0 && vregUses[iCall->dst.id] == 1 &&
                    iAdd->dst.id >= 0 && vregUses[iAdd->dst.id] == 1 &&
                    iRet->src1.id == iAdd->dst.id &&
                    ((iAdd->src1.id == iCall->dst.id && iAdd->src2.id != iCall->dst.id) ||
                     (iAdd->src2.id == iCall->dst.id && iAdd->src1.id != iCall->dst.id))) {
                    hasModuloAddTail = true;
                    break;
                }
            }

            if (hasModuloAddTail) {
                Block* loopTarget = fn.blocks[0].get();
                VReg accReg = fn.newVReg(fn.returnType);
                auto initBlk = std::make_unique<Block>();
                initBlk->name = "tco_acc_init";
                auto zeroInst = std::make_unique<Instruction>();
                zeroInst->op = Op::ConstInt;
                zeroInst->dst = accReg;
                zeroInst->intVal = 0;
                initBlk->instructions.push_back(std::move(zeroInst));
                auto jmpEntry = std::make_unique<Instruction>();
                jmpEntry->op = Op::Jmp;
                jmpEntry->target = loopTarget;
                initBlk->instructions.push_back(std::move(jmpEntry));
                fn.blocks.insert(fn.blocks.begin(), std::move(initBlk));

                for (size_t bi = 1; bi < fn.blocks.size(); ++bi) {
                    auto& b = fn.blocks[bi];
                    size_t n = b->instructions.size();
                    if (n >= 3) {
                        auto& iCall = b->instructions[n - 3];
                        auto& iAdd  = b->instructions[n - 2];
                        auto& iRet  = b->instructions[n - 1];
                        if (iCall->op == Op::Call && iCall->callName == fn.name &&
                            iCall->args.size() == fn.params.size() &&
                            iAdd->op == Op::Add && iRet->op == Op::Ret &&
                            iCall->dst.id >= 0 && vregUses[iCall->dst.id] == 1 &&
                            iAdd->dst.id >= 0 && vregUses[iAdd->dst.id] == 1 &&
                            iRet->src1.id == iAdd->dst.id &&
                            ((iAdd->src1.id == iCall->dst.id && iAdd->src2.id != iCall->dst.id) ||
                             (iAdd->src2.id == iCall->dst.id && iAdd->src1.id != iCall->dst.id))) {

                            VReg otherReg = (iAdd->src1.id == iCall->dst.id) ? iAdd->src2 : iAdd->src1;
                            std::vector<VReg> callArgs = std::move(iCall->args);
                            b->instructions.resize(n - 3);

                            auto accAdd = std::make_unique<Instruction>();
                            accAdd->op = Op::Add;
                            accAdd->dst = accReg;
                            accAdd->src1 = accReg;
                            accAdd->src2 = otherReg;
                            b->instructions.push_back(std::move(accAdd));

                            std::vector<VReg> temps;
                            temps.reserve(callArgs.size());
                            for (size_t i = 0; i < callArgs.size(); ++i) {
                                VReg tmp = fn.newVReg(fn.params[i].type);
                                auto cp = std::make_unique<Instruction>();
                                cp->op = Op::Copy;
                                cp->dst = tmp;
                                cp->src1 = callArgs[i];
                                b->instructions.push_back(std::move(cp));
                                temps.push_back(tmp);
                            }
                            for (size_t i = 0; i < temps.size(); ++i) {
                                auto cp = std::make_unique<Instruction>();
                                cp->op = Op::Copy;
                                cp->dst = fn.params[i];
                                cp->src1 = temps[i];
                                b->instructions.push_back(std::move(cp));
                            }
                            auto jmp = std::make_unique<Instruction>();
                            jmp->op = Op::Jmp;
                            jmp->target = loopTarget;
                            b->instructions.push_back(std::move(jmp));
                            continue;
                        }
                    }

                    // Rewrite remaining normal `ret val` to `ret (acc + val)`
                    if (n >= 1 && b->instructions[n - 1]->op == Op::Ret && b->instructions[n - 1]->src1.id >= 0) {
                        VReg retVal = b->instructions[n - 1]->src1;
                        VReg sumRet = fn.newVReg(fn.returnType);
                        auto addFinal = std::make_unique<Instruction>();
                        addFinal->op = Op::Add;
                        addFinal->dst = sumRet;
                        addFinal->src1 = accReg;
                        addFinal->src2 = retVal;
                        b->instructions.insert(b->instructions.begin() + static_cast<ptrdiff_t>(n - 1), std::move(addFinal));
                        b->instructions.back()->src1 = sumRet;
                    }
                }
            }
        }
    }

    // Loop Unrolling - unroll small loops to reduce branch overhead
    // Look for simple loop patterns and unroll them
    for (auto& b : fn.blocks) {
        if (b->instructions.size() < 5) continue; // Skip very small blocks
        
        // Look for loop pattern: counter < limit, body, counter = counter + 1, jump back
        for (size_t i = 0; i + 3 < b->instructions.size(); ++i) {
            auto& inst1 = b->instructions[i];
            auto& inst4 = b->instructions[i + 3];
            
            // Pattern: Branch (conditional), body, Add (counter increment), Jmp (back)
            if (inst1->op == Op::Branch && inst4->op == Op::Jmp && 
                inst4->target == b.get()) {
                // This looks like a loop - we could unroll it
                // For now, just mark for potential unrolling
                // Full unrolling requires complex CFG analysis
                (void)inst1; (void)inst4; // Suppress unused warning
            }
        }
    }

    // Merge linear basic blocks (b1 ends with unconditional Jmp to b2, and b2 has single predecessor)
    bool mergedAny = true;
    while (mergedAny) {
        mergedAny = false;
        std::unordered_map<const Block*, int> predCount;
        if (!fn.blocks.empty()) predCount[fn.blocks[0].get()] = 1; // entry block
        for (const auto& b : fn.blocks) {
            for (const auto& inst : b->instructions) {
                if (inst->target) predCount[inst->target]++;
                if (inst->elseTgt) predCount[inst->elseTgt]++;
            }
        }
        for (size_t i = 0; i < fn.blocks.size(); ++i) {
            Block* b1 = fn.blocks[i].get();
            if (b1->instructions.empty()) continue;
            Instruction* last = b1->instructions.back().get();
            if (last->op != Op::Jmp || !last->target || last->target == b1) continue;
            Block* b2 = last->target;
            if (predCount[b2] != 1) continue;

            // Find b2 index and splice its instructions into b1
            size_t b2Idx = fn.blocks.size();
            for (size_t j = 0; j < fn.blocks.size(); ++j) {
                if (fn.blocks[j].get() == b2) { b2Idx = j; break; }
            }
            if (b2Idx == fn.blocks.size() || b2Idx == 0) continue;

            b1->instructions.pop_back(); // remove Jmp to b2
            for (auto& inst : b2->instructions) {
                b1->instructions.push_back(std::move(inst));
            }
            fn.blocks.erase(fn.blocks.begin() + static_cast<ptrdiff_t>(b2Idx));
            mergedAny = true;
            break;
        }
    }

    // Loop-Invariant Load Hoisting (LICM):
    if (fn.blocks.size() >= 2) {
        std::unordered_map<const Block*, size_t> blkPos;
        for (size_t i = 0; i < fn.blocks.size(); ++i) blkPos[fn.blocks[i].get()] = i;

        for (size_t bi = 1; bi < fn.blocks.size(); ++bi) {
            Block* header = fn.blocks[bi].get();
            int inEdges = 0;
            for (size_t bj = 0; bj < fn.blocks.size(); ++bj) {
                for (const auto& inst : fn.blocks[bj]->instructions) {
                    if (inst->target == header) inEdges++;
                    if (inst->elseTgt == header) inEdges++;
                }
            }
            if (inEdges < 2) continue;

            std::unordered_set<Block*> loopBlocks;
            loopBlocks.insert(header);
            std::vector<Block*> work;
            std::unordered_map<Block*, std::vector<Block*>> preds;
            for (const auto& b : fn.blocks) {
                for (const auto& inst : b->instructions) {
                    if (inst->target) preds[inst->target].push_back(b.get());
                    if (inst->elseTgt) preds[inst->elseTgt].push_back(b.get());
                }
            }
            for (size_t bj = bi; bj < fn.blocks.size(); ++bj) {
                Block* cand = fn.blocks[bj].get();
                bool jumpsToHdr = false;
                for (const auto& inst : cand->instructions) {
                    if (inst->target == header || inst->elseTgt == header) jumpsToHdr = true;
                }
                if (jumpsToHdr && loopBlocks.insert(cand).second) {
                    work.push_back(cand);
                }
            }
            if (loopBlocks.size() < 2) continue;
            while (!work.empty()) {
                Block* cur = work.back();
                work.pop_back();
                if (cur == header) continue;
                for (Block* p : preds[cur]) {
                    if (loopBlocks.insert(p).second) {
                        work.push_back(p);
                    }
                }
            }
            if (loopBlocks.count(fn.blocks[0].get())) continue;

            // Ensure natural loop: every edge entering loopBlocks from outside must target `header`
            bool nonNaturalLoop = false;
            for (Block* lb : loopBlocks) {
                if (lb == header) continue;
                for (Block* p : preds[lb]) {
                    if (!loopBlocks.count(p)) {
                        nonNaturalLoop = true;
                        break;
                    }
                }
                if (nonNaturalLoop) break;
            }
            if (nonNaturalLoop) continue;



            Block* preheader = nullptr;
            bool multiPreheader = false;
            for (Block* p : preds[header]) {
                if (loopBlocks.count(p) == 0) {
                    if (!preheader) preheader = p;
                    else if (preheader != p) multiPreheader = true;
                }
            }
            if (!preheader || multiPreheader || blkPos[preheader] >= bi || preheader->instructions.empty()) continue;
            if (preheader->instructions.back()->op != Op::Jmp ||
                preheader->instructions.back()->target != header) {
                continue;
            }

            bool loopMutatesMemory = false;
            std::unordered_set<int> modifiedInLoop;
            for (Block* lb : loopBlocks) {
                for (const auto& inst : lb->instructions) {
                    if (inst->dst.id >= 0) modifiedInLoop.insert(inst->dst.id);
                    switch (inst->op) {
                    case Op::Store:
                    case Op::RawStore:
                    case Op::StoreGlobal:
                    case Op::Call:
                    case Op::CallPtr:
                    case Op::Alloc:
                    case Op::ConcatStr:
                    case Op::IntToStr:
                    case Op::FloatToStr:
                    case Op::AsyncSpawn:
                    case Op::AsyncYield:
                    case Op::AsyncAwait:
                    case Op::AsyncSleep:
                    case Op::AsyncWaitAll:
                        loopMutatesMemory = true;
                        break;
                    default:
                        break;
                    }
                }
            }
            if (loopMutatesMemory) continue;

            for (Block* lb : loopBlocks) {
                for (size_t ii = 0; ii < lb->instructions.size(); ++ii) {
                    Instruction* inst = lb->instructions[ii].get();
                    if (inst->op != Op::Load) continue;
                    int ptrId = inst->src1.id;
                    int dstId = inst->dst.id;
                    if (ptrId < 0 || dstId < 0) continue;
                    if (modifiedInLoop.count(ptrId)) continue;

                    int dstDefs = 0;
                    for (const auto& bAny : fn.blocks) {
                        for (const auto& iAny : bAny->instructions) {
                            if (iAny->dst.id == dstId) dstDefs++;
                        }
                    }
                    if (dstDefs != 1) continue;

                    auto hoisted = std::make_unique<Instruction>(*inst);
                    preheader->instructions.insert(
                        preheader->instructions.end() - 1,
                        std::move(hoisted));
                    inst->op = Op::Nop;
                }
            }
        }
    }

    // Compact VReg IDs to shrink stack frame size.
    std::vector<int> remap(static_cast<size_t>(fn.nextVRegId) + 1, -1);
    int nextId = 0;
    auto assignId = [&](VReg& r) {
        if (r.id < 0 || r.id >= fn.nextVRegId) return;
        if (remap[r.id] < 0) remap[r.id] = nextId++;
        r.id = remap[r.id];
    };
    for (auto& p : fn.params) assignId(p);
    for (const auto& b : fn.blocks) {
        for (const auto& inst : b->instructions) {
            assignId(inst->dst);
            assignId(inst->src1);
            assignId(inst->src2);
            for (auto& a : inst->args) assignId(a);
        }
    }
    fn.nextVRegId = nextId;
}

} // namespace

void inlineSmallFunctions(Program& prog, OptLevel level = OptLevel::Default) {
    // In -OM (OptLevel::Max), unroll one level of self-recursion for tiny recursive functions
    // (e.g., fib(n) -> expands fib(n-1) + fib(n-2) once so CSE deduplicates fib(n-2) and cuts calls by >60%).
    if (level == OptLevel::Max) {
        for (auto& fn : prog.functions) {
            if (!fn || fn.get() == prog.entryFn || fn->isExtern || fn->isAsync || fn->blocks.empty()) continue;
            if (fn->isNoInline || fn->isCold || fn->blocks.size() > 5) continue;

            size_t instCount = 0;
            int selfCalls = 0;
            bool eligible = true;
            for (const auto& b : fn->blocks) {
                instCount += b->instructions.size();
                for (const auto& inst : b->instructions) {
                    if (inst->op == Op::Call && inst->callName == fn->name) {
                        ++selfCalls;
                    } else if (inst->op == Op::SlotAddr || inst->op == Op::CpuIsrStub ||
                               inst->op == Op::CpuSyscallStub || inst->op == Op::AsyncSpawn) {
                        eligible = false;
                        break;
                    }
                }
                if (!eligible) break;
            }
            if (!eligible || selfCalls == 0 || instCount > 28) continue;

            // Snapshot original blocks before mutating `fn`
            struct SnapBlock {
                std::string name;
                std::vector<Instruction> insts;
            };
            std::vector<SnapBlock> snapBlocks;
            std::unordered_map<const Block*, size_t> snapIdx;
            snapBlocks.reserve(fn->blocks.size());
            for (size_t i = 0; i < fn->blocks.size(); ++i) {
                snapIdx[fn->blocks[i].get()] = i;
                SnapBlock sb;
                sb.name = fn->blocks[i]->name;
                sb.insts.reserve(fn->blocks[i]->instructions.size());
                for (const auto& ins : fn->blocks[i]->instructions) {
                    sb.insts.push_back(*ins);
                }
                snapBlocks.push_back(std::move(sb));
            }
            std::vector<VReg> snapParams = fn->params;
            int snapVRegCount = fn->nextVRegId;
            size_t origBlockCount = fn->blocks.size();

            bool unrolledAny = false;
            // Visit only original blocks so newly cloned recursive calls are not unrolled infinitely
            for (size_t bi = 0; bi < origBlockCount; ++bi) {
                Block* blk = fn->blocks[bi].get();
                for (size_t ii = 0; ii < blk->instructions.size(); ++ii) {
                    Instruction* inst = blk->instructions[ii].get();
                    if (inst->op != Op::Call || inst->callName != fn->name) continue;
                    if (inst->args.size() != snapParams.size()) continue;

                    VReg callDst = inst->dst;
                    std::vector<VReg> callArgs = inst->args;
                    int vregBase = fn->nextVRegId;
                    fn->nextVRegId += snapVRegCount;

                    auto shiftVReg = [&](VReg r) -> VReg {
                        if (r.id >= 0) r.id += vregBase;
                        return r;
                    };

                    Block* afterBlk = fn->newBlock(blk->name + "_rec_cont");
                    for (size_t k = ii + 1; k < blk->instructions.size(); ++k) {
                        afterBlk->instructions.push_back(std::move(blk->instructions[k]));
                    }
                    blk->instructions.resize(ii);

                    for (size_t pi = 0; pi < snapParams.size(); ++pi) {
                        auto cp = std::make_unique<Instruction>();
                        cp->op = Op::Copy;
                        cp->dst = shiftVReg(snapParams[pi]);
                        cp->src1 = callArgs[pi];
                        blk->instructions.push_back(std::move(cp));
                    }

                    std::vector<Block*> clonedBlocks;
                    clonedBlocks.reserve(snapBlocks.size());
                    for (const auto& sb : snapBlocks) {
                        clonedBlocks.push_back(fn->newBlock("rec_" + sb.name));
                    }

                    auto entryJmp = std::make_unique<Instruction>();
                    entryJmp->op = Op::Jmp;
                    entryJmp->target = clonedBlocks[0];
                    blk->instructions.push_back(std::move(entryJmp));

                    for (size_t sbi = 0; sbi < snapBlocks.size(); ++sbi) {
                        Block* dstB = clonedBlocks[sbi];
                        for (const auto& srcInst : snapBlocks[sbi].insts) {
                            if (srcInst.op == Op::Ret) {
                                if (callDst.type != Type::Void && callDst.id >= 0 && srcInst.src1.id >= 0) {
                                    auto retCp = std::make_unique<Instruction>();
                                    retCp->op = Op::Copy;
                                    retCp->dst = callDst;
                                    retCp->src1 = shiftVReg(srcInst.src1);
                                    dstB->instructions.push_back(std::move(retCp));
                                }
                                auto retJmp = std::make_unique<Instruction>();
                                retJmp->op = Op::Jmp;
                                retJmp->target = afterBlk;
                                dstB->instructions.push_back(std::move(retJmp));
                                continue;
                            }
                            auto ni = std::make_unique<Instruction>(srcInst);
                            ni->dst = shiftVReg(ni->dst);
                            ni->src1 = shiftVReg(ni->src1);
                            ni->src2 = shiftVReg(ni->src2);
                            for (auto& a : ni->args) a = shiftVReg(a);
                            if (ni->target && snapIdx.count(ni->target)) {
                                ni->target = clonedBlocks[snapIdx[ni->target]];
                            }
                            if (ni->elseTgt && snapIdx.count(ni->elseTgt)) {
                                ni->elseTgt = clonedBlocks[snapIdx[ni->elseTgt]];
                            }
                            dstB->instructions.push_back(std::move(ni));
                        }
                    }

                    unrolledAny = true;
                    blk = afterBlk;
                    ii = static_cast<size_t>(-1); // restart scan at index 0 of `afterBlk`
                }
            }

            if (unrolledAny) {
                optimizeFunction(*fn);
                optimizeFunction(*fn);
            }
        }
    }
    const size_t maxBlocks = (level == OptLevel::Max) ? 18 : (level == OptLevel::High ? 10 : 4);
    // Large callees can miscompile callers when expanded by the Max inliner.
    const size_t maxCalleeInsts = (level == OptLevel::Max) ? 85 : (level == OptLevel::High ? 85 : 35);
    const size_t maxCallerInsts = (level == OptLevel::Max) ? 1200 : (level == OptLevel::High ? 640 : 320);
    std::unordered_map<std::string, const Function*> candidates;
    for (const auto& fn : prog.functions) {
        if (!fn || fn.get() == prog.entryFn || fn->isExtern || fn->isAsync || fn->blocks.empty()) continue;
        if (fn->isNoInline || fn->isCold) continue;

        size_t fnMaxBlocks = maxBlocks;
        size_t fnMaxInsts = maxCalleeInsts;
        if (fn->isInline) {
            fnMaxBlocks = 32;
            fnMaxInsts = 400;
        } else if (fn->isHot) {
            fnMaxBlocks *= 2;
            fnMaxInsts *= 2;
        }

        if (fn->blocks.size() > fnMaxBlocks) continue;
        size_t instCount = 0;
        bool ok = true;
        for (const auto& b : fn->blocks) {
            instCount += b->instructions.size();
            for (const auto& inst : b->instructions) {
                if ((inst->op == Op::Call && inst->callName == fn->name) ||
                    inst->op == Op::SlotAddr || inst->op == Op::CpuIsrStub ||
                    inst->op == Op::CpuSyscallStub || inst->op == Op::AsyncSpawn) {
                    ok = false;
                    break;
                }
            }
            if (!ok) break;
        }
        if (ok && instCount > 0 && instCount <= fnMaxInsts) {
            candidates[fn->name] = fn.get();
        }
    }
    if (candidates.empty()) return;

    for (auto& caller : prog.functions) {
        if (!caller || caller->isExtern || caller->blocks.empty()) continue;
        size_t callerInsts = 0;
        for (const auto& b : caller->blocks) callerInsts += b->instructions.size();
        if (callerInsts > maxCallerInsts) continue;

        bool changed = false;
        for (size_t bi = 0; bi < caller->blocks.size(); ++bi) {
            Block* blk = caller->blocks[bi].get();
            for (size_t ii = 0; ii < blk->instructions.size(); ++ii) {
                Instruction* inst = blk->instructions[ii].get();
                if (inst->op != Op::Call || inst->callName == caller->name) continue;
                auto candIt = candidates.find(inst->callName);
                if (candIt == candidates.end()) continue;
                const Function* callee = candIt->second;
                if (callee->params.size() != inst->args.size()) continue;

                size_t calleeInsts = 0;
                for (const auto& cb : callee->blocks) calleeInsts += cb->instructions.size();
                if (callerInsts + calleeInsts > maxCalleeInsts + maxCallerInsts) continue;

                VReg callDst = inst->dst;
                std::vector<VReg> callArgs = inst->args;
                int vregBase = caller->nextVRegId;
                caller->nextVRegId += callee->nextVRegId;

                auto shiftVReg = [&](VReg r) -> VReg {
                    if (r.id >= 0) r.id += vregBase;
                    return r;
                };

                // Split current block at call site into `blk` (prefix) and `afterBlk` (suffix).
                Block* afterBlk = caller->newBlock(blk->name + "_inl_cont");
                for (size_t k = ii + 1; k < blk->instructions.size(); ++k) {
                    afterBlk->instructions.push_back(std::move(blk->instructions[k]));
                }
                blk->instructions.resize(ii); // removes the Call instruction

                // Bind callee parameters in caller block.
                for (size_t pi = 0; pi < callee->params.size(); ++pi) {
                    auto cp = std::make_unique<Instruction>();
                    cp->op = Op::Copy;
                    cp->dst = shiftVReg(callee->params[pi]);
                    cp->src1 = callArgs[pi];
                    blk->instructions.push_back(std::move(cp));
                }

                // Clone callee blocks.
                std::unordered_map<const Block*, Block*> blockMap;
                std::vector<Block*> clonedBlocks;
                clonedBlocks.reserve(callee->blocks.size());
                for (const auto& cb : callee->blocks) {
                    Block* nb = caller->newBlock(callee->name + "_" + cb->name);
                    blockMap[cb.get()] = nb;
                    clonedBlocks.push_back(nb);
                }

                auto entryJmp = std::make_unique<Instruction>();
                entryJmp->op = Op::Jmp;
                entryJmp->target = clonedBlocks[0];
                blk->instructions.push_back(std::move(entryJmp));

                for (size_t cbi = 0; cbi < callee->blocks.size(); ++cbi) {
                    const Block* srcB = callee->blocks[cbi].get();
                    Block* dstB = clonedBlocks[cbi];
                    for (const auto& srcInst : srcB->instructions) {
                        if (srcInst->op == Op::Ret) {
                            if (callDst.type != Type::Void && callDst.id >= 0 && srcInst->src1.id >= 0) {
                                auto retCp = std::make_unique<Instruction>();
                                retCp->op = Op::Copy;
                                retCp->dst = callDst;
                                retCp->src1 = shiftVReg(srcInst->src1);
                                dstB->instructions.push_back(std::move(retCp));
                            }
                            auto retJmp = std::make_unique<Instruction>();
                            retJmp->op = Op::Jmp;
                            retJmp->target = afterBlk;
                            dstB->instructions.push_back(std::move(retJmp));
                            continue;
                        }
                        auto ni = std::make_unique<Instruction>(*srcInst);
                        ni->dst = shiftVReg(ni->dst);
                        ni->src1 = shiftVReg(ni->src1);
                        ni->src2 = shiftVReg(ni->src2);
                        for (auto& a : ni->args) a = shiftVReg(a);
                        if (ni->target && blockMap.count(ni->target)) ni->target = blockMap[ni->target];
                        if (ni->elseTgt && blockMap.count(ni->elseTgt)) ni->elseTgt = blockMap[ni->elseTgt];
                        dstB->instructions.push_back(std::move(ni));
                    }
                }

                callerInsts += calleeInsts;
                changed = true;
                break; // `blk` was truncated at `ii`; `afterBlk` will be visited later in `caller->blocks`
            }
        }
        if (changed) {
            optimizeFunction(*caller);
            optimizeFunction(*caller);
        }
    }
}

void optimize(Program& prog, const OptimizeOptions& opts) {
    for (auto& fn : prog.functions) {
        if (fn) optimizeFunction(*fn);
    }
    bool wantSimd = (opts.level >= OptLevel::Max) || (opts.cpuIsa != 0);
    if (opts.level >= OptLevel::High || wantSimd) {
        if (opts.level < OptLevel::High && wantSimd) {
            inlineSmallFunctions(prog, OptLevel::High);
        }
        for (auto& fn : prog.functions) {
            if (fn) {
                if (opts.level >= OptLevel::High) {
                    unrollConstantLoops(*fn);
                    unrollLargeScalarLoops(*fn);
                }
                optimizeFunction(*fn);
            }
        }
        if (opts.level >= OptLevel::High) {
            inlineSmallFunctions(prog, opts.level);
        }
        if (wantSimd) {
            for (auto& fn : prog.functions) {
                if (fn) {
                    vectorizeReductionLoops(*fn);
                    vectorizeInductionLoopsInFunc(*fn);
                }
            }
        }
        for (auto& fn : prog.functions) {
            if (fn) optimizeFunction(*fn);
        }
    }
}

} // namespace ulang::ir
