// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0

#include "lexer/lexer.h"
#include "microtest/microtest.h"
#include "parser/parser.h"
#include "typecheck/typecheck.h"
#include "ir/ir.h"
#include "ir/lower.h"
#include "codegen/x64/codegen.h"
#include "codegen/x86/codegen.h"
#include "codegen/arm64/codegen.h"
#include "link/elf/elf32_writer.h"
#include "link/elf/elf64_arm64_writer.h"
#include "link/pe/pe_writer.h"
#include "link/pe/efi_writer.h"
#include "link/pe/pe_arm64_writer.h"
#include "link/pe/efi_arm64_writer.h"
#include "link/elf/elf_writer.h"
#include "mod/dll_mod.h"
#include "mod/mod.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace ulang;

static void ensureBuildDir() {
    std::filesystem::create_directories("compiler/build_bin");
}

MT_TEST(codegen, x64_generate_artifact) {
    ensureBuildDir();
    std::string source = 
        "func safe_add(a: int, b: int) -> int {\n"
        "    return a + b\n"
        "}\n"
        "res := safe_add(10, 20)\n"
        "println(res)\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.code.size() > 0);
    MT_CHECK(art.functionRVAs.find("safe_add") != art.functionRVAs.end());

    for (const auto& fix : art.callFixups) {
        std::printf("fixup: %s\n", fix.funcName.c_str());
    }
    bool peOk = link::pe::linkPE(art, "compiler/build_bin/test_out.exe", false);
    MT_CHECK_EQ(peOk, true);

    bool elfOk = link::elf::linkELF(art, "compiler/build_bin/test_out.elf");
    MT_CHECK_EQ(elfOk, true);

#ifdef _WIN32
    // End-to-end execution verification: run the compiled binary and check stdout
    FILE* pipe = _popen("compiler\\build_bin\\test_out.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) {
        runOut += buf;
    }
    int exitCode = _pclose(pipe);
    MT_CHECK_EQ(exitCode, 0);
    MT_CHECK(runOut.find("30") != std::string::npos);
#endif
}

