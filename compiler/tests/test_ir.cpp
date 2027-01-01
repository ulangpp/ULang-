// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "lexer/lexer.h"
#include "microtest/microtest.h"
#include "parser/parser.h"
#include "typecheck/typecheck.h"
#include "ir/ir.h"
#include "ir/lower.h"

using namespace ulang;

MT_TEST(ir, simple_arithmetic) {
    std::string source = "x := 10 + 20\n";
    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("const_int 10") != std::string::npos);
    MT_CHECK(irStr.find("const_int 20") != std::string::npos);
    MT_CHECK(irStr.find("add") != std::string::npos);
}

MT_TEST(ir, optimizer_preserves_nested_list_headers) {
    std::string source =
        "func nested() -> int {\n"
        "    matrix := [[1, 2], [3, 4]]\n"
        "    matrix[1][0] = matrix[0][1] + 5\n"
        "    return matrix[0][0] + matrix[1][0]\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("nested_list.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program);

    const std::string optimized = irRes.program->toString();
    size_t allocationCount = 0;
    size_t pos = 0;
    while ((pos = optimized.find(" = alloc ", pos)) != std::string::npos) {
        ++allocationCount;
        ++pos;
    }
    MT_CHECK_EQ(allocationCount, 6u);
    MT_CHECK(optimized.find("fn @nested") != std::string::npos);
}

MT_TEST(ir, max_inliner_keeps_large_callee_out_of_line) {
    ir::Program program;
    auto callee = std::make_unique<ir::Function>();
    callee->name = "large";
    callee->returnType = ir::Type::I64;
    ir::VReg value = callee->newVReg(ir::Type::I64);
    callee->params.push_back(value);
    ir::Block* calleeEntry = callee->newBlock("entry");
    for (int i = 0; i < 45; ++i) {
        ir::VReg constant = callee->newVReg(ir::Type::I64);
        auto loadConstant = std::make_unique<ir::Instruction>();
        loadConstant->op = ir::Op::ConstInt;
        loadConstant->dst = constant;
        loadConstant->intVal = 1;
        calleeEntry->instructions.push_back(std::move(loadConstant));

        ir::VReg sum = callee->newVReg(ir::Type::I64);
        auto add = std::make_unique<ir::Instruction>();
        add->op = ir::Op::Add;
        add->dst = sum;
        add->src1 = value;
        add->src2 = constant;
        calleeEntry->instructions.push_back(std::move(add));
        value = sum;
    }
    auto calleeReturn = std::make_unique<ir::Instruction>();
    calleeReturn->op = ir::Op::Ret;
    calleeReturn->src1 = value;
    calleeEntry->instructions.push_back(std::move(calleeReturn));

    auto entry = std::make_unique<ir::Function>();
    entry->name = "main";
    entry->returnType = ir::Type::I64;
    ir::Block* entryBlock = entry->newBlock("entry");
    ir::VReg argument = entry->newVReg(ir::Type::I64);
    auto argumentValue = std::make_unique<ir::Instruction>();
    argumentValue->op = ir::Op::ConstInt;
    argumentValue->dst = argument;
    argumentValue->intVal = 0;
    entryBlock->instructions.push_back(std::move(argumentValue));
    ir::VReg result = entry->newVReg(ir::Type::I64);
    auto call = std::make_unique<ir::Instruction>();
    call->op = ir::Op::Call;
    call->dst = result;
    call->callName = "large";
    call->args.push_back(argument);
    entryBlock->instructions.push_back(std::move(call));
    auto entryReturn = std::make_unique<ir::Instruction>();
    entryReturn->op = ir::Op::Ret;
    entryReturn->src1 = result;
    entryBlock->instructions.push_back(std::move(entryReturn));

    program.functions.push_back(std::move(callee));
    program.entryFn = entry.get();
    program.functions.push_back(std::move(entry));

    ir::optimize(program, ir::OptimizeOptions{ir::OptLevel::Max, ir::ISA_BASE});

    MT_CHECK(program.toString().find("call @large(") != std::string::npos);
}

MT_TEST(ir, functions_and_calls) {
    std::string source = 
        "func add(a: int, b: int) -> int {\n"
        "    return a + b\n"
        "}\n"
        "res := add(5, 7)\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("fn @add(v0:i64, v1:i64) -> i64") != std::string::npos);
    MT_CHECK(irStr.find("call @add(v") != std::string::npos);
}

