// Copyright 2026 ULang++ Programming Language
// SPDX-License-Identifier: Apache-2.0
//
// Port of pkg/typecheck/typecheck_test.go to C++.

#include "lexer/lexer.h"
#include "microtest/microtest.h"
#include "parser/parser.h"
#include "typecheck/typecheck.h"

#include <memory>
#include <string>
#include <vector>

using namespace ulang;
using namespace ulang::typecheck;

namespace {

std::vector<std::string> check(const std::string& src) {
    auto srcBuf = std::make_shared<std::string>(src);
    auto l = std::make_unique<lexer::Lexer>(srcBuf);
    parser::Parser p(std::move(l));
    auto prog = p.parseProgram();
    MT_CHECK_EQ(p.syntaxErrors().size(), 0u);

    Checker c("test.al", src);
    auto errs = c.check(prog);

    std::vector<std::string> msgs;
    for (const auto& e : errs) {
        msgs.push_back(e->message + " | " + e->suggestion);
    }
    return msgs;
}

} // namespace

MT_TEST(typecheck, annotated_and_inferred) {
    const std::string src =
        "x: int = 5\n"
        "y := 7\n"
        "z: float = 2.0\n"
        "println(x + y)\n";
    auto errs = check(src);
    MT_CHECK_EQ(errs.size(), 0u);
}

MT_TEST(typecheck, functions_and_structs) {
    const std::string src =
        "struct P {\n"
        "    name: string\n"
        "    age: int = 18\n"
        "}\n"
        "func older(p: P) -> int {\n"
        "    return p.age + 1\n"
        "}\n"
        "q := P(\"a\")\n"
        "n: int = older(q)\n";
    auto errs = check(src);
    MT_CHECK_EQ(errs.size(), 0u);
}

MT_TEST(typecheck, assert_condition_is_checked) {
    const std::string src =
        "values := [1, 2, 3]\n"
        "assert len(values) == 3\n"
        "assert values[0] == 1\n";
    auto errs = check(src);
    MT_CHECK_EQ(errs.size(), 0u);
}

MT_TEST(typecheck, type_mismatch_detected) {
    const std::string src =
        "x: int = \"hello\"\n";
    auto errs = check(src);
    MT_CHECK(errs.size() > 0u);
}

MT_TEST(typecheck, const_reassignment_rejected) {
    auto errs = check("const x := 5\nx = 6\n");
    MT_CHECK(errs.size() > 0u);
}

MT_TEST(typecheck, mutable_reassignment_allowed) {
    auto errs = check("x := 5\nx = 6\n");
    MT_CHECK_EQ(errs.size(), 0u);
}

MT_TEST(typecheck, constexpr_requires_constant_initializer) {
    auto errs = check("x := 5\nconstexpr N := x + 1\n");
    MT_CHECK(errs.size() > 0u);
}

MT_TEST(typecheck, undefined_variable_detected) {
    const std::string src =
        "println(unknown_var)\n";
    auto errs = check(src);
    MT_CHECK(errs.size() > 0u);
}

MT_TEST(typecheck, call_argument_types_and_zero_arg_checked) {
    MT_CHECK(check("func f(x: int) -> int { return x }\n y := f(\"bad\")\n").size() > 0u);
    MT_CHECK(check("func g() {}\ng(1)\n").size() > 0u);
    MT_CHECK_EQ(check("func f(x: int) -> int { return x }\n y: int = f(42)\n").size(), 0u);
}

MT_TEST(typecheck, overloads_and_generics_resolved) {
    const std::string okSrc =
        "func twice(a: int) -> int { return a + a }\n"
        "func twice(a: float) -> float { return a + a }\n"
        "func id[T](x: T) -> T { return x }\n"
        "a: int = twice(3)\n"
        "b: float = twice(1.5)\n"
        "c: string = id(\"ok\")\n";
    MT_CHECK_EQ(check(okSrc).size(), 0u);

    const std::string badOverload =
        "func twice(a: int) -> int { return a + a }\n"
        "func twice(a: float) -> float { return a + a }\n"
        "twice(\"nope\")\n";
    MT_CHECK(check(badOverload).size() > 0u);

    const std::string badGeneric =
        "func pair[T](a: T, b: T) -> T { return a }\n"
        "pair(1, \"two\")\n";
    MT_CHECK(check(badGeneric).size() > 0u);
}