MT_TEST(codegen, x64_call_arguments_preserve_parallel_register_moves) {
    ensureBuildDir();

    ir::Program program;
    auto combine = std::make_unique<ir::Function>();
    combine->name = "combine";
    combine->returnType = ir::Type::I64;
    ir::Block* combineEntry = combine->newBlock("entry");
    std::vector<ir::VReg> combineParams;
    for (int i = 0; i < 6; ++i) {
        combineParams.push_back(combine->newVReg(ir::Type::I64));
    }
    combine->params = combineParams;

    ir::VReg result = combine->newVReg(ir::Type::I64);
    auto zero = std::make_unique<ir::Instruction>();
    zero->op = ir::Op::ConstInt;
    zero->dst = result;
    combineEntry->instructions.push_back(std::move(zero));
    int64_t weight = 1;
    for (const ir::VReg& param : combineParams) {
        ir::VReg multiplier = combine->newVReg(ir::Type::I64);
        auto constant = std::make_unique<ir::Instruction>();
        constant->op = ir::Op::ConstInt;
        constant->dst = multiplier;
        constant->intVal = weight;
        combineEntry->instructions.push_back(std::move(constant));

        ir::VReg term = combine->newVReg(ir::Type::I64);
        auto multiply = std::make_unique<ir::Instruction>();
        multiply->op = ir::Op::Mul;
        multiply->dst = term;
        multiply->src1 = param;
        multiply->src2 = multiplier;
        combineEntry->instructions.push_back(std::move(multiply));

        ir::VReg sum = combine->newVReg(ir::Type::I64);
        auto add = std::make_unique<ir::Instruction>();
        add->op = ir::Op::Add;
        add->dst = sum;
        add->src1 = result;
        add->src2 = term;
        combineEntry->instructions.push_back(std::move(add));
        result = sum;
        weight *= 10;
    }
    auto combineReturn = std::make_unique<ir::Instruction>();
    combineReturn->op = ir::Op::Ret;
    combineReturn->src1 = result;
    combineEntry->instructions.push_back(std::move(combineReturn));

    auto caller = std::make_unique<ir::Function>();
    caller->name = "call_with_parallel_args";
    caller->returnType = ir::Type::I64;
    std::vector<ir::VReg> callerParams;
    for (int i = 0; i < 6; ++i) {
        callerParams.push_back(caller->newVReg(ir::Type::I64));
    }
    caller->params = callerParams;
    ir::Block* callerEntry = caller->newBlock("entry");
    std::vector<ir::VReg> copies;
    const std::vector<ir::VReg> copySources = {
        callerParams[5], callerParams[4], callerParams[0],
        callerParams[1], callerParams[2], callerParams[3]};
    for (const ir::VReg& param : copySources) {
        ir::VReg copy = caller->newVReg(ir::Type::I64);
        auto instruction = std::make_unique<ir::Instruction>();
        instruction->op = ir::Op::Copy;
        instruction->dst = copy;
        instruction->src1 = param;
        callerEntry->instructions.push_back(std::move(instruction));
        copies.push_back(copy);
    }
    ir::VReg callResult = caller->newVReg(ir::Type::I64);
    auto call = std::make_unique<ir::Instruction>();
    call->op = ir::Op::Call;
    call->dst = callResult;
    call->callName = "combine";
    call->args = {copies[2], copies[3], copies[4], copies[5], copies[1], copies[0]};
    callerEntry->instructions.push_back(std::move(call));
    auto callerReturn = std::make_unique<ir::Instruction>();
    callerReturn->op = ir::Op::Ret;
    callerReturn->src1 = callResult;
    callerEntry->instructions.push_back(std::move(callerReturn));

    auto main = std::make_unique<ir::Function>();
    main->name = "main";
    main->returnType = ir::Type::I64;
    ir::Block* mainEntry = main->newBlock("entry");
    std::vector<ir::VReg> arguments;
    for (int i = 1; i <= 6; ++i) {
        ir::VReg value = main->newVReg(ir::Type::I64);
        auto constant = std::make_unique<ir::Instruction>();
        constant->op = ir::Op::ConstInt;
        constant->dst = value;
        constant->intVal = i;
        mainEntry->instructions.push_back(std::move(constant));
        arguments.push_back(value);
    }
    ir::VReg combined = main->newVReg(ir::Type::I64);
    auto mainCall = std::make_unique<ir::Instruction>();
    mainCall->op = ir::Op::Call;
    mainCall->dst = combined;
    mainCall->callName = "call_with_parallel_args";
    mainCall->args = arguments;
    mainEntry->instructions.push_back(std::move(mainCall));
    ir::VReg output = main->newVReg(ir::Type::Ptr);
    auto toString = std::make_unique<ir::Instruction>();
    toString->op = ir::Op::IntToStr;
    toString->dst = output;
    toString->src1 = combined;
    mainEntry->instructions.push_back(std::move(toString));
    auto print = std::make_unique<ir::Instruction>();
    print->op = ir::Op::Println;
    print->src1 = output;
    mainEntry->instructions.push_back(std::move(print));
    ir::VReg exitCode = main->newVReg(ir::Type::I64);
    auto exitValue = std::make_unique<ir::Instruction>();
    exitValue->op = ir::Op::ConstInt;
    exitValue->dst = exitCode;
    mainEntry->instructions.push_back(std::move(exitValue));
    auto mainReturn = std::make_unique<ir::Instruction>();
    mainReturn->op = ir::Op::Ret;
    mainReturn->src1 = exitCode;
    mainEntry->instructions.push_back(std::move(mainReturn));

    program.functions.push_back(std::move(combine));
    program.functions.push_back(std::move(caller));
    program.entryFn = main.get();
    program.functions.push_back(std::move(main));

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto artifact = cg.generate(program);
    MT_CHECK_EQ(link::elf::linkELF(artifact, "compiler/build_bin/parallel_call_args.elf"), true);
    std::filesystem::permissions("compiler/build_bin/parallel_call_args.elf",
        std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
        std::filesystem::perm_options::add);
    FILE* pipe = popen("./compiler/build_bin/parallel_call_args.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buffer[64];
    std::string outputText;
    while (std::fgets(buffer, sizeof(buffer), pipe)) outputText += buffer;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK_EQ(outputText, "654321\n");
}

MT_TEST(codegen, x64_u32_division_preserves_live_volatile_temps) {
    ensureBuildDir();
    const std::string source =
        "@noinline\n"
        "func touch() -> int { return 0 }\n"
        "func calc(a: u32, b: u32, c: u32, d: u32, e: u32, f: u32, g: u32) -> int {\n"
        "    _ := touch()\n"
        "    first := a + b\n"
        "    second := c + d\n"
        "    third := e + f\n"
        "    quotient := g / u32(3)\n"
        "    return int(first) + int(second) + int(third) - int(quotient)\n"
        "}\n"
        "func main() -> int {\n"
        "    println(calc(u32(100), u32(200), u32(300), u32(400), u32(500), u32(600), u32(4294964649)))\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("u32_division_scratch.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto artifact = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(artifact, "compiler/build_bin/u32_division_scratch.elf"), true);
    std::filesystem::permissions("compiler/build_bin/u32_division_scratch.elf",
        std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
        std::filesystem::perm_options::add);
    FILE* pipe = popen("./compiler/build_bin/u32_division_scratch.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buffer[64];
    std::string outputText;
    while (std::fgets(buffer, sizeof(buffer), pipe)) outputText += buffer;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK_EQ(outputText, "-1431652783\n");
}

MT_TEST(codegen, x64_integer_width_and_signedness_execution) {
    ensureBuildDir();
    std::string source =
        "#include <std.mem>\n"
        "func add_i8(a: i8, b: i8) -> i8 { return a + b }\n"
        "func add_u8(a: u8, b: u8) -> u8 { return a + b }\n"
        "func add_u16(a: u16, b: u16) -> u16 { return a + b }\n"
        "func add_i32(a: i32, b: i32) -> i32 { return a + b }\n"
        "func mul_i64(a: i64, b: i64) -> i64 { return a * b }\n"
        "func div_i16(a: i16) -> i16 { return a / 3 }\n"
        "func div_u32(a: u32) -> u32 { return a / 3 }\n"
        "func div_i32(a: i32) -> i32 { return a / 3 }\n"
        "func mod_i32(a: i32) -> i32 { return a % 3 }\n"
        "func shift_i8(a: i8) -> i8 { return a >> 1 }\n"
        "func shift_i16(a: i16) -> i16 { return a >> 2 }\n"
        "func shift_i32(a: i32, n: i32) -> i32 { return a >> n }\n"
        "func shift_i64(a: i64) -> i64 { return a >> 1 }\n"
        "func read_signed_byte() -> int {\n"
        "    p := mem.alloc(8)\n"
        "    mem.write_u8(p, 255)\n"
        "    value := mem.read_i8(p)\n"
        "    mem.free(p)\n"
        "    return value\n"
        "}\n"
        "func read_signed_word() -> int {\n"
        "    p := mem.alloc(8)\n"
        "    mem.write_u16(p, 65535)\n"
        "    value := mem.read_i16(p)\n"
        "    mem.free(p)\n"
        "    return value\n"
        "}\n"
        "func main() -> int {\n"
        "    if add_i8(127, 1) != -128 { return 1 }\n"
        "    if add_u8(255, 1) != 0 { return 2 }\n"
        "    if add_u16(65535, 1) != 0 { return 3 }\n"
        "    if add_i32(2147483647, 1) != -2147483648 { return 4 }\n"
        "    if mul_i64(-3000000000, 3) != -9000000000 { return 5 }\n"
        "    if div_i16(-30000) != -10000 { return 6 }\n"
        "    if div_u32(4294967295) != 1431655765 { return 7 }\n"
        "    if div_i32(-100) != -33 { return 8 }\n"
        "    if mod_i32(-100) != -1 { return 9 }\n"
        "    if shift_i8(-4) != -2 { return 10 }\n"
        "    if shift_i16(-8) != -2 { return 11 }\n"
        "    if shift_i32(-8, 1) != -4 { return 12 }\n"
        "    if shift_i64(-8) != -4 { return 13 }\n"
        "    if read_signed_byte() != -1 { return 14 }\n"
        "    if read_signed_word() != -1 { return 15 }\n"
        "    println(\"INTEGER_TYPES_OK\")\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("integer_types.upp", source);
    auto typeErrors = tc.check(astProg);
    MT_CHECK_EQ(typeErrors.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/integer_types.elf"), true);

#if defined(__linux__) && defined(__x86_64__)
    FILE* pipe = popen("./compiler/build_bin/integer_types.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK(runOut.find("INTEGER_TYPES_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, x64_nested_lists_and_nullable_zero_execution) {
    ensureBuildDir();
    std::string source =
        "func main() -> int {\n"
        "    matrix := [[1, 2], [3, 4]]\n"
        "    matrix[1][0] = matrix[0][1] + 5\n"
        "    if matrix[1][0] != 7 { return 1 }\n"
        "    optional: int | null = null\n"
        "    optional = 0\n"
        "    if optional == null { return 2 }\n"
        "    failure: error | null = null\n"
        "    value := checked(2) ?>>> failure\n"
        "    if failure == null { return 3 }\n"
        "    if failure.code != 5 { return 4 }\n"
        "    if value != 0 { return 5 }\n"
        "    if conditional_nullable(1) != 0 { return 6 }\n"
        "    if conditional_nullable(0) != 1 { return 7 }\n"
        "    if reassign_parameter_in_loop(4) != -39 { return 8 }\n"
        "    println(\"NULLABLE_ZERO_OK\")\n"
        "    return 0\n"
        "}\n"
        "func checked(k: int) -> int {\n"
        "    if k == 2 {\n"
        "        err(\"step_err\", code=5)\n"
        "        return 0\n"
        "    }\n"
        "    return 1\n"
        "}\n"
        "func conditional_nullable(flag: int) -> int {\n"
        "    optional: int | null = null\n"
        "    if flag > 0 { optional = 7 }\n"
        "    if optional == null { return 1 }\n"
        "    if optional != 7 { return 2 }\n"
        "    optional = null\n"
        "    if optional != null { return 3 }\n"
        "    return 0\n"
        "}\n"
        "func reassign_parameter_in_loop(value: int) -> int {\n"
        "    i := 0\n"
        "    while i < 2 {\n"
        "        i = i + 1\n"
        "        value = -39\n"
        "    }\n"
        "    return value\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("nullable_zero.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program, ir::OptimizeOptions{ir::OptLevel::Max, ir::ISA_BASE});

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/nullable_zero.elf"), true);

#if defined(__linux__) && defined(__x86_64__)
    FILE* pipe = popen("./compiler/build_bin/nullable_zero.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK(runOut.find("NULLABLE_ZERO_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, x64_inherited_method_dispatch_and_defer_global_assignment) {
    ensureBuildDir();
    std::string source =
        "count: int = 7\n"
        "class Base {\n"
        "    pub val: int\n"
        "    pub func bump(d: int) -> int {\n"
        "        self.val = self.val + d\n"
        "        return self.val\n"
        "    }\n"
        "}\n"
        "class Counter extends Base {\n"
        "    pub extra: int\n"
        "    pub func bump(d: int) -> int {\n"
        "        self.val = self.val + d + self.extra\n"
        "        return self.val\n"
        "    }\n"
        "}\n"
        "func update_count(x: int) -> int {\n"
        "    defer count = count + 9\n"
        "    if x == 0 { return x }\n"
        "    return x + 1\n"
        "}\n"
        "func main() -> int {\n"
        "    obj := Counter(5, 3)\n"
        "    base: Base = obj\n"
        "    if base.bump(-1) != 7 or obj.val != 7 { return 1 }\n"
        "    update_count(0)\n"
        "    update_count(1)\n"
        "    if count != 25 { return 2 }\n"
        "    println(\"CLASS_DEFER_OK\")\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("class_defer.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/class_defer.elf"), true);

#if defined(__linux__) && defined(__x86_64__)
    FILE* pipe = popen("./compiler/build_bin/class_defer.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK(runOut.find("CLASS_DEFER_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, x64_ffi_preserves_raw_pointer_arguments) {
    ensureBuildDir();
    std::string source =
        "@extern(\"libc.so.6\")\n"
        "func main() -> int {\n"
        "    buf: ptr = malloc(size: int = 64)\n"
        "    written: int = snprintf(dst: ptr = buf, sz: int = 64, fmt: ptr = \"%lld_%s\", val: int = 42, tag: ptr = \"ffi\")\n"
        "    length: int = strlen(s: ptr = buf)\n"
        "    free(p: ptr = buf)\n"
        "    if written != 6 or length != 6 { return 1 }\n"
        "    println(\"FFI_POINTER_OK\")\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("ffi_pointer.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/ffi_pointer.elf"), true);

#if defined(__linux__) && defined(__x86_64__)
    FILE* pipe = popen("./compiler/build_bin/ffi_pointer.elf", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK(runOut.find("FFI_POINTER_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, globals_data_section_and_indirect_call) {
    ensureBuildDir();
    std::string source =
        "count := 0\n"
        "func bump() {\n"
        "    count = count + 1\n"
        "}\n"
        "func main() {\n"
        "    f := bump\n"
        "    f()\n"
        "    f()\n"
        "    if count == 2 { println(\"GLOBAL_OK\") }\n"
        "    else { println(\"GLOBAL_BAD\") }\n"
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
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.globals.size() >= 3u); // count + two hidden exception slots
    MT_CHECK(art.dataFixups.size() >= 3u);

    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/globals.exe", false), true);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/globals.elf"), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\globals.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("GLOBAL_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, generic_and_overload_execution) {
    ensureBuildDir();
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
        "    x := twice(2)\n"
        "    y := twice(2.5)\n"
        "    println(\"GENERICS_OK\")\n"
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
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.functionRVAs.count("identity_int") != 0u);
    MT_CHECK(art.functionRVAs.count("identity_float") != 0u);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/generics.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\generics.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("GENERICS_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, heap_free_reuse_and_defer) {
    ensureBuildDir();
    std::string source =
        "#include <std.mem>\n"
        "func work() {\n"
        "    p := mem.alloc(64)\n"
        "    mem.write_u64(p, 4242)\n"
        "    mem.free(p)\n"
        "    q := mem.alloc(64)\n"
        "    defer mem.free(q)\n"
        "    r := mem.read_u64(q)\n"
        "    if q == p and r == 4242 { println(\"HEAP_DEFER_OK\") }\n"
        "    else { println(\"HEAP_DEFER_BAD\") }\n"
        "}\n"
        "func main() {\n"
        "    work()\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("heap.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    bool hasFree = false;
    for (const auto& fix : art.callFixups) {
        if (fix.funcName == "ulang_free") hasFree = true;
    }
    MT_CHECK(hasFree);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/heap.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\heap.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("HEAP_DEFER_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, implicit_destructor_execution) {
    ensureBuildDir();
    std::string source =
        "struct A {\n"
        "    id: int\n"
        "}\n"
        "func ~A(self: A) {\n"
        "    println(\"DTOR\")\n"
        "}\n"
        "func f() -> int {\n"
        "    a := A(1)\n"
        "    return 7\n"
        "}\n"
        "func main() {\n"
        "    x := f()\n"
        "    println(\"AFTER\")\n"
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
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/dtor.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\dtor.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    size_t d = runOut.find("DTOR");
    size_t a = runOut.find("AFTER");
    MT_CHECK(d != std::string::npos && a != std::string::npos && d < a);
#endif
}

MT_TEST(codegen, block_scoped_destructor_execution) {
    ensureBuildDir();
    std::string source =
        "struct A {\n"
        "    id: int\n"
        "}\n"
        "func ~A(self: A) {\n"
        "    println(\"DTOR\")\n"
        "}\n"
        "func main() {\n"
        "    if true {\n"
        "        a := A(1)\n"
        "        println(\"INNER\")\n"
        "    }\n"
        "    println(\"OUTER\")\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("scope_dtor.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/scope_dtor.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\scope_dtor.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    size_t inner = runOut.find("INNER");
    size_t dtor = runOut.find("DTOR");
    size_t outer = runOut.find("OUTER");
    MT_CHECK(inner != std::string::npos && dtor != std::string::npos &&
             outer != std::string::npos && inner < dtor && dtor < outer);
#endif
}

MT_TEST(codegen, exception_catch_and_unwind_execution) {
    ensureBuildDir();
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
        "    println(\"DONE\")\n"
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
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/exceptions.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\exceptions.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    size_t d = runOut.find("DTOR");
    size_t c = runOut.find("CAUGHT");
    size_t done = runOut.find("DONE");
    MT_CHECK(d != std::string::npos && c != std::string::npos && done != std::string::npos &&
             d < c && c < done);
#endif
}

MT_TEST(codegen, typed_catch_and_finally_execution) {
    ensureBuildDir();
    std::string source =
        "struct Boom {\n"
        "    id: int\n"
        "}\n"
        "func main() {\n"
        "    try {\n"
        "        throw Boom(1)\n"
        "    } catch (e: Boom) {\n"
        "        println(\"TYPED_CAUGHT\")\n"
        "    } finally {\n"
        "        println(\"FINALLY\")\n"
        "    }\n"
        "    println(\"DONE\")\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("typed.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/typed.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\typed.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    size_t c = runOut.find("TYPED_CAUGHT");
    size_t f = runOut.find("FINALLY");
    size_t d = runOut.find("DONE");
    MT_CHECK(c != std::string::npos && f != std::string::npos && d != std::string::npos &&
             c < f && f < d);
#endif
}

MT_TEST(codegen, operator_overload_execution) {
    ensureBuildDir();
    std::string source =
        "struct Vec {\n"
        "    x: int\n"
        "    y: int\n"
        "}\n"
        "func +(a: Vec, b: Vec) -> Vec {\n"
        "    return Vec(a.x + b.x, a.y + b.y)\n"
        "}\n"
        "func main() {\n"
        "    a := Vec(1, 2)\n"
        "    b := Vec(3, 4)\n"
        "    c := a + b\n"
        "    if c.x == 4 and c.y == 6 { println(\"OP_OK\") }\n"
        "    else { println(\"OP_BAD\") }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("operators.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/operators.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\operators.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[128];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("OP_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, x86_32_elf_output) {
    ensureBuildDir();
    std::string source = "func main() { println(\"X32\") }\n";
    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);
    typecheck::Checker tc("x32.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);
    auto irRes = ir::lower(astProg, tc);
    MT_CHECK(irRes.ok());
    codegen::x86::CodeGenerator32 cg;
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf32::linkELF32(art, "compiler/build_bin/x32.elf"), true);
    std::ifstream in("compiler/build_bin/x32.elf", std::ios::binary);
    unsigned char h[20] = {};
    in.read(reinterpret_cast<char*>(h), sizeof(h));
    MT_CHECK_EQ(h[4], 1);                     // ELFCLASS32
    MT_CHECK_EQ(static_cast<int>(h[18]), 3);  // EM_386
}

MT_TEST(codegen, x64_full_features_link) {
    ensureBuildDir();
    std::string source = 
        "struct Server {\n"
        "    ip: string\n"
        "    port: int = 80\n"
        "}\n"
        "func safe_div(a: int, b: int) -> int {\n"
        "    if b === 0 {\n"
        "        err(\"zero\", code=1)\n"
        "        return 0\n"
        "    }\n"
        "    return a / b\n"
        "}\n"
        "srv := Server(\"127.0.0.1\", 8080)\n"
        "greeting := \"srv: \" + srv.ip + \":\" + string(srv.port)\n"
        "println(greeting)\n"
        "failure: error | null = null\n"
        "safe_div(10, 0) ?>>> failure\n"
        "if failure != null {\n"
        "    println(\"caught: \" + failure.msg)\n"
        "}\n"
        "sum := 0\n"
        "for i in 1..=5 {\n"
        "    sum = sum + i\n"
        "}\n"
        "println(sum)\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("full_test.al", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.code.size() > 0);

    bool peOk = link::pe::linkPE(art, "compiler/build_bin/full_test.exe", false);
    MT_CHECK_EQ(peOk, true);

    bool elfOk = link::elf::linkELF(art, "compiler/build_bin/full_test.elf");
    MT_CHECK_EQ(elfOk, true);
}

MT_TEST(codegen, arm64_full_features_and_all_targets) {
    ensureBuildDir();
    std::string source =
        "#include <std.mem>\n"
        "#include <std.math>\n"
        "count := 0\n"
        "func identity[T](v: T) -> T {\n"
        "    return v\n"
        "}\n"
        "func bump() {\n"
        "    count = count + 1\n"
        "}\n"
        "func main() {\n"
        "    f := bump\n"
        "    f()\n"
        "    f()\n"
        "    n := identity(42)\n"
        "    s := \"count=\" + string(count) + \" n=\" + string(n)\n"
        "    if s == \"count=2 n=42\" {\n"
        "        println(s)\n"
        "    }\n"
        "    parsed := int(\"123\")\n"
        "    println(parsed + 4)\n"
        "    buf := mem.alloc(64)\n"
        "    mem.write_u64(buf, 99)\n"
        "    mem.free(buf)\n"
        "    buf2 := mem.alloc(64)\n"
        "    defer mem.free(buf2)\n"
        "    a := math.sin(0.5)\n"
        "    b := math.cos(0.5)\n"
        "    c := math.tan(0.5)\n"
        "    d := math.atan(0.5)\n"
        "    e := math.asin(0.5)\n"
        "    g := math.acos(0.5)\n"
        "    h := math.log(2.0)\n"
        "    k := math.log10(100.0)\n"
        "    m := math.pow(2.0, 3.0)\n"
        "    q := math.sqrt(a * a + b * b) + math.hypot(3.0, 4.0)\n"
        "    try {\n"
        "        throw \"err\"\n"
        "    } catch (ex) {\n"
        "        println(\"caught\")\n"
        "    } finally {\n"
        "        println(\"done\")\n"
        "    }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("arm64_full.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::arm64::CodeGenerator cg;
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.code.size() > 0);
    MT_CHECK(art.functionRVAs.count("bump") != 0u);
    MT_CHECK(art.functionRVAs.count("identity_int") != 0u);

    // 1. Linux/Android ARM64 PIE ELF64
    MT_CHECK_EQ(link::elf_arm64::linkELF64_ARM64(art, "compiler/build_bin/arm64_full.elf"), true);
    {
        std::ifstream in("compiler/build_bin/arm64_full.elf", std::ios::binary);
        unsigned char h[20] = {};
        in.read(reinterpret_cast<char*>(h), sizeof(h));
        MT_CHECK_EQ(h[0], 0x7F);
        MT_CHECK_EQ(h[4], 2);   // ELFCLASS64
        uint16_t e_type = static_cast<uint16_t>(h[16] | (h[17] << 8));
        uint16_t e_machine = static_cast<uint16_t>(h[18] | (h[19] << 8));
        MT_CHECK_EQ(e_type, 3);    // ET_DYN
        MT_CHECK_EQ(e_machine, 183); // EM_AARCH64
    }

    // 2. Freestanding bare-metal ARM64 ELF64
    MT_CHECK_EQ(link::elf_arm64::linkFreestandingELF_ARM64(art, "compiler/build_bin/arm64_kernel.elf"), true);
    {
        std::ifstream in("compiler/build_bin/arm64_kernel.elf", std::ios::binary);
        unsigned char h[20] = {};
        in.read(reinterpret_cast<char*>(h), sizeof(h));
        MT_CHECK_EQ(h[4], 2);
        uint16_t e_type = static_cast<uint16_t>(h[16] | (h[17] << 8));
        uint16_t e_machine = static_cast<uint16_t>(h[18] | (h[19] << 8));
        MT_CHECK_EQ(e_type, 2);    // ET_EXEC
        MT_CHECK_EQ(e_machine, 183); // EM_AARCH64
    }

    // 3. Raw binary ARM64
    MT_CHECK_EQ(link::elf_arm64::linkRawBinary_ARM64(art, "compiler/build_bin/arm64_raw.bin"), true);
    MT_CHECK(std::filesystem::file_size("compiler/build_bin/arm64_raw.bin") >= art.code.size());

    // 4. Windows ARM64 PE32+
    MT_CHECK_EQ(link::pe_arm64::linkPE_ARM64(art, "compiler/build_bin/arm64_win.exe", false), true);
    {
        std::ifstream in("compiler/build_bin/arm64_win.exe", std::ios::binary);
        std::vector<unsigned char> hdr(0x100, 0);
        in.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
        MT_CHECK_EQ(hdr[0], 'M');
        MT_CHECK_EQ(hdr[1], 'Z');
        uint32_t peOff = static_cast<uint32_t>(hdr[0x3C] | (hdr[0x3D] << 8));
        MT_CHECK_EQ(hdr[peOff], 'P');
        MT_CHECK_EQ(hdr[peOff + 1], 'E');
        uint16_t machine = static_cast<uint16_t>(hdr[peOff + 4] | (hdr[peOff + 5] << 8));
        uint16_t magic = static_cast<uint16_t>(hdr[peOff + 24] | (hdr[peOff + 25] << 8));
        uint16_t subsys = static_cast<uint16_t>(hdr[peOff + 24 + 68] | (hdr[peOff + 24 + 69] << 8));
        MT_CHECK_EQ(machine, 0xAA64); // IMAGE_FILE_MACHINE_ARM64
        MT_CHECK_EQ(magic, 0x020B);   // PE32+
        MT_CHECK_EQ(subsys, 3);       // Windows CUI
    }

    // 5. UEFI ARM64 EFI_APPLICATION
    MT_CHECK_EQ(link::efi_arm64::linkEFIApp_ARM64(art, "compiler/build_bin/BOOTAA64.EFI"), true);
    {
        std::ifstream in("compiler/build_bin/BOOTAA64.EFI", std::ios::binary);
        std::vector<unsigned char> hdr(0x100, 0);
        in.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
        uint32_t peOff = static_cast<uint32_t>(hdr[0x3C] | (hdr[0x3D] << 8));
        uint16_t machine = static_cast<uint16_t>(hdr[peOff + 4] | (hdr[peOff + 5] << 8));
        uint16_t magic = static_cast<uint16_t>(hdr[peOff + 24] | (hdr[peOff + 25] << 8));
        uint16_t subsys = static_cast<uint16_t>(hdr[peOff + 24 + 68] | (hdr[peOff + 24 + 69] << 8));
        MT_CHECK_EQ(machine, 0xAA64); // IMAGE_FILE_MACHINE_ARM64
        MT_CHECK_EQ(magic, 0x020B);   // PE32+
        MT_CHECK_EQ(subsys, 10);      // EFI_APPLICATION
    }
}

MT_TEST(codegen, arm64_large_frame_stack_args_and_intrinsics) {
    ensureBuildDir();
    std::string source =
        "#include <std.cpu>\n"
        "#include <std.mem>\n"
        "func sum10(a0: int, a1: int, a2: int, a3: int, a4: int, a5: int, a6: int, a7: int, a8: int, a9: int) -> int {\n"
        "    return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9\n"
        "}\n"
        "func many_locals() -> int {\n";
    for (int i = 0; i < 80; ++i) {
        source += "    v" + std::to_string(i) + " := " + std::to_string(i) + "\n";
    }
    source +=
        "    return v0 + v79 + sum10(1, 2, 3, 4, 5, 6, 7, 8, 9, 10)\n"
        "}\n"
        "func kernel_main() {\n"
        "    cpu.cli()\n"
        "    cpu.sti()\n"
        "    cpu.pause()\n"
        "    r := many_locals()\n"
        "    println(r)\n"
        "    cpu.hlt()\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("arm64_kernel.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::arm64::CodeGenerator cg;
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.functionRVAs.count("sum10") != 0u);
    MT_CHECK(art.functionRVAs.count("many_locals") != 0u);
    MT_CHECK(art.functionRVAs.count("kernel_main") != 0u);
    MT_CHECK_EQ(link::elf_arm64::linkFreestandingELF_ARM64(art, "compiler/build_bin/arm64_large.elf"), true);
}

MT_TEST(codegen, x64_file_io_args_atomics_and_selfhost_minicompiler) {
    ensureBuildDir();
    std::string source =
        "#include <std.io>\n"
        "#include <std.cli>\n"
        "#include <std.mem>\n"
        "#include <std.cpu>\n"
        "#include <std.list>\n"
        "#include <std.string>\n"
        "struct Pair {\n"
        "    x: int\n"
        "    y: int\n"
        "}\n"
        "func +(a: Pair, b: Pair) -> Pair {\n"
        "    return Pair(a.x + b.x, a.y + b.y)\n"
        "}\n"
        "func parse_num(src: string, start: int, end_idx: int) -> int {\n"
        "    acc := 0\n"
        "    i := start\n"
        "    while i < end_idx {\n"
        "        cp := string.code_point_at(src, i)\n"
        "        acc = acc * 10 + (cp - 48)\n"
        "        i = i + 1\n"
        "    }\n"
        "    return acc\n"
        "}\n"
        "func main() {\n"
        "    p1 := Pair(4, 7)\n"
        "    p2 := Pair(7, 15)\n"
        "    p3 := p1 + p2\n"
        "    greeting := \"self\" + \"-\" + \"host\"\n"
        "    args := cli.args()\n"
        "    raw_argv := __argv__\n"
        "    in_path := args[1]\n"
        "    out_path := raw_argv[2]\n"
        "    log_path := args[3]\n"
        "    io.write_file(log_path, greeting)\n"
        "    io.append_file(log_path, \"!\")\n"
        "    has_log := io.file_exists(log_path)\n"
        "    log_sz := io.file_size(log_path)\n"
        "    log_txt := io.read_file(log_path)\n"
        "    src := io.read_file(in_path)\n"
        "    plus_pos := 0\n"
        "    i := 0\n"
        "    while i < string.length(src) {\n"
        "        if string.char_at(src, i) == \"+\" {\n"
        "            plus_pos = i\n"
        "        }\n"
        "        i = i + 1\n"
        "    }\n"
        "    lhs := parse_num(src, 0, plus_pos)\n"
        "    rhs := parse_num(src, plus_pos + 1, string.length(src))\n"
        "    res := lhs + rhs\n"
        "    xs := [10]\n"
        "    list.push(xs, 20)\n"
        "    list.push(xs, 30)\n"
        "    list.pop(xs)\n"
        "    cpu.mfence()\n"
        "    atom := mem.alloc(16)\n"
        "    cpu.atomic_store(atom, 100)\n"
        "    old_add := cpu.atomic_add(atom, 23)\n"
        "    old_cas := cpu.atomic_cas(atom, 123, 777)\n"
        "    final_atom := cpu.atomic_load(atom)\n"
        "    mem.free(atom)\n"
        "    buf := mem.alloc(16)\n"
        "    mem.fill(buf, 144, 8)\n"
        "    mem.zero(buf, 8)\n"
        "    stub := mem.alloc(16)\n"
        "    mem.write_u8(stub, 184)\n"
        "    mem.write_u8(stub + 1, res)\n"
        "    mem.write_u8(stub + 2, 0)\n"
        "    mem.write_u8(stub + 3, 0)\n"
        "    mem.write_u8(stub + 4, 0)\n"
        "    mem.write_u8(stub + 5, 195)\n"
        "    mem.copy(buf, stub, 6)\n"
        "    wrote := io.write_raw(out_path, buf, 6)\n"
        "    mem.free(stub)\n"
        "    mem.free(buf)\n"
        "    ch := string.from_code_point(65)\n"
        "    if has_log and wrote {\n"
        "        println(log_txt + \":\" + string(log_sz) + \":\" + string(p3.x) + \",\" + string(p3.y) + \":\" + string(res) + \":\" + string(list.length(xs)) + \":\" + string(old_add) + \":\" + string(old_cas) + \":\" + string(final_atom) + \":\" + ch)\n"
        "    }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("selfhost_test.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/selfhost_test.exe", false), true);

    codegen::x64::CodeGenerator cgElf(codegen::x64::ABI::SysV);
    auto artElf = cgElf.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(artElf, "compiler/build_bin/selfhost_test.elf"), true);

    // Also verify x64 UEFI freestanding linking when std.io/std.cli/std.cpu are referenced
    {
        std::string efiSrc =
            "#include <std.cpu>\n"
            "#include <std.mem>\n"
            "#include <std.io>\n"
            "#include <std.cli>\n"
            "#include <std.list>\n"
            "func main() -> int {\n"
            "    cpu.mfence()\n"
            "    p := mem.alloc(16)\n"
            "    cpu.atomic_store(p, 7)\n"
            "    args := cli.args()\n"
            "    if io.file_exists(\"a\") {\n"
            "        return list.length(args)\n"
            "    }\n"
            "    return cpu.atomic_load(p)\n"
            "}\n";
        auto eLex = std::make_unique<lexer::Lexer>(efiSrc);
        parser::Parser eP(std::move(eLex));
        auto eAst = eP.parseProgram();
        MT_CHECK_EQ(eP.syntaxErrors().size(), 0u);
        typecheck::Checker eTc("efi_stub.upp", efiSrc);
        MT_CHECK_EQ(eTc.check(eAst).size(), 0u);
        auto eIr = ir::lower(eAst, eTc);
        MT_CHECK_EQ(eIr.ok(), true);
        codegen::x64::CodeGenerator eCg(codegen::x64::ABI::Win64);
        auto eArt = eCg.generate(*eIr.program);
        MT_CHECK_EQ(link::efi::linkEFIApp(eArt, "compiler/build_bin/selfhost_test.efi"), true);
    }

#ifdef _WIN32
    {
        std::ofstream srcOut("compiler/build_bin/mini_src.txt", std::ios::binary);
        srcOut << "40+2";
    }
    std::string cmd =
        "compiler\\build_bin\\selfhost_test.exe "
        "compiler/build_bin/mini_src.txt "
        "compiler/build_bin/mini_out.bin "
        "compiler/build_bin/mini_log.txt";
    FILE* pipe = _popen(cmd.c_str(), "r");
    MT_CHECK(pipe != nullptr);
    std::string output;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe) != nullptr) output += buf;
    int rc = _pclose(pipe);
    MT_CHECK_EQ(rc, 0);
    MT_CHECK(output.find("self-host!:10:11,22:42:2:100:123:777:A") != std::string::npos);

    std::ifstream binIn("compiler/build_bin/mini_out.bin", std::ios::binary);
    MT_CHECK(binIn.good());
    std::vector<unsigned char> emitted((std::istreambuf_iterator<char>(binIn)),
                                       std::istreambuf_iterator<char>());
    MT_CHECK_EQ(emitted.size(), 6u);
    if (emitted.size() == 6u) {
        MT_CHECK_EQ(emitted[0], 0xB8);
        MT_CHECK_EQ(emitted[1], 42);
        MT_CHECK_EQ(emitted[2], 0x00);
        MT_CHECK_EQ(emitted[3], 0x00);
        MT_CHECK_EQ(emitted[4], 0x00);
        MT_CHECK_EQ(emitted[5], 0xC3);
    }
#endif
}

MT_TEST(codegen, arm64_os_intrinsics_and_selfhost_targets) {
    ensureBuildDir();
    std::string source =
        "#include <std.cpu>\n"
        "#include <std.mem>\n"
        "#include <std.io>\n"
        "#include <std.cli>\n"
        "#include <std.list>\n"
        "#include <std.string>\n"
        "struct Vec2 {\n"
        "    a: int\n"
        "    b: int\n"
        "}\n"
        "func +(u: Vec2, v: Vec2) -> Vec2 {\n"
        "    return Vec2(u.a + v.a, u.b + v.b)\n"
        "}\n"
        "func kernel_main() {\n"
        "    cpu.dsb()\n"
        "    cpu.dmb()\n"
        "    cpu.isb()\n"
        "    sctlr := cpu.read_sctlr_el1()\n"
        "    spv := cpu.read_sp()\n"
        "    v := Vec2(5, 8) + Vec2(10, 12)\n"
        "    msg := \"arm64\" + \"-\" + \"os\"\n"
        "    mem_a := mem.alloc(32)\n"
        "    mem_b := mem.alloc(32)\n"
        "    mem.fill(mem_a, 65, 4)\n"
        "    mem.copy(mem_b, mem_a, 4)\n"
        "    b0 := mem.read_u8(mem_b)\n"
        "    cpu.atomic_store(mem_a, 10)\n"
        "    old1 := cpu.atomic_add(mem_a, 5)\n"
        "    old2 := cpu.atomic_cas(mem_a, 15, 99)\n"
        "    cur := cpu.atomic_load(mem_a)\n"
        "    xs := [3, 4]\n"
        "    list.push(xs, 5)\n"
        "    args := cli.args()\n"
        "    ex := io.file_exists(\"none\")\n"
        "    if sctlr >= 0 and spv > 0 and not ex and list.length(args) == 0 {\n"
        "        println(msg + \":\" + string(v.a) + \",\" + string(v.b) + \":\" + string(b0) + \":\" + string(old1) + \":\" + string(old2) + \":\" + string(cur) + \":\" + string(list.length(xs)))\n"
        "    }\n"
        "    mem.free(mem_a)\n"
        "    mem.free(mem_b)\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("arm64_os_test.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::arm64::CodeGenerator cg;
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.code.size() > 0);
    MT_CHECK_EQ(link::elf_arm64::linkELF64_ARM64(art, "compiler/build_bin/arm64_os_linux.elf"), true);
    MT_CHECK_EQ(link::elf_arm64::linkFreestandingELF_ARM64(art, "compiler/build_bin/arm64_os_test.elf"), true);
    MT_CHECK_EQ(link::pe_arm64::linkPE_ARM64(art, "compiler/build_bin/arm64_os_win.exe", false), true);
    MT_CHECK_EQ(link::efi_arm64::linkEFIApp_ARM64(art, "compiler/build_bin/arm64_os_efi.efi"), true);
}

MT_TEST(codegen, x64_and_arm64_full_os_primitives_kernel) {
    ensureBuildDir();
    std::string source =
        "#include <std.cpu>\n"
        "#include <std.mem>\n"
        "pf_count := 0\n"
        "last_cr2 := 0\n"
        "func pf_handler(frame: int) -> int {\n"
        "    last_cr2 = cpu.read_cr2()\n"
        "    pf_count = pf_count + 1\n"
        "    pd0 := 1060864\n" // 0x103000 = offPd0 in linkMultibootELF
        "    mem.write_u64(pd0, 10485891, 40)\n" // pd0[5] = 0xA00083 (10MiB | Present | RW | PS)
        "    cpu.invlpg(10485760)\n"
        "    return 0\n"
        "}\n"
        "func ring3_helper(stub: int) {\n"
        "    cpu.ltr(40)\n"
        "    cpu.swapgs()\n"
        "    cpu.enter_userspace(4194304, 8388608, 27, 35, 514)\n"
        "    cpu.sysretq()\n"
        "    cpu.eret()\n"
        "}\n"
        "func kernel_main() {\n"
        "    cr4 := cpu.read_cr4()\n"
        "    cpu.write_cr4(cr4)\n"
        "    t0 := cpu.rdtsc()\n"
        "    // Build minimal 64-bit GDT + GDTR and load with cpu.lgdt\n"
        "    gdt := mem.alloc(32)\n"
        "    mem.write_u64(gdt, 0, 0)\n"
        "    mem.write_u64(gdt, 49427445715107839, 8)\n"  // 0x00AF9A000000FFFF
        "    mem.write_u64(gdt, 58425848876826623, 16)\n" // 0x00CF92000000FFFF
        "    gdtr := mem.alloc(16)\n"
        "    mem.write_u16(gdtr, 23, 0)\n"
        "    mem.write_u64(gdtr, gdt, 2)\n"
        "    cpu.lgdt(gdtr)\n"
        "    // Build IDT (256 entries * 16B = 4096B) and install cpu.isr_stub for #PF (vec 14)\n"
        "    idt := mem.alloc(4096)\n"
        "    mem.zero(idt, 4096)\n"
        "    pf_stub := cpu.isr_stub(pf_handler, 1)\n"
        "    sys_stub := cpu.syscall_stub(pf_handler, 2097152)\n"
        "    // IDT[14] at offset 14*16 = 224; selector=0x08, type_attr=0x8E (142)\n"
        "    off := 224\n"
        "    mem.write_u16(idt, pf_stub, off)\n"
        "    mem.write_u16(idt, 8, off + 2)\n"
        "    mem.write_u8(idt, 0, off + 4)\n"
        "    mem.write_u8(idt, 142, off + 5)\n"
        "    mem.write_u16(idt, pf_stub >> 16, off + 6)\n"
        "    mem.write_u32(idt, pf_stub >> 32, off + 8)\n"
        "    mem.write_u32(idt, 0, off + 12)\n"
        "    idtr := mem.alloc(16)\n"
        "    mem.write_u16(idtr, 4095, 0)\n"
        "    mem.write_u64(idtr, idt, 2)\n"
        "    cpu.lidt(idtr)\n"
        "    // Test high MMIO (LAPIC ID @ 0xFEE00020 = 4276092960) inside 4GiB identity map\n"
        "    lapic := mem.read_u32(4276092960)\n"
        "    // Test PCI config space probe (0xCF8=3320, 0xCFC=3324, 0x80000000=2147483648)\n"
        "    cpu.out32(3320, 2147483648)\n"
        "    pci0 := cpu.in32(3324)\n"
        "    // Write sentinel at 10MiB (0xA00000 = 10485760), unmap pd0[5], read to trigger real #PF + IRETQ!\n"
        "    mem.write_u64(10485760, 123456)\n"
        "    pd0 := 1060864\n"
        "    mem.write_u64(pd0, 0, 40)\n"
        "    cpu.invlpg(10485760)\n"
        "    recovered := mem.read_u64(10485760)\n"
        "    t1 := cpu.rdtsc()\n"
        "    if t0 < 0 and sys_stub == 0 and lapic < 0 {\n"
        "        ring3_helper(sys_stub)\n"
        "    }\n"
        "    println(\"OS_OK:pf=\" + string(pf_count) + \":cr2=\" + string(last_cr2) + \":val=\" + string(recovered) + \":pci=\" + string(pci0) + \":tsc=\" + string(t1 >= t0) + \":stub=\" + string(sys_stub != 0) + \":cr4=\" + string(cr4))\n"
        "    cpu.cli()\n"
        "    loop {\n"
        "        cpu.wfi()\n"
        "    }\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("os_full_kernel.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV);
    auto art = cg.generate(*irRes.program);
    MT_CHECK(art.code.size() > 0);
    MT_CHECK_EQ(link::elf::linkMultibootELF(art, "compiler/build_bin/os_full_kernel.elf", "x86_64"), true);

    codegen::arm64::CodeGenerator cgArm;
    auto artArm = cgArm.generate(*irRes.program);
    MT_CHECK(artArm.code.size() > 0);
    MT_CHECK_EQ(link::elf_arm64::linkFreestandingELF_ARM64(artArm, "compiler/build_bin/arm64_full_kernel.elf"), true);
}