MT_TEST(ir, control_flow) {
    std::string source = 
        "x := 1\n"
        "if x > 0 {\n"
        "    x = x + 1\n"
        "} else {\n"
        "    x = 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("branch") != std::string::npos);
    MT_CHECK(irStr.find("if_then") != std::string::npos);
    MT_CHECK(irStr.find("if_else") != std::string::npos);
    MT_CHECK(irStr.find("if_merge") != std::string::npos);
}

MT_TEST(ir, string_equality_uses_runtime_helper) {
    std::string source =
        "a := \"hello\"\n"
        "b := \"hel\" + \"lo\"\n"
        "same := a == b\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);
    MT_CHECK(irRes.program->toString().find("call @ulang_str_eq") != std::string::npos);
}

MT_TEST(ir, list_equality_uses_element_loop) {
    std::string source =
        "a := [1, 2, 3]\n"
        "b := [1, 2] + [3]\n"
        "same := a == b\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("list_eq_cond") != std::string::npos);
    MT_CHECK(irStr.find("list_eq_elem") != std::string::npos);
}

MT_TEST(ir, assert_condition_is_lowered) {
    std::string source =
        "values := [1, 2, 3]\n"
        "assert len(values) == 3\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);
    MT_CHECK(irRes.program->toString().find("assert_fail") != std::string::npos);
}

MT_TEST(ir, math_module_lowering) {
    std::string source =
        "use std.math\n"
        "a := math.sqrt(16.0)\n"
        "b := math.pow(2.0, 10.0)\n"
        "c := math.clamp(15, 0, 10)\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("sqrt") != std::string::npos);
    MT_CHECK(irStr.find("pow") != std::string::npos);
    MT_CHECK(irStr.find("clamp_high") != std::string::npos);
}

MT_TEST(ir, baremetal_os_intrinsics) {
    std::string source =
        "use std.cpu\n"
        "use std.mem\n"
        "cpu.cli()\n"
        "cpu.out8(1016, 65)\n"
        "b := cpu.in8(1016)\n"
        "mem.write_u16(753664, 3905)\n"
        "v := mem.read_u16(753664)\n"
        "cpu.sti()\n"
        "cpu.hlt()\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("os.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    MT_CHECK(irRes.program != nullptr);
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("cpu_cli") != std::string::npos);
    MT_CHECK(irStr.find("out8") != std::string::npos);
    MT_CHECK(irStr.find("in8") != std::string::npos);
    MT_CHECK(irStr.find("raw_store16") != std::string::npos);
    MT_CHECK(irStr.find("raw_load16") != std::string::npos);
    MT_CHECK(irStr.find("cpu_sti") != std::string::npos);
    MT_CHECK(irStr.find("cpu_hlt") != std::string::npos);
}

MT_TEST(ir, baremetal_extended_and_module_constants) {
    std::string source =
        "use std.cpu\n"
        "BASE := 1016\n"
        "func out_char() {\n"
        "    cpu.out8(BASE, 65)\n"
        "}\n"
        "cpu.cli()\n"
        "r := cpu.rdmsr(3221225472)\n"
        "cpu.wrmsr(3221225472, r)\n"
        "a := cpu.cpuid_eax(1, 0)\n"
        "cpu.lidt(524272)\n"
        "x := 1 << 3\n"
        "cpu.iret()\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("os2.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    MT_CHECK(irRes.program != nullptr);
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("rdmsr") != std::string::npos);
    MT_CHECK(irStr.find("wrmsr") != std::string::npos);
    MT_CHECK(irStr.find("cpuid") != std::string::npos);
    MT_CHECK(irStr.find("lidt") != std::string::npos);
    MT_CHECK(irStr.find("iret") != std::string::npos);
    MT_CHECK(irStr.find("shl") != std::string::npos);
}

MT_TEST(ir, mutable_globals) {
    std::string source =
        "count := 0\n"
        "func bump() {\n"
        "    count = count + 1\n"
        "}\n"
        "func main() {\n"
        "    bump()\n"
        "    count = 5\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("globals.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    MT_CHECK_EQ(irRes.program->globals.size(), 1u);
    MT_CHECK_EQ(irRes.program->globals[0].name, "count");
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("global @count") != std::string::npos);
    MT_CHECK(irStr.find("load_global @count") != std::string::npos);
    MT_CHECK(irStr.find("store_global @count") != std::string::npos);
}

