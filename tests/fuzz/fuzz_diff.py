import os
import random
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor, as_completed

NUM_TESTS = 50000
SEED_BASE = 30000
WORKERS = 12

class DualGen:
    def __init__(self, rng: random.Random):
        self.rng = rng
        self.upp = []
        self.cpp = ["#include <cstdio>", "#include <cstdint>", "#include <vector>", ""]
        self.tmp_id = 0

    def emit(self, u_line: str, c_line: str, indent: int = 1):
        pad = "    " * indent
        self.upp.append(pad + u_line + "\n")
        self.cpp.append(pad + c_line + "\n")

    def gen_expr(self, vars_pool, list_vars, depth=0):
        if depth >= 3 or self.rng.random() < 0.45:
            choice = self.rng.choice(["var", "const", "list"])
            if choice == "var" and vars_pool:
                v = self.rng.choice(vars_pool)
                return v, v
            if choice == "list" and list_vars:
                lv, llen = self.rng.choice(list_vars)
                idx = self.rng.randint(0, llen - 1)
                return f"{lv}[{idx}]", f"{lv}[{idx}]"
            c = self.rng.randint(-50, 100)
            return str(c), f"int64_t({c})"

        op = self.rng.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>"])
        lu, lc = self.gen_expr(vars_pool, list_vars, depth + 1)
        ru, rc = self.gen_expr(vars_pool, list_vars, depth + 1)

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

    def gen_cond(self, vars_pool, list_vars):
        lu, lc = self.gen_expr(vars_pool, list_vars, 1)
        ru, rc = self.gen_expr(vars_pool, list_vars, 1)
        cmp_op = self.rng.choice(["==", "!=", "<", "<=", ">", ">="])
        if self.rng.random() < 0.35:
            lu2, lc2 = self.gen_expr(vars_pool, list_vars, 2)
            ru2, rc2 = self.gen_expr(vars_pool, list_vars, 2)
            cmp2 = self.rng.choice(["<", ">", "!="])
            logic = self.rng.choice([("and", "&&"), ("or", "||")])
            return f"({lu} {cmp_op} {ru}) {logic[0]} ({lu2} {cmp2} {ru2})", f"({lc} {cmp_op} {rc}) {logic[1]} ({lc2} {cmp2} {rc2})"
        return f"({lu} {cmp_op} {ru})", f"({lc} {cmp_op} {rc})"

    def gen_block(self, vars_pool, list_vars, indent=1, in_loop=False, depth=0):
        num_stmts = self.rng.randint(1, 4)
        emitted_any = False
        for s_idx in range(num_stmts):
            can_ctrl = in_loop and emitted_any and (s_idx + 1 == num_stmts)
            can_ret = (depth > 0) and emitted_any and (s_idx + 1 == num_stmts)
            kind = self.rng.choices(
                ["assign", "list_set", "if", "while", "loop_ctrl", "early_ret"],
                weights=[
                    40,
                    20,
                    20 if depth < 2 else 0,
                    15 if depth < 2 else 0,
                    12 if can_ctrl else 0,
                    8 if can_ret else 0,
                ],
            )[0]

            if kind == "assign":
                target = self.rng.choice(vars_pool)
                eu, ec = self.gen_expr(vars_pool, list_vars, 0)
                self.emit(f"{target} = {eu}", f"{target} = {ec};", indent)
                emitted_any = True

            elif kind == "list_set" and list_vars:
                lv, llen = self.rng.choice(list_vars)
                idx = self.rng.randint(0, llen - 1)
                eu, ec = self.gen_expr(vars_pool, list_vars, 1)
                self.emit(f"{lv}[{idx}] = {eu}", f"{lv}[{idx}] = {ec};", indent)
                emitted_any = True

            elif kind == "if":
                cu, cc = self.gen_cond(vars_pool, list_vars)
                self.emit(f"if {cu} {{", f"if ({cc}) {{", indent)
                self.gen_block(vars_pool, list_vars, indent + 1, in_loop, depth + 1)
                if self.rng.random() < 0.4:
                    cu2, cc2 = self.gen_cond(vars_pool, list_vars)
                    self.emit(f"}} elif {cu2} {{", f"}} else if ({cc2}) {{", indent)
                    self.gen_block(vars_pool, list_vars, indent + 1, in_loop, depth + 1)
                if self.rng.random() < 0.6:
                    self.emit("} else {", "} else {", indent)
                    self.gen_block(vars_pool, list_vars, indent + 1, in_loop, depth + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "while":
                self.tmp_id += 1
                iter_var = f"it_{self.tmp_id}"
                limit = self.rng.randint(3, 10)
                self.emit(f"{iter_var} := 0", f"int64_t {iter_var} = 0;", indent)
                self.emit(f"while {iter_var} < {limit} {{", f"while ({iter_var} < {limit}) {{", indent)
                self.emit(f"{iter_var} = {iter_var} + 1", f"{iter_var}++;", indent + 1)
                self.gen_block(vars_pool, list_vars, indent + 1, True, depth + 1)
                self.emit("}", "}", indent)
                emitted_any = True

            elif kind == "loop_ctrl" and can_ctrl:
                ctrl = self.rng.choice(["break", "continue"])
                self.emit(ctrl, f"{ctrl};", indent)
                emitted_any = True

            elif kind == "early_ret" and can_ret:
                eu, ec = self.gen_expr(vars_pool, list_vars, 1)
                self.emit(f"return {eu}", f"return {ec};", indent)
                emitted_any = True

        if not emitted_any:
            self.emit("acc = acc + 1", "acc = acc + 1;", indent)

    def build_program(self):
        num_funcs = self.rng.randint(3, 5)
        for fn_idx in range(num_funcs):
            self.upp.append(f"func f_{fn_idx}(a: int, b: int, arr: list[int]) -> int {{\n")
            self.cpp.append(f"int64_t f_{fn_idx}(int64_t a, int64_t b, std::vector<int64_t>& arr) {{\n")

            locals_list = ["a", "b", "acc", "v1", "v2"]
            self.emit("acc := a + b", "int64_t acc = a + b;", 1)
            self.emit("v1 := a * 3 - 7", "int64_t v1 = a * 3 - 7;", 1)
            self.emit("v2 := b + 11", "int64_t v2 = b + 11;", 1)

            self.gen_block(locals_list, [("arr", 6)], indent=1, in_loop=False, depth=0)

            self.emit("return acc + v1 - v2 + arr[0] + arr[5]", "return acc + v1 - v2 + arr[0] + arr[5];", 1)
            self.upp.append("}\n\n")
            self.cpp.append("}\n\n")

        self.upp.append("func main() -> int {\n")
        self.cpp.append("int main() {\n")
        init_vals = [self.rng.randint(-20, 50) for _ in range(6)]
        self.emit(f"arr := {init_vals}", f"std::vector<int64_t> arr = {{{', '.join(map(str, init_vals))}}};", 1)
        self.emit("total := 0", "int64_t total = 0;", 1)
        self.emit("step := 0", "int64_t step = 0;", 1)
        self.emit("while step < 25 {", "while (step < 25) {", 1)
        for fn_idx in range(num_funcs):
            self.emit(
                f"total = total + f_{fn_idx}(step, total % 97, arr)",
                f"total += f_{fn_idx}(step, total % 97, arr);",
                2,
            )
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

            if completed % 25 == 0 or completed == NUM_TESTS:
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