MT_TEST(codegen, win64_stack_args_string_map_and_native_os) {
    ensureBuildDir();
    std::string source =
        "#include <std.env>\n"
        "#include <std.process>\n"
        "#include <std.string>\n"
        "func sum6(a: int, b: int, c: int, d: int, e: int, f: int) -> int {\n"
        "    return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6\n"
        "}\n"
        "func main() -> int {\n"
        "    s1 := sum6(1, 2, 3, 4, 5, 6)\n"
        "    s2 := sum6(2, 3, 4, 5, 6, 7)\n"
        "    assert s1 == 91\n"
        "    assert s2 == 112\n"
        "    k1 := \"alpha_\" + \"key\"\n"
        "    k2 := string.substring(\"__alpha_key__\", 2, 9)\n"
        "    m: map[string, string] = {}\n"
        "    m[k1] = \"val1\"\n"
        "    assert k2 in m\n"
        "    assert m[k2] == \"val1\"\n"
        "    m[k2] = \"val2\"\n"
        "    assert m[\"alpha_key\"] == \"val2\"\n"
        "    t0 := __native_time_ms()\n"
        "    __native_sleep_ms(5)\n"
        "    t1 := __native_time_ms()\n"
        "    assert t1 >= t0\n"
        "    p := __native_mmap(4096, 3)\n"
        "    assert p != 0\n"
        "    assert __native_munmap(p, 4096)\n"
        "    pid := process.get_pid()\n"
        "    k32 := __native_dlopen(\"kernel32.dll\")\n"
        "    assert k32 != 0\n"
        "    fn_pid := __native_dlsym(k32, \"GetCurrentProcessId\")\n"
        "    assert fn_pid != 0\n"
        "    assert fn_pid() == pid\n"
        "    assert __native_dlclose(k32)\n"
        "    assert env.set_env(\"ULANG_CTEST_VAR\", \"ok99\")\n"
        "    assert env.get_env(\"ULANG_CTEST_VAR\") == \"ok99\"\n"
        "    assert string.length(env.working_dir()) > 0\n"
        "    println(\"NATIVE_OS_OK:\" + string(s1) + \":\" + string(s2) + \":\" + m[k2])\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("native_os_test.upp", source);
    auto errs = tc.check(astProg);
    MT_CHECK_EQ(errs.size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cgElf(codegen::x64::ABI::SysV);
    auto artElf = cgElf.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(artElf, "compiler/build_bin/native_os_test.elf"), true);

    codegen::x64::CodeGenerator cgWin(codegen::x64::ABI::Win64);
    auto artWin = cgWin.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(artWin, "compiler/build_bin/native_os_test.exe", false), true);
