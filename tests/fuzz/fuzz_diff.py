import argparse
import os
import random
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import FIRST_COMPLETED, ProcessPoolExecutor, wait

NUM_TESTS = 25000
SEED_BASE = 11100
WORKERS = 12
DEFAULT_TIMEOUT = 15.0

FRONTEND_PROBE = """@inline
func increment(x: int) -> int { return x + 1 }

func main() {
    constexpr LIMIT: int = 4 * 3
    twice := |n: int| n * 2
    step := increment
    result := 5 |> step
    if result < LIMIT { println(twice(result)) }
}
"""


class DualGen:
    def __init__(self, rng: random.Random):
        self.rng = rng
        self.upp = []
        self.cpp = [
            "#include <cstdio>\n",
            "#include <cstdint>\n",
            "#include <cstdlib>\n",
            "#include <cstring>\n",
            "#include <cmath>\n",
            "#include <vector>\n",
            "#include <functional>\n\n",
        ]
        self.tmp_id = 0

    def emit(self, u_line: str, c_line: str, indent: int = 1):
        pad = "    " * indent
        self.upp.append(pad + u_line + "\n")
        self.cpp.append(pad + c_line + "\n")

    def gen_i64(self, i64_vars, u32_vars, list_vars, depth=0):
        if depth >= 3 or self.rng.random() < 0.45:
            choices = ["i64", "const", "list", "struct", "class"]
            if u32_vars:
                choices.append("u32")
            choice = self.rng.choice(choices)
            if choice == "i64" and i64_vars:
                v = self.rng.choice(i64_vars)
                return v, v
            if choice == "u32" and u32_vars:
                uv = self.rng.choice(u32_vars)
                return f"int({uv})", f"int64_t({uv})"
            if choice == "list" and list_vars:
                lv, llen = self.rng.choice(list_vars)
                idx = self.rng.randint(0, llen - 1)
                return f"{lv}[{idx}]", f"{lv}[{idx}]"
            if choice == "struct":
                fld = self.rng.choice(["x", "y"])
                return f"st.{fld}", f"st.{fld}"
            if choice == "class":
                fld = self.rng.choice(["val", "extra"])
                return f"obj.{fld}", f"obj.{fld}"
            c = self.rng.randint(-50, 100)
            return str(c), f"int64_t({c})"

        op = self.rng.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"])
        lu, lc = self.gen_i64(i64_vars, u32_vars, list_vars, depth + 1)
        ru, rc = self.gen_i64(i64_vars, u32_vars, list_vars, depth + 1)

        if op in ("/", "%"):
            d = self.rng.randint(1, 16)
            return f"({lu} {op} {d})", f"({lc} {op} int64_t({d}))"
        if op == "&":
            return f"__bit_and({lu}, {ru})", f"({lc} & {rc})"
        if op == "|":
            return f"__bit_or({lu}, {ru})", f"({lc} | {rc})"
        if op == "^":
            return f"__bit_xor({lu}, {ru})", f"({lc} ^ {rc})"
        if op == "<<":
            sh = self.rng.randint(1, 12)
            return f"({lu} << {sh})", f"int64_t(uint64_t({lc}) << {sh})"
        if op == ">>":
            sh = self.rng.randint(1, 12)
            return f"(__bit_and({lu}, 65535) >> {sh})", f"int64_t((uint64_t({lc}) & 65535ULL) >> {sh})"
        return f"({lu} {op} {ru})", f"({lc} {op} {rc})"

    def gen_u32(self, u32_vars, i64_vars, depth=0):
        if depth >= 2 or self.rng.random() < 0.45:
            if u32_vars and self.rng.random() < 0.65:
                v = self.rng.choice(u32_vars)
                return v, v
            if i64_vars and self.rng.random() < 0.35:
                iv = self.rng.choice(i64_vars)
                return f"u32({iv})", f"uint32_t({iv})"
            c = self.rng.randint(0, 50000)
            return f"u32({c})", f"uint32_t({c}U)"

        op = self.rng.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"])
        lu, lc = self.gen_u32(u32_vars, i64_vars, depth + 1)
        ru, rc = self.gen_u32(u32_vars, i64_vars, depth + 1)

        if op in ("/", "%"):
            d = self.rng.choice([3, 5, 7, 8, 10, 11, 13, 16, 29, 97])
            return f"({lu} {op} u32({d}))", f"uint32_t({lc} {op} uint32_t({d}U))"
        if op == "&":
            return f"__bit_and({lu}, {ru})", f"uint32_t({lc} & {rc})"
        if op == "|":
            return f"__bit_or({lu}, {ru})", f"uint32_t({lc} | {rc})"
        if op == "^":
            return f"__bit_xor({lu}, {ru})", f"uint32_t({lc} ^ {rc})"
        if op == "<<":
            sh = self.rng.randint(1, 15)
            return f"({lu} << u32({sh}))", f"uint32_t({lc} << {sh}U)"
        if op == ">>":
            sh = self.rng.randint(1, 15)
            return f"({lu} >> u32({sh}))", f"uint32_t({lc} >> {sh}U)"
        return f"({lu} {op} {ru})", f"uint32_t({lc} {op} {rc})"

    def gen_f64(self, f64_vars, i64_vars, depth=0):
        if depth >= 2 or self.rng.random() < 0.5:
            if f64_vars and self.rng.random() < 0.6:
                v = self.rng.choice(f64_vars)
                return v, v
            if i64_vars and self.rng.random() < 0.4:
                iv = self.rng.choice(i64_vars)
                return f"float(({iv} % 100))", f"double(({iv} % 100))"
            c = self.rng.choice([-12.5, -3.25, 0.5, 1.25, 2.5, 7.75, 15.0])
            return f"{c}", f"double({c})"

        op = self.rng.choice(["+", "-", "*", "/"])
        lu, lc = self.gen_f64(f64_vars, i64_vars, depth + 1)
        if op == "/":
            denom = self.rng.choice([2.0, 4.0, 5.0, 8.0, 10.0])
            return f"({lu} / {denom})", f"({lc} / double({denom}))"
        ru, rc = self.gen_f64(f64_vars, i64_vars, depth + 1)
        return f"({lu} {op} {ru})", f"({lc} {op} {rc})"

    def gen_cond(self, i64_vars, u32_vars, f64_vars, list_vars):
        mode = self.rng.choices(["i64", "u32", "f64"], weights=[55, 25, 20])[0]
        if mode == "u32" and u32_vars:
            lu, lc = self.gen_u32(u32_vars, i64_vars, 1)
            ru, rc = self.gen_u32(u32_vars, i64_vars, 1)
            cmp_op = self.rng.choice(["==", "!=", "<", "<=", ">", ">="])
            return f"({lu} {cmp_op} {ru})", f"({lc} {cmp_op} {rc})"
        if mode == "f64" and f64_vars:
            lu, lc = self.gen_f64(f64_vars, i64_vars, 1)
            ru, rc = self.gen_f64(f64_vars, i64_vars, 1)
            cmp_op = self.rng.choice(["<", "<=", ">", ">="])
            return f"({lu} {cmp_op} {ru})", f"({lc} {cmp_op} {rc})"

        lu, lc = self.gen_i64(i64_vars, u32_vars, list_vars, 1)
        ru, rc = self.gen_i64(i64_vars, u32_vars, list_vars, 1)
        cmp_op = self.rng.choice(["==", "!=", "<", "<=", ">", ">="])
        return f"({lu} {cmp_op} {ru})", f"({lc} {cmp_op} {rc})"
    def gen_block(self, i64_vars, u32_vars, f64_vars, list_vars, indent=1, in_loop=False, depth=0):
        num_stmts = self.rng.randint(2, 4)
        emitted_any = False
        for s_idx in range(num_stmts):
            can_ctrl = in_loop and emitted_any and (s_idx + 1 == num_stmts)
            can_ret = (depth > 0) and emitted_any and (s_idx + 1 == num_stmts)
            kind = self.rng.choices(
                [
                    "assign_i64",
                    "assign_u32",
                    "assign_f64",
                    "list_set",
                    "ref_mut",
                    "struct_mut",
                    "poly_call",
                    "many_args_call",
                    "ffi_call",
                    "rec_call",
                    "nullable_narrow",
                    "dyn_list_op",
                    "str_map_op",
                    "match_enum",
                    "if",
                    "for_range",
                    "while",
                    "loop_ctrl",
                    "early_ret",
                    "matrix_op",
                    "match_int",
                    "global_mut",
                    "ffi_variadic_snprintf",
                ],
                weights=[
                    14,
                    7,
                    7,
                    6,
                    6,
                    5,
                    7,
                    7,
                    9,
                    5,
                    7,
                    6,
                    5,
                    5 if depth < 2 else 0,
                    9 if depth < 2 else 0,
                    5 if depth < 2 else 0,
                    5 if depth < 2 else 0,
                    5 if can_ctrl else 0,
                    4 if can_ret else 0,
                    6,
                    6,
                    6,
                    7,
                ],
            )[0]

            if kind == "assign_i64":
                target = self.rng.choice(i64_vars)
                eu, ec = self.gen_i64(i64_vars, u32_vars, list_vars, 0)
                self.emit(f"{target} = {eu}", f"{target} = {ec};", indent)
                emitted_any = True

            elif kind == "assign_u32" and u32_vars:
                target = self.rng.choice(u32_vars)
                eu, ec = self.gen_u32(u32_vars, i64_vars, 0)
                self.emit(f"{target} = {eu}", f"{target} = {ec};", indent)
                emitted_any = True

            elif kind == "assign_f64" and f64_vars:
                target = self.rng.choice(f64_vars)
                eu, ec = self.gen_f64(f64_vars, i64_vars, 0)
                self.emit(f"{target} = {eu}", f"{target} = {ec};", indent)
                emitted_any = True

            elif kind == "list_set" and list_vars:
                lv, llen = self.rng.choice(list_vars)
                idx = self.rng.randint(0, llen - 1)
                eu, ec = self.gen_i64(i64_vars, u32_vars, list_vars, 1)
                self.emit(f"{lv}[{idx}] = {eu}", f"{lv}[{idx}] = {ec};", indent)
                emitted_any = True

            elif kind == "ref_mut" and list_vars:
                lv, llen = self.rng.choice(list_vars)
                idx = self.rng.randint(0, llen - 1)
                delta = self.rng.randint(-15, 25)
                if self.rng.random() < 0.5:
                    self.emit(
                        f"mut_ref({lv}[{idx}], {delta})",
                        f"mut_ref({lv}[{idx}], {delta});",
                        indent,
                    )
                else:
                    self.emit(
                        f"pick_ref({lv}, {idx}) = {lv}[{idx}] + {delta}",
                        f"pick_ref({lv}, {idx}) = {lv}[{idx}] + {delta};",
                        indent,
                    )
                emitted_any = True

            elif kind == "struct_mut":
                fld = self.rng.choice(["x", "y"])
                eu, ec = self.gen_i64(i64_vars, u32_vars, list_vars, 1)
                self.emit(f"st.{fld} = {eu}", f"st.{fld} = {ec};", indent)
                emitted_any = True

            elif kind == "poly_call":
                self.tmp_id += 1
                bv = f"br_{self.tmp_id}"
                d = self.rng.randint(-10, 20)
                self.emit(f"{bv}: Base = obj", f"Base& {bv} = obj;", indent)
                self.emit(f"acc = acc + {bv}.bump({d})", f"acc = acc + {bv}.bump({d});", indent)
                emitted_any = True

            elif kind == "many_args_call":
                self.emit(
                    "acc = acc + sum9(a, b, acc, v1, v2, int(u1), int(u2), st.x, obj.val)",
                    "acc = acc + sum9(a, b, acc, v1, v2, int64_t(u1), int64_t(u2), st.x, obj.val);",
                    indent,
                )
                emitted_any = True

            elif kind == "ffi_call":
                self.tmp_id += 1
                fv = f"ffi_{self.tmp_id}"
                sub = self.rng.choice(["labs", "sqrt", "pow", "hypot", "strlen", "strcmp"])
                if sub == "labs":
                    self.emit(
                        f"{fv}: int = labs(v1)\n" + ("    " * indent) + f"acc = acc + ({fv} % 97)",
                        f"int64_t {fv} = std::llabs(v1); acc = acc + ({fv} % 97);",
                        indent,
                    )
                elif sub == "sqrt":
                    self.emit(
                        f"{fv}: float = sqrt(x: float = 16.0)\n" + ("    " * indent) + f"acc = acc + int({fv})",
                        f"double {fv} = std::sqrt(16.0); acc = acc + int64_t({fv});",
                        indent,
                    )
                elif sub == "pow":
                    self.emit(
                        f"{fv}: float = pow(x: float = 2.0, y: float = 6.0)\n" + ("    " * indent) + f"acc = acc + int({fv})",
                        f"double {fv} = std::pow(2.0, 6.0); acc = acc + int64_t({fv});",
                        indent,
                    )
                elif sub == "hypot":
                    self.emit(
                        f"{fv}: float = hypot(x: float = 3.0, y: float = 4.0)\n" + ("    " * indent) + f"acc = acc + int({fv})",
                        f"double {fv} = std::hypot(3.0, 4.0); acc = acc + int64_t({fv});",
                        indent,
                    )
                elif sub == "strlen":
                    self.emit(
                        f'{fv}: int = strlen(s: ptr = "ULangFFI")\n' + ("    " * indent) + f"acc = acc + {fv}",
                        f'int64_t {fv} = int64_t(std::strlen("ULangFFI")); acc = acc + {fv};',
                        indent,
                    )
                else:
                    self.emit(
                        f'{fv}: int = strcmp(a: ptr = "abc", b: ptr = "abc")\n' + ("    " * indent) + f"acc = acc + {fv} + 3",
                        f'int64_t {fv} = int64_t(std::strcmp("abc", "abc")); acc = acc + {fv} + 3;',
                        indent,
                    )
                emitted_any = True

            elif kind == "rec_call":
                n_rec = self.rng.randint(1, 6)
                self.emit(
                    f"acc = acc + fib_rec({n_rec})",
                    f"acc = acc + fib_rec({n_rec});",
                    indent,
                )
                emitted_any = True
            elif kind == "nullable_narrow":
                self.tmp_id += 1
                nv = f"opt_{self.tmp_id}"
                self.emit(f"{nv}: int | null = null", f"bool {nv}_has = false; int64_t {nv}_val = 0;", indent)
                self.emit(f"if (a % 2) == 0 {{ {nv} = v1 }}", f"if ((a % 2) == 0) {{ {nv}_has = true; {nv}_val = v1; }}", indent)
                self.emit(
                    f"if {nv} != null {{ acc = acc + {nv} }} else {{ acc = acc - 5 }}",
                    f"if ({nv}_has) {{ acc = acc + {nv}_val; }} else {{ acc = acc - 5; }}",
                    indent,
                )
                emitted_any = True

            elif kind == "dyn_list_op":
                self.tmp_id += 1
                dl = f"dlist_{self.tmp_id}"
                self.emit(f"{dl} := [a, b]", f"std::vector<int64_t> {dl} = {{a, b}};", indent)
                self.emit(f"append({dl}, v1)", f"{dl}.push_back(v1);", indent)
                self.emit(f"push({dl}, v2)", f"{dl}.push_back(v2);", indent)
                self.emit(f"pop({dl})", f"{dl}.pop_back();", indent)
                self.emit(
                    f"acc = acc + len({dl}) + {dl}[2]",
                    f"acc = acc + int64_t({dl}.size()) + {dl}[2];",
                    indent,
                )
                emitted_any = True

            elif kind == "str_map_op":
                self.tmp_id += 1
                sv = f"s_tmp_{self.tmp_id}"
                k_idx = self.rng.randint(0, 2)
                self.emit(
                    f'{sv} := "v=" + string(acc % 100)',
                    f'char {sv}_buf[64]; int {sv}_len = std::snprintf({sv}_buf, 64, "v=%lld", (long long)(acc % 100));',
                    indent,
                )
                self.emit(
                    f'mp["k{k_idx}"] = len({sv}) + id_val(v1)',
                    f'mp[{k_idx}] = int64_t({sv}_len) + id_val(v1);',
                    indent,
                )
                self.emit(
                    f'acc = acc + mp["k{k_idx}"]',
                    f'acc = acc + mp[{k_idx}];',
                    indent,
                )
                emitted_any = True

            elif kind == "match_enum":
                self.emit("match mode {", "switch (mode) {", indent)
                self.emit("case Mode.Fast {", "case Mode::Fast: {", indent + 1)
                self.emit("acc = acc + 7", "acc += 7;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("case Mode.Safe {", "case Mode::Safe: {", indent + 1)
                self.emit("acc = acc - 3", "acc -= 3;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("else {", "default: {", indent + 1)
                self.emit("acc = acc + 11", "acc += 11;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "if":
                cu, cc = self.gen_cond(i64_vars, u32_vars, f64_vars, list_vars)
                self.emit(f"if {cu} {{", f"if ({cc}) {{", indent)
                self.gen_block(i64_vars, u32_vars, f64_vars, list_vars, indent + 1, in_loop, depth + 1)
                if self.rng.random() < 0.5:
                    self.emit("} else {", "} else {", indent)
                    self.gen_block(i64_vars, u32_vars, f64_vars, list_vars, indent + 1, in_loop, depth + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "for_range":
                self.tmp_id += 1
                iv = f"fi_{self.tmp_id}"
                hi = self.rng.randint(2, 5)
                self.emit(f"for {iv} in 0..{hi} {{", f"for (int64_t {iv} = 0; {iv} < {hi}; ++{iv}) {{", indent)
                self.emit(f"acc = acc + {iv}", f"acc += {iv};", indent + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "while":
                self.tmp_id += 1
                iter_var = f"it_{self.tmp_id}"
                limit = self.rng.randint(2, 6)
                self.emit(f"{iter_var} := 0", f"int64_t {iter_var} = 0;", indent)
                self.emit(f"while {iter_var} < {limit} {{", f"while ({iter_var} < {limit}) {{", indent)
                self.emit(f"{iter_var} = {iter_var} + 1", f"{iter_var}++;", indent + 1)
                self.gen_block(i64_vars, u32_vars, f64_vars, list_vars, indent + 1, True, depth + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "loop_ctrl" and can_ctrl:
                ctrl = self.rng.choice(["break", "continue"])
                self.emit(ctrl, f"{ctrl};", indent)
                emitted_any = True

            elif kind == "early_ret" and can_ret:
                eu, ec = self.gen_i64(i64_vars, u32_vars, list_vars, 1)
                self.emit(f"return {eu}", f"return {ec};", indent)
                emitted_any = True

            elif kind == "matrix_op":
                self.tmp_id += 1
                mid = self.tmp_id
                self.emit(
                    f"mat_{mid} := [[a, b], [v1, v2]]",
                    f"std::vector<std::vector<int64_t>> mat_{mid} = {{{{a, b}}, {{v1, v2}}}};",
                    indent,
                )
                self.emit(
                    f"mat_{mid}[1][0] = mat_{mid}[0][1] + 5",
                    f"mat_{mid}[1][0] = mat_{mid}[0][1] + 5;",
                    indent,
                )
                self.emit(
                    f"acc = acc + mat_{mid}[0][0] + mat_{mid}[1][0]",
                    f"acc = acc + mat_{mid}[0][0] + mat_{mid}[1][0];",
                    indent,
                )
                emitted_any = True

            elif kind == "match_int":
                self.emit("match (a % 5) {", "switch (a % 5) {", indent)
                self.emit("case 0 {", "case 0: {", indent + 1)
                self.emit("acc = acc + 19", "acc += 19;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("case 1 {", "case 1: {", indent + 1)
                self.emit("acc = acc + 13", "acc += 13;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("case 2 {", "case 2: {", indent + 1)
                self.emit("acc = acc - 11", "acc -= 11;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("else {", "default: {", indent + 1)
                self.emit("acc = acc + 3", "acc += 3;", indent + 2)
                self.emit("}", "break; }", indent + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "global_mut":
                delta = self.rng.randint(-9, 17)
                self.emit(f"g_counter = g_counter + {delta}", f"g_counter += {delta};", indent)
                self.emit("acc = acc + (g_counter % 101)", "acc += (g_counter % 101);", indent)
                emitted_any = True

            elif kind == "ffi_variadic_snprintf":
                self.tmp_id += 1
                sid = self.tmp_id
                self.emit(
                    f'buf_{sid}: ptr = malloc(size: int = 64)',
                    f'char buf_{sid}[64];',
                    indent,
                )
                self.emit(
                    f'n_{sid}: int = snprintf(dst: ptr = buf_{sid}, sz: int = 64, fmt: ptr = "%lld_%s", val: int = v1, tag: ptr = "ffi")',
                    f'int64_t n_{sid} = int64_t(std::snprintf(buf_{sid}, 64, "%lld_%s", (long long)v1, "ffi"));',
                    indent,
                )
                self.emit(
                    f'len_{sid}: int = strlen(s: ptr = buf_{sid})',
                    f'int64_t len_{sid} = int64_t(std::strlen(buf_{sid}));',
                    indent,
                )
                self.emit(
                    f'free(p: ptr = buf_{sid})',
                    f'(void)buf_{sid};',
                    indent,
                )
                self.emit(
                    f'acc = acc + n_{sid} + len_{sid}',
                    f'acc = acc + n_{sid} + len_{sid};',
                    indent,
                )
                emitted_any = True

        if not emitted_any:
            self.emit("acc = acc + 1", "acc = acc + 1;", indent)

    def build_program(self):
        self.upp.append(
            "@extern(\"libc.so.6\")\n"
            "@extern(\"libm.so.6\")\n\n"
            "g_counter: int = 7\n\n"
            "enum Mode {\n    Fast,\n    Safe,\n    Turbo\n}\n\n"
            "struct State {\n    x: int\n    y: int\n}\n\n"
            "class Base {\n"
            "    pub val: int\n"
            "    pub func bump(d: int) -> int {\n"
            "        self.val = self.val + d\n"
            "        return self.val\n"
            "    }\n"
            "}\n\n"
            "class Counter extends Base {\n"
            "    pub extra: int\n"
            "    pub func bump(d: int) -> int {\n"
            "        self.val = self.val + d + self.extra\n"
            "        return self.val\n"
            "    }\n"
            "}\n\n"
            "func id_val[T](x: T) -> T {\n    return x\n}\n\n"
            "func sum9(a1: int, a2: int, a3: int, a4: int, a5: int, a6: int, a7: int, a8: int, a9: int) -> int {\n"
            "    return (a1 - a2) + (a3 ^ a4) + (a5 - a6) + (a7 + a8 - a9)\n"
            "}\n\n"
            "func add_default(a: int, b: int = 3) -> int { return a + b }\n"
            "func cube(x: int) -> int { return x ** 3 }\n\n"
            "func mut_ref(r: int&, delta: int) {\n    r = r + delta\n}\n\n"
            "func pick_ref(xs: list[int], idx: int) -> int& {\n    return xs[idx]\n}\n\n"
            "func defer_helper(x: int) -> int {\n"
            "    res := x * 2\n"
            "    defer g_counter = g_counter + 9\n"
            "    if (x % 3) == 0 { return res + 1 }\n"
            "    return res - 2\n"
            "}\n\n"
            "func fib_rec(n: int) -> int {\n"
            "    if n <= 1 { return n }\n"
            "    return fib_rec(n - 1) + fib_rec(n - 2)\n"
            "}\n\n"
            "async func async_helper(x: int) -> int {\n"
            "    return x * 5 + 3\n"
            "}\n\n"
            "async func run_async_step(x: int) -> int {\n"
            "    v := await async_helper(x)\n"
            "    return v + 1\n"
            "}\n\n"
            "func checked_step(k: int) -> int {\n"
            "    if (k % 5) == 2 {\n"
            "        err(\"step_err\", code=5)\n"
            "        return 0\n"
            "    }\n"
            "    return k * 4 + 1\n"
            "}\n\n"
            "func may_throw(k: int) -> int {\n"
            "    i := 0\n"
            "    while i < 5 {\n"
            "        i = i + 1\n"
            "        if (k % 7) == 3 and i == 3 {\n"
            "            throw \"boom\"\n"
            "        }\n"
            "    }\n"
            "    return k * 3 + i\n"
            "}\n\n"
        )
        self.cpp.append(
            "int64_t g_counter = 7;\n\n"
            "enum class Mode { Fast, Safe, Turbo };\n\n"
            "struct State { int64_t x; int64_t y; };\n\n"
            "struct Base {\n"
            "    int64_t val;\n"
            "    Base(int64_t v = 0) : val(v) {}\n"
            "    virtual int64_t bump(int64_t d) { val += d; return val; }\n"
            "    virtual ~Base() = default;\n"
            "};\n\n"
            "struct Counter : Base {\n"
            "    int64_t extra;\n"
            "    Counter(int64_t v, int64_t e) : Base(v), extra(e) {}\n"
            "    int64_t bump(int64_t d) override { val += d + extra; return val; }\n"
            "};\n\n"
            "template<typename T> T id_val(T x) { return x; }\n\n"
            "int64_t sum9(int64_t a1, int64_t a2, int64_t a3, int64_t a4, int64_t a5, int64_t a6, int64_t a7, int64_t a8, int64_t a9) {\n"
            "    return (a1 - a2) + (a3 ^ a4) + (a5 - a6) + (a7 + a8 - a9);\n"
            "}\n\n"
            "int64_t add_default(int64_t a, int64_t b = 3) { return a + b; }\n"
            "int64_t cube(int64_t x) { return x * x * x; }\n\n"
            "void mut_ref(int64_t& r, int64_t delta) { r = r + delta; }\n"
            "int64_t& pick_ref(std::vector<int64_t>& xs, int64_t idx) { return xs[idx]; }\n\n"
            "int64_t defer_helper(int64_t x) {\n"
            "    int64_t res = x * 2;\n"
            "    if ((x % 3) == 0) { int64_t result = res + 1; g_counter += 9; return result; }\n"
            "    int64_t result = res - 2; g_counter += 9; return result;\n"
            "}\n\n"
            "int64_t fib_rec(int64_t n) {\n"
            "    if (n <= 1) return n;\n"
            "    return fib_rec(n - 1) + fib_rec(n - 2);\n"
            "}\n\n"
            "int64_t async_helper(int64_t x) {\n"
            "    return x * 5 + 3;\n"
            "}\n\n"
            "int64_t run_async_step(int64_t x) {\n"
            "    int64_t v = async_helper(x);\n"
            "    return v + 1;\n"
            "}\n\n"
            "int64_t checked_step(int64_t k, bool& failed) {\n"
            "    if ((k % 5) == 2) { failed = true; return 0; }\n"
            "    return k * 4 + 1;\n"
            "}\n\n"
            "int64_t may_throw(int64_t k) {\n"
            "    int64_t i = 0;\n"
            "    while (i < 5) {\n"
            "        i++;\n"
            "        if ((k % 7) == 3 && i == 3) throw 1;\n"
            "    }\n"
            "    return k * 3 + i;\n"
            "}\n\n"
        )

        num_funcs = 3
        for fn_idx in range(num_funcs):
            self.upp.append(
                f"func f_{fn_idx}(a: int, b: int, arr: list[int], st: State, obj: Counter, mp: map[string, int], mode: Mode) -> int {{\n"
            )
            self.cpp.append(
                f"int64_t f_{fn_idx}(int64_t a, int64_t b, std::vector<int64_t>& arr, State& st, Counter& obj, int64_t* mp, Mode mode) {{\n"
            )

            i64_vars = ["a", "b", "acc", "v1", "v2"]
            u32_vars = ["u1", "u2"]
            f64_vars = ["f1", "f2"]

            self.emit("acc := a + b", "int64_t acc = a + b;", 1)
            self.emit("v1 := a * 3 - 7", "int64_t v1 = a * 3 - 7;", 1)
            self.emit("v2 := b + 11", "int64_t v2 = b + 11;", 1)
            self.emit("u1 := u32(a * 17 + 5)", "uint32_t u1 = uint32_t(a * 17 + 5);", 1)
            self.emit("u2 := u32(b * 31 + 19)", "uint32_t u2 = uint32_t(b * 31 + 19);", 1)
            self.emit("f1 := float((a % 50)) + 1.5", "double f1 = double((a % 50)) + 1.5;", 1)
            self.emit("f2 := float((b % 50)) - 2.25", "double f2 = double((b % 50)) - 2.25;", 1)

            self.gen_block(i64_vars, u32_vars, f64_vars, [("arr", 6)], indent=1, in_loop=False, depth=0)

            self.emit("f_int := int(f1 + f2)", "int64_t f_int = int64_t(f1 + f2);", 1)
            self.emit(
                "return acc + v1 - v2 + int(u1) - int(u2) + f_int + st.x + st.y + obj.val + obj.extra + arr[0] + arr[5]",
                "return acc + v1 - v2 + int64_t(u1) - int64_t(u2) + f_int + st.x + st.y + obj.val + obj.extra + arr[0] + arr[5];",
                1,
            )
            self.upp.append("}\n\n")
            self.cpp.append("}\n\n")

        self.upp.append("func main() -> int {\n")
        self.cpp.append("int main() {\n")
        init_vals = [self.rng.randint(-20, 50) for _ in range(6)]
        self.emit(f"arr := {init_vals}", f"std::vector<int64_t> arr = {{{', '.join(map(str, init_vals))}}};", 1)
        self.emit("st := State(12, -9)", "State st{12, -9};", 1)
        self.emit("obj := Counter(5, 3)", "Counter obj{5, 3};", 1)
        self.emit('mp := {"k0": 1, "k1": 2, "k2": 3}', "int64_t mp[3] = {1, 2, 3};", 1)
        self.emit("total := 0", "int64_t total = 0;", 1)
        self.emit("coverage := 0", "int64_t coverage = 0;", 1)
        self.emit("step := 0", "int64_t step = 0;", 1)
        self.emit("while step < 20 {", "while (step < 20) {", 1)
        self.emit("coverage = coverage + add_default(a = step)", "coverage += add_default(step);", 2)
        self.emit("coverage = coverage + add_default(step, b = 2)", "coverage += add_default(step, 2);", 2)
        self.emit("coverage = coverage + cube(step % 5)", "coverage += cube(step % 5);", 2)
        self.emit("for i in 1..=3 { coverage = coverage + i }", "for (int64_t i = 1; i <= 3; ++i) { coverage += i; }", 2)
        self.emit(
            "foreach item in arr { coverage = coverage + (item % 3) }",
            "for (int64_t item : arr) { coverage += item % 3; }",
            2,
        )
        self.emit(
            "if not ((step % 2) == 0) and true or false { coverage = coverage + 1 }",
            "if (!((step % 2) == 0) && true || false) { coverage += 1; }",
            2,
        )
        self.emit("mode := Mode.Fast", "Mode mode = Mode::Fast;", 2)
        self.emit(
            "if (step % 3) == 1 { mode = Mode.Safe } elif (step % 3) == 2 { mode = Mode.Turbo }",
            "if ((step % 3) == 1) mode = Mode::Safe; else if ((step % 3) == 2) mode = Mode::Turbo;",
            2,
        )
        for fn_idx in range(num_funcs):
            self.emit(
                f"total = total + f_{fn_idx}(step, total % 97, arr, st, obj, mp, mode)",
                f"total += f_{fn_idx}(step, total % 97, arr, st, obj, mp, mode);",
                2,
            )
        self.emit("total = total + defer_helper(step)", "total += defer_helper(step);", 2)
        self.emit("failure: error | null = null", "bool failed = false;", 2)
        self.emit("cv := checked_step(step) ?>>> failure", "int64_t cv = checked_step(step, failed);", 2)
        self.emit("if failure != null { total = total - failure.code } else { total = total + cv }", "if (failed) { total -= 5; } else { total += cv; }", 2)
        self.emit("try {", "try {", 2)
        self.emit("total = total + may_throw(step)", "total += may_throw(step);", 3)
        self.emit("} catch {", "} catch (int) {", 2)
        self.emit("total = total - 17", "total -= 17;", 3)
        self.emit("}", "}", 2)
        self.emit("step = step + 1", "step++;", 2)
        self.emit("}", "}", 1)
        self.emit("total = total + coverage", "total += coverage;", 1)
        self.emit("total = total + g_counter", "total += g_counter;", 1)
        self.emit("println(total)", 'std::printf("%lld\\n", (long long)total);', 1)
        self.emit("return 0", "return 0;", 1)
        self.upp.append("}\n")
        self.cpp.append("}\n")
        return "".join(self.upp), "".join(self.cpp)

def run_cmd(cmd, timeout):
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
        return res.returncode, res.stdout.strip(), res.stderr.strip()
    except subprocess.TimeoutExpired as exc:
        stdout = exc.stdout or ""
        stderr = exc.stderr or ""
        if isinstance(stdout, bytes):
            stdout = stdout.decode(errors="replace")
        if isinstance(stderr, bytes):
            stderr = stderr.decode(errors="replace")
        return -999, stdout.strip(), f"TIMEOUT\n{stderr}".strip()


def run_single_test(args):
    idx, seed_base, compiler, cxx, optimization, isa, timeout = args
    seed = seed_base + idx
    with tempfile.TemporaryDirectory(prefix="ulang-fuzz-") as tmp_dir:
        upp_path = os.path.join(tmp_dir, "case.upp")
        cpp_path = os.path.join(tmp_dir, "reference.cpp")
        bin_c = os.path.join(tmp_dir, "case_cpp")

        gen = DualGen(random.Random(seed))
        upp_src, cpp_src = gen.build_program()
        with open(upp_path, "w", encoding="utf-8") as f:
            f.write(upp_src)
        with open(cpp_path, "w", encoding="utf-8") as f:
            f.write(cpp_src)

        build_c = cxx + ["-O2", "-fwrapv", "-o", bin_c, cpp_path]
        rc_c, out_c, err_c = run_cmd(build_c, timeout)
        if rc_c != 0:
            return (
                "REFERENCE_COMPILE_FAIL",
                idx,
                seed,
                {"command": build_c, "returncode": rc_c, "stdout": out_c, "stderr": err_c},
                upp_src,
                cpp_src,
            )

        rc_run_c, output_c, err_run_c = run_cmd([bin_c], timeout)
        optimizations = ("high", "max") if optimization == "both" else (optimization,)
        for level in optimizations:
            bin_u = os.path.join(tmp_dir, f"case_ulang_{level}")
            build_u = [compiler, "build", "--target", "linux/amd64"]
            if level == "high":
                build_u.append("-OH")
            elif level == "max":
                build_u.append("-OM")
            if isa:
                build_u.extend(["-e", isa])
            build_u.extend(["-o", bin_u, upp_path])
            rc_u, out_u, err_u = run_cmd(build_u, timeout)
            if rc_u != 0:
                return (
                    "ULANG_COMPILE_FAIL",
                    idx,
                    seed,
                    {
                        "optimization": level,
                        "command": build_u,
                        "returncode": rc_u,
                        "stdout": out_u,
                        "stderr": err_u,
                    },
                    upp_src,
                    cpp_src,
                )

            rc_run_u, output_u, err_run_u = run_cmd([bin_u], timeout)
            if rc_run_u != rc_run_c or output_u != output_c:
                level_label = {
                    "none": "default",
                    "high": "-OH",
                    "max": "-OM",
                }[level]
                return (
                    "MISMATCH",
                    idx,
                    seed,
                    {
                        f"ulang {level_label}": {
                            "returncode": rc_run_u,
                            "stdout": output_u,
                            "stderr": err_run_u,
                        },
                        "reference": {
                            "returncode": rc_run_c,
                            "stdout": output_c,
                            "stderr": err_run_c,
                        },
                    },
                    upp_src,
                    cpp_src,
                )

        return ("OK", idx, seed, {}, "", "")


def parse_args(argv=None):
    parser = argparse.ArgumentParser(
        description="Run deterministic ULang++ vs C++ differential fuzz tests."
    )
    parser.add_argument("--tests", type=int, default=NUM_TESTS, help="number of generated cases")
    parser.add_argument("--seed", type=int, default=SEED_BASE, help="seed for the first case")
    parser.add_argument("--workers", type=int, default=WORKERS, help="parallel worker processes")
    parser.add_argument("--timeout", type=float, default=DEFAULT_TIMEOUT, help="timeout per command")
    parser.add_argument(
        "--compiler",
        default=os.environ.get("ULANG_COMPILER"),
        help="compiler executable (default: repository build, then PATH)",
    )
    parser.add_argument(
        "--cxx",
        default=os.environ.get("CXX", "g++"),
        help="C++ compiler command (default: CXX environment variable or g++)",
    )
    parser.add_argument(
        "--optimization",
        choices=("none", "high", "max", "both"),
        default="both",
        help="ULang++ optimization level; both checks the same case with -OH and -OM (default)",
    )
    parser.add_argument(
        "--isa",
        choices=("sse2", "sse3", "sse4", "sse4.1", "sse4.2", "avx2", "avx512"),
        help="optional target ISA extension; generated binaries require host support",
    )
    parser.add_argument(
        "--failure-dir",
        default="/tmp",
        help="directory for failing .upp/.cpp reproducers (default: /tmp)",
    )
    args = parser.parse_args(argv)
    if args.tests < 1:
        parser.error("--tests must be at least 1")
    if args.workers < 1:
        parser.error("--workers must be at least 1")
    if args.timeout <= 0:
        parser.error("--timeout must be greater than 0")

    repo_root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    compiler = args.compiler
    if compiler is None:
        local_compiler = os.path.join(repo_root, "compiler", "build", "ulang++")
        compiler = local_compiler if os.path.isfile(local_compiler) else "ulang++"
    compiler = shutil.which(compiler) or (
        os.path.abspath(compiler) if os.path.isfile(compiler) else None
    )
    if compiler is None:
        parser.error("could not find ulang++; build it or pass --compiler")

    cxx = shlex.split(args.cxx)
    if not cxx:
        parser.error("--cxx must name a C++ compiler")
    resolved_cxx = shutil.which(cxx[0])
    if resolved_cxx is None:
        parser.error(f"could not find C++ compiler: {cxx[0]}")
    cxx[0] = resolved_cxx
    args.compiler = compiler
    args.cxx = cxx
    return args


def run_frontend_probe(compiler, failure_dir, timeout):
    with tempfile.TemporaryDirectory(prefix="ulang-fuzz-frontend-") as tmp_dir:
        probe_path = os.path.join(tmp_dir, "frontend_probe.upp")
        with open(probe_path, "w", encoding="utf-8") as f:
            f.write(FRONTEND_PROBE)

        for command in ("parse", "check"):
            cmd = [compiler, command, probe_path]
            rc, stdout, stderr = run_cmd(cmd, timeout)
            if rc != 0:
                failure_path = os.path.join(
                    failure_dir, f"fuzz_frontend_fail_{os.getpid()}.upp"
                )
                with open(failure_path, "x", encoding="utf-8") as f:
                    f.write(FRONTEND_PROBE)
                print(f"Frontend {command} probe failed (rc={rc}):")
                if stdout:
                    print(stdout)
                if stderr:
                    print(stderr)
                print(f"Probe source: {failure_path}")
                return False
    return True


def main(argv=None):
    args = parse_args(argv)
    os.makedirs(args.failure_dir, exist_ok=True)
    if not run_frontend_probe(args.compiler, args.failure_dir, args.timeout):
        return 1

    t0 = time.perf_counter()
    completed = 0
    next_idx = 0
    pending = {}
    max_pending = args.workers * 2
    failure = None
    progress_step = 15
    worker_args = lambda idx: (
        idx,
        args.seed,
        args.compiler,
        args.cxx,
        args.optimization,
        args.isa,
        args.timeout,
    )

    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        while next_idx < args.tests and len(pending) < max_pending:
            future = pool.submit(run_single_test, worker_args(next_idx))
            pending[future] = next_idx
            next_idx += 1

        while pending:
            done, _ = wait(pending, return_when=FIRST_COMPLETED)
            for future in done:
                pending.pop(future)
                result = future.result()
                status, idx, seed, details, upp_src, cpp_src = result
                completed += 1

                if status != "OK":
                    failure = result
                    break

                if completed % progress_step == 0 or completed == args.tests:
                    elapsed = time.perf_counter() - t0
                    rate = completed / elapsed if elapsed > 0 else 0
                    print(
                        f"\rPassed {completed}/{args.tests} tests "
                        f"({rate:.1f} tests/sec, latest seed={seed})...",
                        end="",
                        flush=True,
                    )

                if next_idx < args.tests:
                    future = pool.submit(run_single_test, worker_args(next_idx))
                    pending[future] = next_idx
                    next_idx += 1

            if failure is not None:
                for future in pending:
                    future.cancel()
                break

    elapsed = time.perf_counter() - t0
    if failure is not None:
        status, idx, seed, details, upp_src, cpp_src = failure
        upp_fail = os.path.join(args.failure_dir, f"fuzz_fail_{idx}_{seed}.upp")
        cpp_fail = os.path.join(args.failure_dir, f"fuzz_fail_{idx}_{seed}.cpp")
        with open(upp_fail, "w", encoding="utf-8") as f:
            f.write(upp_src)
        with open(cpp_fail, "w", encoding="utf-8") as f:
            f.write(cpp_src)

        print(f"\n[{status} #{idx} seed={seed}]")
        if status == "MISMATCH":
            for label, result in details.items():
                print(
                    f"  {label}: rc={result['returncode']}, "
                    f"stdout={result['stdout']!r}, stderr={result['stderr']!r}"
                )
        else:
            command = " ".join(shlex.quote(part) for part in details["command"])
            print(f"  command: {command}")
            print(f"  return code: {details['returncode']}")
            if details["stdout"]:
                print(f"  stdout:\n{details['stdout']}")
            if details["stderr"]:
                print(f"  stderr:\n{details['stderr']}")
        print(f"  Reproducers: {upp_fail} and {cpp_fail}")
        return 1

    print(
        f"\nALL {args.tests} DIFFERENTIAL TESTS PASSED "
        f"across {args.workers} workers in {elapsed:.2f}s."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