MT_TEST(typecheck, struct_constructor_and_destructor_checked) {
    const std::string okSrc =
        "struct Vec { x: int\n y: int }\n"
        "func ~Vec(self: Vec) {}\n"
        "v: Vec = Vec(1, 2)\n";
    MT_CHECK_EQ(check(okSrc).size(), 0u);

    MT_CHECK(check("struct Vec { x: int\n y: int }\n v := Vec(1)\n").size() > 0u);
    MT_CHECK(check("struct Vec { x: int\n y: int }\n v := Vec(1, \"two\")\n").size() > 0u);
}

MT_TEST(typecheck, control_flow_and_return_checked) {
    MT_CHECK(check("break\n").size() > 0u);
    MT_CHECK(check("continue\n").size() > 0u);
    MT_CHECK(check("return 1\n").size() > 0u);
    MT_CHECK(check("func f() { return 1 }\n").size() > 0u);
    MT_CHECK(check("func f() -> int { return }\n").size() > 0u);
    MT_CHECK(check("for x in 42 { println(x) }\n").size() > 0u);
    MT_CHECK_EQ(check("loop { break }\n").size(), 0u);
}

MT_TEST(typecheck, match_and_operators_checked) {
    MT_CHECK(check("match 1 {\n case \"a\" { println(\"no\") }\n}\n").size() > 0u);
    MT_CHECK_EQ(check("match 1 {\n case 1 { println(\"one\") }\n else { println(\"other\") }\n}\n").size(), 0u);
    MT_CHECK(check("x := \"a\" * 2\n").size() > 0u);
    MT_CHECK(check("x := 1 and 2\n").size() > 0u);
    MT_CHECK(check("(1 + 2) = 3\n").size() > 0u);
}

MT_TEST(typecheck, null_narrowing_and_typed_catch) {
    const std::string okSrc =
        "struct MyErr { code: int }\n"
        "x: string | null = \"hi\"\n"
        "if x != null {\n"
        "    s: string = x\n"
        "    println(s)\n"
        "}\n"
        "try {\n"
        "    throw MyErr(1)\n"
        "} catch (e: MyErr) {\n"
        "    c: int = e.code\n"
        "}\n";
    MT_CHECK_EQ(check(okSrc).size(), 0u);
}

MT_TEST(typecheck, nested_generics_and_module_scope) {
    const std::string nestedSrc =
        "func flatten(rows: list[list[string]]) -> list[map[string, string]] {\n"
        "    out: list[map[string, string]] = []\n"
        "    return out\n"
        "}\n"
        "d: int = __native_chdir(\".\")\n";
    MT_CHECK_EQ(check(nestedSrc).size(), 0u);
}

MT_TEST(typecheck, reference_types_and_lvalue_checks) {
    const std::string okSrc =
        "struct Pair { a: int\n b: int }\n"
        "func inc(x: int&) {\n"
        "    x = x + 1\n"
        "}\n"
        "func swap[T](a: T&, b: T&) {\n"
        "    tmp: T = a\n"
        "    a = b\n"
        "    b = tmp\n"
        "}\n"
        "v := 10\n"
        "r: int& = v\n"
        "r = 20\n"
        "inc(v)\n"
        "w := 30\n"
        "swap(v, w)\n"
        "p := Pair(1, 2)\n"
        "inc(p.a)\n"
        "arr := [1, 2, 3]\n"
        "inc(arr[0])\n";
    MT_CHECK_EQ(check(okSrc).size(), 0u);

    // Reject rvalue, const, and type-mismatched bindings
    MT_CHECK(check("func inc(x: int&) {}\ninc(42)\n").size() > 0u);
    MT_CHECK(check("func inc(x: int&) {}\nconst c := 5\ninc(c)\n").size() > 0u);
    MT_CHECK(check("func inc(x: int&) {}\nf := 1.5\ninc(f)\n").size() > 0u);
    MT_CHECK(check("r: int& = 42\n").size() > 0u);
    MT_CHECK(check("const c := 5\nr: int& = c\n").size() > 0u);
}