#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\native_os_test.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("NATIVE_OS_OK:91:112:val2") != std::string::npos);
#endif
}

MT_TEST(codegen, win64_real_dll_export_and_import_execution) {
    ensureBuildDir();
    std::string libSrc =
        "pub func add_mul(a: int, b: int) -> int {\n"
        "    return (a + b) * 3\n"
        "}\n"
        "pub func greet(name: string) -> string {\n"
        "    return \"Hello, \" + name + \"!\"\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(libSrc);
    parser::Parser p(std::move(lex));
    auto libAst = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);
    size_t rootCount = libAst->statements.size();

    typecheck::Checker libTc("mathlib.upp", libSrc);
    MT_CHECK_EQ(libTc.check(libAst).size(), 0u);
    auto libIr = ir::lower(libAst, libTc);
    MT_CHECK_EQ(libIr.ok(), true);

    codegen::x64::CodeGenerator cgLib(codegen::x64::ABI::Win64, true);
    auto artLib = cgLib.generate(*libIr.program);
    auto exports = mod::collectModuleExports(*libAst, rootCount);
    auto meta = mod::serializeModuleMetadata(*libAst, rootCount, "test_mathlib.dll");
    MT_CHECK_EQ(exports.size(), 2u);
    MT_CHECK_EQ(link::pe::linkPEDLL(artLib, "compiler/build_bin/test_mathlib.dll",
                                    "test_mathlib.dll", exports, meta), true);

    // Verify PE DLL header has IMAGE_FILE_DLL (0x2000) and Export Directory RVA != 0
    {
        std::ifstream in("compiler/build_bin/test_mathlib.dll", std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        MT_CHECK(bytes.size() > 0x200);
        uint32_t peOff = 0;
        std::memcpy(&peOff, &bytes[0x3C], 4);
        uint16_t chars = 0;
        std::memcpy(&chars, &bytes[peOff + 22], 2);
        MT_CHECK((chars & 0x2000) != 0);
        uint32_t expRva = 0;
        std::memcpy(&expRva, &bytes[peOff + 24 + 112], 4);
        MT_CHECK(expRva != 0);
    }

    // Now compile an EXE importing ONLY from test_mathlib.dll via .ulmeta
    std::string appSrc =
        "#include <test_mathlib>\n"
        "func main() -> int {\n"
        "    v := test_mathlib.add_mul(4, 5)\n"
        "    g := test_mathlib.greet(\"ULang\")\n"
        "    println(g + \":\" + string(v))\n"
        "    return 0\n"
        "}\n";
    auto appLex = std::make_unique<lexer::Lexer>(appSrc);
    parser::Parser appP(std::move(appLex));
    auto appAst = appP.parseProgram();
    MT_CHECK_EQ(appP.syntaxErrors().size(), 0u);
    MT_CHECK_EQ(mod::loadDllModule(appAst, "compiler/build_bin/test_mathlib.dll", "test_mathlib"), true);

    typecheck::Checker appTc("dll_app.upp", appSrc);
    MT_CHECK_EQ(appTc.check(appAst).size(), 0u);
    auto appIr = ir::lower(appAst, appTc);
    MT_CHECK_EQ(appIr.ok(), true);

    codegen::x64::CodeGenerator cgApp(codegen::x64::ABI::Win64, true);
    auto artApp = cgApp.generate(*appIr.program);
    MT_CHECK_EQ(link::pe::linkPE(artApp, "compiler/build_bin/dll_app.exe", false), true);

#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\dll_app.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("Hello, ULang!:27") != std::string::npos);
#endif
}