MT_TEST(ir, function_addresses_and_indirect_calls) {
    std::string source =
        "func callback() {\n"
        "    println(\"hi\")\n"
        "}\n"
        "func main() {\n"
        "    f := callback\n"
        "    f()\n"
        "    table := [callback, callback]\n"
        "    table[0]()\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("callbacks.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("func_addr @callback") != std::string::npos);
    MT_CHECK(irStr.find("call_ptr") != std::string::npos);
}

MT_TEST(ir, generics_and_overload_monomorphization) {
    std::string source =
        "func identity[T](x: T) -> T {\n"
        "    return x\n"
        "}\n"
        "func twice(a: int) -> int {\n"
        "    return a + a\n"
        "}\n"
        "func twice(a: float) -> float {\n"
        "    return a + a\n"
        "}\n"
        "func main() {\n"
        "    a := identity(42)\n"
        "    b := identity(3.5)\n"
        "    c := twice(2)\n"
        "    d := twice(2.5)\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("generics.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("call @identity_int") != std::string::npos);
    MT_CHECK(irStr.find("call @identity_float") != std::string::npos);
    MT_CHECK(irStr.find("call @twice_int") != std::string::npos);
    MT_CHECK(irStr.find("call @twice_float") != std::string::npos);
    MT_CHECK(irStr.find("fn @identity_int") != std::string::npos);
    MT_CHECK(irStr.find("fn @identity_float") != std::string::npos);
}

MT_TEST(ir, defer_is_lowered_on_every_return) {
    std::string source =
        "func f() -> int {\n"
        "    defer println(\"CLEANUP\")\n"
        "    return 42\n"
        "}\n"
        "func main() {\n"
        "    x := f()\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("defer.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    size_t cleanup = irStr.find("println");
    size_t ret = irStr.find("ret v0");
    MT_CHECK(cleanup != std::string::npos);
    MT_CHECK(ret != std::string::npos);
    MT_CHECK(cleanup < ret); // deferred call emitted before returning
}

MT_TEST(ir, implicit_destructors_on_return) {
    std::string source =
        "struct A {\n"
        "    id: int\n"
        "}\n"
        "func ~A(self: A) {\n"
        "    println(\"DTOR\")\n"
        "}\n"
        "func f() -> int {\n"
        "    a := A(1)\n"
        "    b := A(2)\n"
        "    return 7\n"
        "}\n"
        "func main() {\n"
        "    x := f()\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("dtor.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    size_t first = irStr.find("call @A");
    MT_CHECK(first != std::string::npos);
    MT_CHECK(irStr.find("call @A", first + 1) != std::string::npos);
}

MT_TEST(ir, exceptions_with_unwinding) {
    std::string source =
        "struct A {\n"
        "    id: int\n"
        "}\n"
        "func ~A(self: A) {\n"
        "    println(\"DTOR\")\n"
        "}\n"
        "func raise() {\n"
        "    a := A(1)\n"
        "    throw \"boom\"\n"
        "}\n"
        "func main() {\n"
        "    try {\n"
        "        raise()\n"
        "    } catch (e) {\n"
        "        println(\"CAUGHT\")\n"
        "    }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("exceptions.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("set_err") != std::string::npos);
    MT_CHECK(irStr.find("clear_err") != std::string::npos);
    MT_CHECK(irStr.find("get_err") != std::string::npos);
    MT_CHECK(irStr.find("call @A") != std::string::npos); // destructor during unwind
}

MT_TEST(ir, constexpr_folded_without_runtime_arithmetic) {
    std::string source =
        "constexpr N := 2 + 3 * 4\n"
        "constexpr M := 1 << 4\n"
        "func main() {\n"
        "    x := N + M\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("constexpr.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("const_int 14") != std::string::npos);
    MT_CHECK(irStr.find("const_int 16") != std::string::npos);
    MT_CHECK(irStr.find("global @N") == std::string::npos);
}

MT_TEST(ir, list_and_for_loop) {
    std::string source = 
        "total := 0\n"
        "for i in 1..5 {\n"
        "    total = total + i\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("for_cond") != std::string::npos);
    MT_CHECK(irStr.find("for_body") != std::string::npos);
    MT_CHECK(irStr.find("for_step") != std::string::npos);
}

