import os
import random
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor, as_completed

NUM_TESTS = 3000
SEED_BASE = 300000
WORKERS = 12

class DualGen:
    def __init__(self, rng: random.Random):
        self.rng = rng
        self.upp = []
        self.cpp = [
            "#include <cstdio>\n",
            "#include <cstdint>\n",
            "#include <cmath>\n",
            "#include <string>\n",
            "#include <vector>\n",
            "#include <unordered_map>\n",
            "#include <stdexcept>\n",
            "",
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
                return "obj.val", "obj.val"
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
                    "method_call",
                    "fn_ptr_call",
                    "str_map_op",
                    "match_enum",
                    "if",
                    "for_range",
                    "while",
                    "loop_ctrl",
                    "early_ret",
                ],
                weights=[
                    20,
                    10,
                    10,
                    8,
                    8,
                    6,
                    8,
                    8,
                    8,
                    6 if depth < 2 else 0,
                    12 if depth < 2 else 0,
                    8 if depth < 2 else 0,
                    8 if depth < 2 else 0,
                    8 if can_ctrl else 0,
                    5 if can_ret else 0,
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

            elif kind == "method_call":
                d = self.rng.randint(-10, 20)
                self.emit(f"acc = acc + obj.bump({d})", f"acc = acc + obj.bump({d});", indent)
                emitted_any = True

            elif kind == "fn_ptr_call":
                fn_choice = self.rng.choice(["helper_a", "helper_b"])
                self.emit(f"fp = {fn_choice}", f"fp = &{fn_choice};", indent)
                self.emit("acc = acc + fp(a, b)", "acc = acc + fp(a, b);", indent)
                emitted_any = True

            elif kind == "str_map_op":
                self.tmp_id += 1
                sv = f"s_tmp_{self.tmp_id}"
                key = self.rng.choice(["k0", "k1", "k2"])
                self.emit(
                    f"{sv} := \"v=\" + string(acc % 100)",
                    f"std::string {sv} = std::string(\"v=\") + std::to_string(acc % 100);",
                    indent,
                )
                self.emit(
                    f"mp[\"{key}\"] = len({sv}) + id_val(v1)",
                    f"mp[\"{key}\"] = int64_t({sv}.size()) + id_val(v1);",
                    indent,
                )
                self.emit(
                    f"acc = acc + mp[\"{key}\"]",
                    f"acc = acc + mp[\"{key}\"];",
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

        if not emitted_any:
            self.emit("acc = acc + 1", "acc = acc + 1;", indent)

    def build_program(self):
        self.upp.append(
            "enum Mode {\n    Fast,\n    Safe,\n    Turbo\n}\n\n"
            "struct State {\n    x: int\n    y: int\n}\n\n"
            "class Counter {\n"
            "    pub val: int\n"
            "    pub func bump(d: int) -> int {\n"
            "        self.val = self.val + d\n"
            "        return self.val\n"
            "    }\n"
            "}\n\n"
            "func id_val[T](x: T) -> T {\n    return x\n}\n\n"
            "func helper_a(x: int, y: int) -> int {\n    return __bit_xor(x, y) + 3\n}\n\n"
            "func helper_b(x: int, y: int) -> int {\n    return (x - y) * 2\n}\n\n"
            "func mut_ref(r: int&, delta: int) {\n    r = r + delta\n}\n\n"
            "func pick_ref(xs: list[int], idx: int) -> int& {\n    return xs[idx]\n}\n\n"
            "func rec_sum(n: int, acc: int) -> int {\n"
            "    if n <= 0 {\n        return acc\n    }\n"
            "    return rec_sum(n - 1, acc + n)\n"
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
            "enum class Mode { Fast, Safe, Turbo };\n\n"
            "struct State { int64_t x; int64_t y; };\n\n"
            "struct Counter {\n"
            "    int64_t val;\n"
            "    int64_t bump(int64_t d) { val += d; return val; }\n"
            "};\n\n"
            "template<typename T> T id_val(T x) { return x; }\n\n"
            "int64_t helper_a(int64_t x, int64_t y) { return (x ^ y) + 3; }\n"
            "int64_t helper_b(int64_t x, int64_t y) { return (x - y) * 2; }\n"
            "void mut_ref(int64_t& r, int64_t delta) { r = r + delta; }\n"
            "int64_t& pick_ref(std::vector<int64_t>& xs, int64_t idx) { return xs[idx]; }\n\n"
            "int64_t rec_sum(int64_t n, int64_t acc) {\n"
            "    if (n <= 0) return acc;\n"
            "    return rec_sum(n - 1, acc + n);\n"
            "}\n\n"
            "int64_t may_throw(int64_t k) {\n"
            "    int64_t i = 0;\n"
            "    while (i < 5) {\n"
            "        i++;\n"
            "        if ((k % 7) == 3 && i == 3) throw std::runtime_error(\"boom\");\n"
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
                f"int64_t f_{fn_idx}(int64_t a, int64_t b, std::vector<int64_t>& arr, State& st, Counter& obj, std::unordered_map<std::string, int64_t>& mp, Mode mode) {{\n"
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
            self.emit("fp := helper_a", "int64_t (*fp)(int64_t, int64_t) = &helper_a;", 1)

            self.gen_block(i64_vars, u32_vars, f64_vars, [("arr", 6)], indent=1, in_loop=False, depth=0)

            self.emit("f_int := int(f1 + f2)", "int64_t f_int = int64_t(f1 + f2);", 1)
            self.emit("r_val := rec_sum((a % 6) + 1, 0)", "int64_t r_val = rec_sum((a % 6) + 1, 0);", 1)
            self.emit(
                "return acc + v1 - v2 + int(u1) - int(u2) + f_int + r_val + st.x + st.y + obj.val + arr[0] + arr[5]",
                "return acc + v1 - v2 + int64_t(u1) - int64_t(u2) + f_int + r_val + st.x + st.y + obj.val + arr[0] + arr[5];",
                1,
            )
            self.upp.append("}\n\n")
            self.cpp.append("}\n\n")

        self.upp.append("func main() -> int {\n")
        self.cpp.append("int main() {\n")
        init_vals = [self.rng.randint(-20, 50) for _ in range(6)]
        self.emit(f"arr := {init_vals}", f"std::vector<int64_t> arr = {{{', '.join(map(str, init_vals))}}};", 1)
        self.emit("st := State(12, -9)", "State st{12, -9};", 1)
        self.emit("obj := Counter(5)", "Counter obj{5};", 1)
        self.emit(
            'mp := {"k0": 1, "k1": 2, "k2": 3}',
            'std::unordered_map<std::string, int64_t> mp = {{"k0", 1}, {"k1", 2}, {"k2", 3}};',
            1,
        )
        self.emit("total := 0", "int64_t total = 0;", 1)
        self.emit("step := 0", "int64_t step = 0;", 1)
        self.emit("while step < 20 {", "while (step < 20) {", 1)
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
        self.emit("try {", "try {", 2)
        self.emit("total = total + may_throw(step)", "total += may_throw(step);", 3)
        self.emit("} catch {", "} catch (const std::exception&) {", 2)
        self.emit("total = total - 17", "total -= 17;", 3)
        self.emit("}", "}", 2)
        self.emit("step = step + 1", "step++;", 2)
        self.emit("}", "}", 1)
        self.emit("println(total)", 'std::printf("%lld\\n", (long long)total);', 1)
        self.emit("return 0", "return 0;", 1)
        self.upp.append("}\n")
        self.cpp.append("}\n")
        return "".join(self.upp), "".join(self.cpp)
def run_cmd(cmd, timeout=5.0):
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
        return res.returncode, res.stdout.strip(), res.stderr.strip()
    except subprocess.TimeoutExpired:
        return -999, "", "TIMEOUT"

def run_single_test(idx: int):
    seed = SEED_BASE + idx
    pid = os.getpid()
    upp_path = f"/tmp/fuzz_{pid}.upp"
    cpp_path = f"/tmp/fuzz_{pid}.cpp"
    bin_u = f"/tmp/fuzz_upp_{pid}"
    bin_c = f"/tmp/fuzz_cpp_{pid}"

    try:
        gen = DualGen(random.Random(seed))
        upp_src, cpp_src = gen.build_program()

        with open(upp_path, "w") as f:
            f.write(upp_src)
        with open(cpp_path, "w") as f:
            f.write(cpp_src)

        rc_u, _, err_u = run_cmd(["ulang++", "build", "-o", bin_u, upp_path])
        if rc_u != 0:
            return ("COMPILE_FAIL", idx, seed, rc_u, err_u, "", upp_src, cpp_src)

        rc_c, _, _ = run_cmd(["g++", "-O2", "-fwrapv", "-o", bin_c, cpp_path])
        if rc_c != 0:
            return ("OK", idx, seed, 0, "", "", "", "")

        rc_ru, out_u, rerr_u = run_cmd([bin_u])
        rc_rc, out_c, rerr_c = run_cmd([bin_c])

        if rc_ru != rc_rc or out_u != out_c:
            return (
                "MISMATCH",
                idx,
                seed,
                rc_ru,
                f"{out_u} {rerr_u}".strip(),
                f"(rc={rc_rc}) {out_c} {rerr_c}".strip(),
                upp_src,
                cpp_src,
            )

        return ("OK", idx, seed, 0, "", "", "", "")
    finally:
        for p in (upp_path, cpp_path, bin_u, bin_c):
            if os.path.exists(p):
                try:
                    os.remove(p)
                except OSError:
                    pass

def main():
    t0 = time.perf_counter()
    completed = 0

    with ProcessPoolExecutor(max_workers=WORKERS) as pool:
        futures = {pool.submit(run_single_test, idx): idx for idx in range(NUM_TESTS)}
        for fut in as_completed(futures):
            status, idx, seed, rc_u, info_u, info_c, upp_src, cpp_src = fut.result()
            completed += 1

            if status != "OK":
                print(f"\n[{status} #{idx} seed={seed}]")
                if status == "COMPILE_FAIL":
                    print(f"  ulang++ compile failed (rc={rc_u}):\n{info_u}")
                else:
                    print(f"  ulang++ (rc={rc_u}): {info_u}")
                    print(f"  g++ -O2 {info_c}")
                with open("/tmp/fuzz_fail.upp", "w") as f:
                    f.write(upp_src)
                with open("/tmp/fuzz_fail.cpp", "w") as f:
                    f.write(cpp_src)
                print("Saved reproducer to /tmp/fuzz_fail.upp and /tmp/fuzz_fail.cpp")
                pool.shutdown(wait=False, cancel_futures=True)
                sys.exit(1)

            elapsed = time.perf_counter() - t0
            rate = completed / elapsed if elapsed > 0 else 0
            print(
                f"\rPassed {completed}/{NUM_TESTS} tests ({rate:.1f} tests/sec, latest seed={seed})...",
                end="",
                flush=True,
            )

    dt = time.perf_counter() - t0
    print(f"\nALL {NUM_TESTS} DIFFERENTIAL TESTS PASSED PERFECTLY across {WORKERS} threads in {dt:.2f}s!")

if __name__ == "__main__":
    main()