MT_TEST(codegen, linux_elf64_so_export_and_dynamic_import) {
    ensureBuildDir();
    std::string libSrc =
        "pub func add_mul(a: int, b: int) -> int {\n"
        "    return (a + b) * 3\n"
        "}\n"
        "pub func greet(name: string) -> string {\n"
        "    return \"Hello, \" + name + \"!\"\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(libSrc);
    parser::Parser p(std::move(lex));
    auto libAst = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);
    size_t rootCount = libAst->statements.size();

    typecheck::Checker libTc("test_math.upp", libSrc);
    MT_CHECK_EQ(libTc.check(libAst).size(), 0u);
    auto libIr = ir::lower(libAst, libTc);
    MT_CHECK_EQ(libIr.ok(), true);

    codegen::x64::CodeGenerator cgLib(codegen::x64::ABI::SysV, true);
    auto artLib = cgLib.generate(*libIr.program);
    auto modExps = mod::collectModuleExports(*libAst, rootCount);
    std::vector<link::elf::ELFExport> exports;
    for (const auto& e : modExps) {
        exports.push_back({e.irFuncName, e.exportName});
    }
    auto meta = mod::serializeModuleMetadata(*libAst, rootCount, "libtest_math.so");
    MT_CHECK_EQ(exports.size(), 2u);
    MT_CHECK_EQ(link::elf::linkELFSO(artLib, "compiler/build_bin/libtest_math.so",
                                     "libtest_math.so", exports, meta), true);

    // Verify ELF64 ET_DYN header, PT_DYNAMIC segment, and .ulmeta string table entry
    {
        std::ifstream in("compiler/build_bin/libtest_math.so", std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        MT_CHECK(bytes.size() > 0x200);
        MT_CHECK_EQ(bytes[0], 0x7F);
        MT_CHECK_EQ(bytes[1], 'E');
        MT_CHECK_EQ(bytes[2], 'L');
        MT_CHECK_EQ(bytes[3], 'F');
        MT_CHECK_EQ(bytes[4], 2); // ELFCLASS64
        uint16_t eType = 0;
        std::memcpy(&eType, &bytes[16], 2);
        MT_CHECK_EQ(eType, 3u); // ET_DYN
        std::string raw(bytes.begin(), bytes.end());
        MT_CHECK(raw.find(".ulmeta") != std::string::npos);
        MT_CHECK(raw.find("add_mul") != std::string::npos);
        MT_CHECK(raw.find("greet") != std::string::npos);
    }

    // Now compile a Linux ELF64 executable importing from libtest_math.so + using dlopen + env
    std::string appSrc =
        "#include <test_math>\n"
        "#include <std.env>\n"
        "func main() -> int {\n"
        "    v := test_math.add_mul(4, 5)\n"
        "    g := test_math.greet(\"Linux\")\n"
        "    h := __native_dlopen(\"libc.so.6\")\n"
        "    p := __native_dlsym(h, \"getpid\")\n"
        "    _ := env.get_env(\"PATH\")\n"
        "    if p != 0 { println(g + \":\" + string(v)) }\n"
        "    return 0\n"
        "}\n";
    auto appLex = std::make_unique<lexer::Lexer>(appSrc);
    parser::Parser appP(std::move(appLex));
    auto appAst = appP.parseProgram();
    MT_CHECK_EQ(appP.syntaxErrors().size(), 0u);
    MT_CHECK_EQ(mod::loadDllModule(appAst, "compiler/build_bin/libtest_math.so", "test_math"), true);

    typecheck::Checker appTc("linux_dyn_app.upp", appSrc);
    MT_CHECK_EQ(appTc.check(appAst).size(), 0u);
    auto appIr = ir::lower(appAst, appTc);
    MT_CHECK_EQ(appIr.ok(), true);

    codegen::x64::CodeGenerator cgApp(codegen::x64::ABI::SysV, true);
    auto artApp = cgApp.generate(*appIr.program);
    MT_CHECK_EQ(link::elf::linkELF(artApp, "compiler/build_bin/linux_dyn_app.elf"), true);

    std::ifstream inApp("compiler/build_bin/linux_dyn_app.elf", std::ios::binary);
    std::vector<uint8_t> appBytes((std::istreambuf_iterator<char>(inApp)), std::istreambuf_iterator<char>());
    MT_CHECK(appBytes.size() > 0x200);
    uint16_t appType = 0;
    uint16_t phNum = 0;
    std::memcpy(&appType, &appBytes[16], 2);
    std::memcpy(&phNum, &appBytes[56], 2);
    MT_CHECK_EQ(appType, 2u); // ET_EXEC
    MT_CHECK(phNum >= 4u);    // PT_LOAD + PT_INTERP + PT_DYNAMIC + PT_PHDR
    std::string appRaw(appBytes.begin(), appBytes.end());
    MT_CHECK(appRaw.find("/lib64/ld-linux-x86-64.so.2") != std::string::npos);
    MT_CHECK(appRaw.find("libtest_math.so") != std::string::npos);
    MT_CHECK(appRaw.find("libc.so.6") != std::string::npos);
}