MT_TEST(ir, os_full_kernel_primitives) {
    std::string source =
        "use std.cpu\n"
        "func isr(frame: int) -> int {\n"
        "    return 0\n"
        "}\n"
        "func test_os() {\n"
        "    cr4 := cpu.read_cr4()\n"
        "    cpu.write_cr4(cr4)\n"
        "    t := cpu.rdtsc()\n"
        "    s1 := cpu.isr_stub(isr, 1)\n"
        "    s2 := cpu.syscall_stub(isr, 2097152)\n"
        "    cpu.lgdt(4096)\n"
        "    cpu.ltr(40)\n"
        "    cpu.swapgs()\n"
        "    cpu.wfi()\n"
        "    cpu.eret()\n"
        "    if t < 0 {\n"
        "        cpu.enter_userspace(s1, s2, 27, 35, 514)\n"
        "        cpu.sysretq()\n"
        "    }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("os_full.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("read_cr4") != std::string::npos);
    MT_CHECK(irStr.find("write_cr4") != std::string::npos);
    MT_CHECK(irStr.find("cpu_rdtsc") != std::string::npos);
    MT_CHECK(irStr.find("cpu_isr_stub") != std::string::npos);
    MT_CHECK(irStr.find("cpu_syscall_stub") != std::string::npos);
    MT_CHECK(irStr.find("cpu_lgdt") != std::string::npos);
    MT_CHECK(irStr.find("cpu_ltr") != std::string::npos);
    MT_CHECK(irStr.find("cpu_swapgs") != std::string::npos);
    MT_CHECK(irStr.find("cpu_eret") != std::string::npos);
    MT_CHECK(irStr.find("cpu_enter_user") != std::string::npos);
    MT_CHECK(irStr.find("cpu_sysretq") != std::string::npos);
}

MT_TEST(ir, optimizer_tco_updates_params) {
    std::string source =
        "func gcd(a: int, b: int) -> int {\n"
        "    if b == 0 {\n"
        "        return a\n"
        "    }\n"
        "    return gcd(b, a % b)\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("tco.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program);

    std::string irStr = irRes.program->toString();
    // Tail call should be converted to a loop back to block_0 after updating v0, v1
    MT_CHECK(irStr.find("call @gcd(") == std::string::npos);
    MT_CHECK(irStr.find("v0:i64 = copy") != std::string::npos);
    MT_CHECK(irStr.find("v1:i64 = copy") != std::string::npos);
}

MT_TEST(ir, list_bounds_check_and_from_bytes) {
    std::string source =
        "use std.string\n"
        "func f(xs: list[int], ptr: int, n: int) -> string {\n"
        "    _ := xs[1]\n"
        "    return string.from_bytes(ptr, n)\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("bounds.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("list_ok") != std::string::npos);
    MT_CHECK(irStr.find("list_oob") != std::string::npos);
    MT_CHECK(irStr.find("index out of bounds") != std::string::npos);
    MT_CHECK(irStr.find("fb_cond") != std::string::npos);
}

MT_TEST(ir, dunder_variables_lowered) {
    std::string source =
        "func main() -> int {\n"
        "    v := __version__\n"
        "    o := __os__\n"
        "    a := __arch__\n"
        "    f := __file__\n"
        "    d := __dir__\n"
        "    dn := __dirname__\n"
        "    n := __name__\n"
        "    e := __exe__\n"
        "    ln := __line__\n"
        "    col := __column__\n"
        "    comp := __compiled__\n"
        "    args := __argv__\n"
        "    if not comp { return 1 }\n"
        "    if len(v) == 0 or len(o) == 0 or len(a) == 0 { return 1 }\n"
        "    if len(f) == 0 or len(d) == 0 or len(dn) == 0 or len(n) == 0 or len(e) == 0 { return 1 }\n"
        "    if ln <= 0 or col <= 0 { return 1 }\n"
        "    _ := len(args)\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("examples/dunder_test.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    ir::LowerOptions opts;
    opts.targetOs = "linux";
    opts.targetArch = "x86_64";
    opts.exePath = "dunder_test";
    auto irRes = ir::lower(astProg, tc, opts);
    MT_CHECK_EQ(irRes.ok(), true);

    std::string irStr = irRes.program->toString();
    MT_CHECK(irStr.find("2.4.4") != std::string::npos);
    MT_CHECK(irStr.find("linux") != std::string::npos);
    MT_CHECK(irStr.find("x86_64") != std::string::npos);
    MT_CHECK(irStr.find("examples/dunder_test.upp") != std::string::npos);
    MT_CHECK(irStr.find("__main__") != std::string::npos);
    MT_CHECK(irStr.find("ulang_get_args") != std::string::npos);
}