MT_TEST(codegen, ulang_lib_path_multimodule_and_shared_resolve) {
    ensureBuildDir();
    std::filesystem::path libRoot = std::filesystem::absolute("compiler/build_bin/mock_libs");
    std::filesystem::remove_all(libRoot);
    std::filesystem::create_directories(libRoot / "awesome_pkg" / "utils");
    {
        std::ofstream f(libRoot / "awesome_pkg" / "awesome_pkg.upp");
        f << "#include <core>\npub func hello() -> string { return core.hi() }\n";
    }
    {
        std::ofstream f(libRoot / "awesome_pkg" / "utils" / "core.upp");
        f << "pub func hi() -> string { return \"ok\" }\n";
    }
    std::filesystem::copy_file("compiler/build_bin/test_mathlib.dll",
                               libRoot / "awesome_pkg" / "awesome_pkg.dll",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file("compiler/build_bin/libtest_math.so",
                               libRoot / "awesome_pkg" / "awesome_pkg.so",
                               std::filesystem::copy_options::overwrite_existing);

#ifdef _WIN32
    _putenv_s("ULANG_LIB_PATH", libRoot.string().c_str());
#else
    setenv("ULANG_LIB_PATH", libRoot.string().c_str(), 1);
#endif

    auto resRoot = mod::resolve("awesome_pkg", "unrelated.upp");
    MT_CHECK(resRoot.has_value());
    MT_CHECK(resRoot->sourcePath.find("awesome_pkg.upp") != std::string::npos);

    auto resSub = mod::resolve("awesome_pkg.utils.core", "unrelated.upp");
    MT_CHECK(resSub.has_value());
    MT_CHECK(resSub->sourcePath.find("core.upp") != std::string::npos);

    auto dllPkg = mod::resolveDll("awesome_pkg", "unrelated.upp", ".dll");
    MT_CHECK(dllPkg.has_value());
    auto soPkg = mod::resolveDll("awesome_pkg", "unrelated.upp", ".so");
    MT_CHECK(soPkg.has_value());
}

MT_TEST(codegen, auto_extern_headerless_ffi) {
    ensureBuildDir();
    const std::string source =
        "@extern(\"libc.so.6\")\n"
        "func demo_libc() -> int {\n"
        "    n1: int = puts(s: ptr = \"ULang++ Auto-FFI OK\")\n"
        "    fflush(stream: ptr = 0)\n"
        "    val: int = -42\n"
        "    a: int = labs(val)\n"
        "    if a != 42 { return 1 }\n"
        "    return n1\n"
        "}\n"
        "@extern(\"libm.so.6\")\n"
        "func demo_libm() -> float {\n"
        "    x: int = 2\n"
        "    r: float = sqrt(x: float = x)\n"
        "    return r\n"
        "}\n"
        "func main() -> int {\n"
        "    if demo_libc() < 0 { return 2 }\n"
        "    r := demo_libm()\n"
        "    if r < 1.41 or r > 1.42 { return 3 }\n"
        "    println(42)\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("auto_extern_ffi.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

#ifndef _WIN32
    ir::LowerOptions opts;
    opts.targetOs = "linux";
    opts.targetArch = "x86_64";
    auto irRes = ir::lower(astProg, tc, opts);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::SysV, true);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(art, "compiler/build_bin/auto_extern_ffi"), true);

    std::filesystem::permissions("compiler/build_bin/auto_extern_ffi",
        std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
        std::filesystem::perm_options::add);
    FILE* pipe = popen("./compiler/build_bin/auto_extern_ffi", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    printf("%s", runOut.c_str());
    MT_CHECK_EQ(pclose(pipe), 0);
    MT_CHECK(runOut.find("ULang++ Auto-FFI OK") != std::string::npos);
    MT_CHECK(runOut.find("42") != std::string::npos);
#endif
}

MT_TEST(codegen, auto_extern_scoping_rules) {
    ensureBuildDir();
    // 1. Valid function-scoped and single-line @extern usage
    const std::string okSource =
        "@extern(\"libm.so.6\")\n"
        "func only_math() -> float {\n"
        "    r: float = sqrt(x: float = 16.0)\n"
        "    return r\n"
        "}\n"
        "func main() -> int {\n"
        "    @extern(\"libc.so.6\") a: int = labs(-77)\n"
        "    if a != 77 { return 1 }\n"
        "    m := only_math()\n"
        "    if m < 3.99 or m > 4.01 { return 2 }\n"
        "    println(a)\n"
        "    return 0\n"
        "}\n";

    {
        auto lex = std::make_unique<lexer::Lexer>(okSource);
        parser::Parser p(std::move(lex));
        auto astProg = p.parseProgram();
        MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

        typecheck::Checker tc("extern_scope_ok.upp", okSource);
        MT_CHECK_EQ(tc.check(astProg).size(), 0u);
    }

    // 2. Verify @extern on function and single line does not leak to subsequent statements
    const std::string leakSource =
        "@extern(\"libm.so.6\")\n"
        "func only_math() -> float {\n"
        "    r: float = sqrt(x: float = 9.0)\n"
        "    return r\n"
        "}\n"
        "func main() -> int {\n"
        "    @extern(\"libc.so.6\") a: int = labs(-10)\n"
        "    b: int = strlen(s: ptr = \"abc\")\n"
        "    return a + b\n"
        "}\n";

    {
        auto lex = std::make_unique<lexer::Lexer>(leakSource);
        parser::Parser p(std::move(lex));
        auto astProg = p.parseProgram();
        MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

        typecheck::Checker tc("extern_scope_leak.upp", leakSource);
        auto errs = tc.check(astProg);
        MT_CHECK(!errs.empty());
    }
}

MT_TEST(codegen, optimizer_tco_cse_bounds_and_heap_growth_execution) {
    ensureBuildDir();
    std::string source =
        "#include <std.mem>\n"
        "#include <std.string>\n"
        "func gcd(a: int, b: int) -> int {\n"
        "    if b == 0 { return a }\n"
        "    return gcd(b, a % b)\n"
        "}\n"
        "func sum_acc(n: int, acc: int) -> int {\n"
        "    if n <= 0 { return acc }\n"
        "    return sum_acc(n - 1, acc + n)\n"
        "}\n"
        "func branch_cse(flag: int, x: int) -> int {\n"
        "    res := 0\n"
        "    if flag == 1 {\n"
        "        a := x + 5\n"
        "        res = a\n"
        "    } else {\n"
        "        b := x + 5\n"
        "        res = b + 1\n"
        "    }\n"
        "    return res\n"
        "}\n"
        "func main() -> int {\n"
        "    if gcd(48, 18) != 6 {\n"
        "        println(\"TCO_GCD_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    if sum_acc(1000, 0) != 500500 {\n"
        "        println(\"TCO_SUM_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    if branch_cse(0, 10) != 16 {\n"
        "        println(\"CSE_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    // Test >16MB heap growth + chunk split/reuse\n"
        "    big1 := mem.alloc(20 * 1024 * 1024)\n"
        "    big2 := mem.alloc(8 * 1024 * 1024)\n"
        "    if big1 == 0 or big2 == 0 {\n"
        "        println(\"HEAP_GROW_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    mem.write_u64(big1, 111, 0)\n"
        "    mem.write_u64(big2, 222, 0)\n"
        "    if mem.read_u64(big1, 0) != 111 or mem.read_u64(big2, 0) != 222 {\n"
        "        println(\"HEAP_RW_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    blk := mem.alloc(256)\n"
        "    mem.free(blk)\n"
        "    s1 := mem.alloc(64)\n"
        "    s2 := mem.alloc(64)\n"
        "    if s1 == 0 or s2 == 0 or s1 == s2 {\n"
        "        println(\"SPLIT_FAIL\")\n"
        "        return 1\n"
        "    }\n"
        "    // Test string.from_bytes\n"
        "    sb := mem.alloc(8)\n"
        "    mem.write_u8(sb, 72, 0)\n"
        "    mem.write_u8(sb, 73, 1)\n"
        "    mem.write_u8(sb, 33, 2)\n"
        "    st := string.from_bytes(sb, 3)\n"
        "    mem.free(sb)\n"
        "    if st != \"HI!\" {\n"
        "        println(\"FB_FAIL:\" + st)\n"
        "        return 1\n"
        "    }\n"
        "    // Test list bounds check caught by try/catch\n"
        "    caught := \"\"\n"
        "    try {\n"
        "        xs := [10, 20]\n"
        "        _ := xs[5]\n"
        "        println(\"OOB_NOT_CAUGHT\")\n"
        "        return 1\n"
        "    } catch (e: string) {\n"
        "        caught = e\n"
        "    }\n"
        "    if caught != \"index out of bounds\" {\n"
        "        println(\"OOB_MSG_FAIL:\" + caught)\n"
        "        return 1\n"
        "    }\n"
        "    println(\"ALL_HARDENING_OK\")\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("hardening.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    auto irRes = ir::lower(astProg, tc);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64, true);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/hardening.exe", false), true);

    codegen::x64::CodeGenerator cgElf(codegen::x64::ABI::SysV, false);
    auto artElf = cgElf.generate(*irRes.program);
    MT_CHECK_EQ(link::elf::linkELF(artElf, "compiler/build_bin/hardening.elf"), true);

#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\hardening.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("ALL_HARDENING_OK") != std::string::npos);
#endif
}

MT_TEST(codegen, dunder_variables_execution) {
    ensureBuildDir();
    std::string source =
        "func main() -> int {\n"
        "    if __version__ != \"2.4.4\" { return 1 }\n"
        "    if __os__ != \"windows\" { return 2 }\n"
        "    if __arch__ != \"x86_64\" { return 3 }\n"
        "    if __name__ != \"__main__\" { return 4 }\n"
        "    if __file__ != \"dir/dunder_exec.upp\" { return 5 }\n"
        "    if __dir__ != \"dir\" or __dirname__ != \"dir\" { return 6 }\n"
        "    if __exe__ != \"dunder_exec.exe\" { return 7 }\n"
        "    if __line__ != 9 { return 8 }\n"
        "    if __column__ != 8 { return 9 }\n"
        "    if not __compiled__ { return 10 }\n"
        "    _ := len(__argv__)\n"
        "    println(\"DUNDER_OK:\" + __version__)\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("dir/dunder_exec.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    ir::LowerOptions opts;
    opts.targetOs = "windows";
    opts.targetArch = "x86_64";
    opts.exePath = "dunder_exec.exe";
    auto irRes = ir::lower(astProg, tc, opts);
    MT_CHECK_EQ(irRes.ok(), true);
    ir::optimize(*irRes.program);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64, true);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/dunder_exec.exe", false), true);

#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\dunder_exec.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("DUNDER_OK:2.4.4") != std::string::npos);
#endif
}

MT_TEST(codegen, references_and_float_println_execution) {
    ensureBuildDir();
    std::string source =
        "struct Counter { val: int }\n"
        "g_val := 100\n"
        "func inc(x: int&) {\n"
        "    x = x + 1\n"
        "}\n"
        "func swap[T](a: T&, b: T&) {\n"
        "    tmp := a\n"
        "    a = b\n"
        "    b = tmp\n"
        "}\n"
        "func scale_ref(f: float&, factor: float) {\n"
        "    f = f * factor\n"
        "}\n"
        "func main() -> int {\n"
        "    x := 10\n"
        "    r: int& = x\n"
        "    r = 15\n"
        "    inc(x)\n"
        "    if x != 16 { return 1 }\n"
        "    y := 99\n"
        "    swap(x, y)\n"
        "    if x != 99 or y != 16 { return 2 }\n"
        "    inc(g_val)\n"
        "    if g_val != 101 { return 3 }\n"
        "    c := Counter(5)\n"
        "    inc(c.val)\n"
        "    if c.val != 6 { return 4 }\n"
        "    arr := [20, 30]\n"
        "    inc(arr[1])\n"
        "    if arr[1] != 31 { return 5 }\n"
        "    fl := 3.5\n"
        "    scale_ref(fl, 2.0)\n"
        "    println(fl)\n"
        "    s := \"-12.25\"\n"
        "    parsed := float(s)\n"
        "    println(parsed)\n"
        "    return 0\n"
        "}\n";

    auto lex = std::make_unique<lexer::Lexer>(source);
    parser::Parser p(std::move(lex));
    auto astProg = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    typecheck::Checker tc("refs_float.upp", source);
    MT_CHECK_EQ(tc.check(astProg).size(), 0u);

    ir::LowerOptions opts;
    opts.targetOs = "windows";
    opts.targetArch = "x86_64";
    auto irRes = ir::lower(astProg, tc, opts);
    MT_CHECK_EQ(irRes.ok(), true);

    codegen::x64::CodeGenerator cg(codegen::x64::ABI::Win64, true);
    auto art = cg.generate(*irRes.program);
    MT_CHECK_EQ(link::pe::linkPE(art, "compiler/build_bin/refs_float.exe", false), true);

#ifdef _WIN32
    FILE* pipe = _popen("compiler\\build_bin\\refs_float.exe", "r");
    MT_CHECK(pipe != nullptr);
    char buf[256];
    std::string runOut;
    while (std::fgets(buf, sizeof(buf), pipe)) runOut += buf;
    MT_CHECK_EQ(_pclose(pipe), 0);
    MT_CHECK(runOut.find("7") != std::string::npos);
    MT_CHECK(runOut.find("-12.25") != std::string::npos);
#endif
}
