# ULang++ Optimizer Documentation

The optimizer lives in `compiler/src/ir/ir.cpp` and runs on the IR after lowering, before code generation. It is controlled by `-OH`/`--opt-high`, `-OM`/`--opt-max`, `-e <isa>` and `--dump-ir` (see `docs/cli_EN.md`). `ulang++ ir <file>` shows optimized IR; `ulang++ ir --no-opt <file>` skips optimization.

## Optimization Levels

`OptLevel` has three values:

| Level | CLI | What runs |
|---|---|---|
| `Default` | none | Function-level cleanup, constant folding, algebraic identities, strength reduction, DCE, copy propagation, branch/CFG simplification, local CSE, LICM, TCO, small-function inlining (Default limits), block merging, register compaction. With `-e`, High-threshold inlining and SIMD vectorization are also enabled. |
| `High` | `-OH` / `--opt-high` | Everything in Default plus constant-loop full unrolling, 4x large scalar-loop unrolling, larger inlining limits, and SIMD vectorization when an ISA extension is enabled (or at Max). |
| `Max` | `-OM` / `--opt-max` | Everything in High plus maximum inlining limits, small self-recursive function inlining/unrolling, and SIMD vectorization. |

SIMD vectorization is gated by `level >= Max || cpuIsa != 0`; using any `-e` extension enables it even at Default. `-e` accepts `sse2`, `sse3`, `sse4`/`sse4.1`, `sse4.2`, `avx2`, `avx512`, and enabling an extension sets all lower ISA bits. `-OM` without `-e` enables the vectorization pass but the x64 backend only emits SIMD when an ISA is usable/requested; for guaranteed SIMD code, pass `-e`.

`optimize()` flow:
1. `optimizeFunction()` over every function.
2. If `level < High` and SIMD is requested, run High-threshold small-function inlining first.
3. At `>= High`: `unrollConstantLoops`, `unrollLargeScalarLoops`, `optimizeFunction`, then `inlineSmallFunctions(level)`.
4. If SIMD is requested: `vectorizeReductionLoops`, `vectorizeInductionLoopsInFunc`, then a final `optimizeFunction`.

## Function-Level Passes (`optimizeFunction`, up to 4 rounds)

### 1. Constant Folding
Folds constant integer/scalar expressions at compile time (non-float operands are folded; float folding is intentionally skipped). Example: `100 + 200 + 300` → `600`.

### 2. Algebraic Identities
- `x + 0` → `x`, `x - 0` → `x`, `x - x` → `0`
- `x * 0` → `0`, `x * 1` → `x`
- `x / 1` → `x`, `x % 1` → `0`
- `x == x` → `true`, `x != x` → `false`
- Bitwise identities on constants/zeros

### 3. Strength Reduction
Non-float integer multiplication by a positive power-of-two constant on the right operand is converted to a left shift (`x * 2^n` → `x << n`). This is limited to the non-float `Mul` form with `ConstInt` on `src2`.

### 4. SROA (Scalar Replacement of Aggregates)
`scalarReplaceAllocas` replaces non-escaping local struct/aggregate `alloca` slots with scalar virtual registers, enabling subsequent folding and register allocation.

### 5. Copy Propagation
Propagates single-definition copies (up to 8 hops, same type) through operands, arguments, and stores where legal.

### 6. Dead Code Elimination (DCE)
Removes unused pure computations. Operations with possible side effects (including integer division/modulo and memory/control effects) are not treated as removable. Unreachable blocks are deleted first.

### 7. Branch and CFG Simplification
- Folds constant branch conditions and removes unreachable blocks.
- Jump forwarding / block threading.
- Block merging.
- Removes no-op loop-unroll placeholders.

### 8. Local CSE (Common Subexpression Elimination)
Per-basic-block CSE for non-float `Add`, `Sub`, `Mul`, `BitAnd`, `BitOr`, `BitXor` keyed by `{op, src1, src2, type}`. This is local CSE, not a global value numbering (GVN) pass; there is no inter-block GVN.

### 9. LICM (Loop-Invariant Code Motion)
Hoists loop-invariant loads out of loops where safe.

### 10. Tail-Call Optimization (TCO)
- Direct self-recursive tail calls (same argument count, `Return` or jump-to-return tail position) are converted into a jump back to the function entry block with parameter temporaries updated.
- Disabled when the function contains `SlotAddr`, async operations, or is extern.
- Tail Recursion Modulo Addition: recognizes accumulator patterns (`return n + f(n-1)` style) for `I64`/`U32`/`U64`; disabled with `SlotAddr`, error-flag operations, or unsupported shapes.

### 11. Function Inlining and Self-Recursive Inlining
`inlineSmallFunctions(level)` clones small callees into call sites. Candidate limits (blocks / callee instructions / caller budget):

- Default: 4 / 35 / 320
- High: 10 / 85 / 640
- Max: 18 / 160 / 1200
- `@inline` / `@always_inline`: 32 blocks / 400 instructions
- `@hot`: doubles the budget
- Excluded: entry function, extern functions, async, `@noinline`, `@cold`, self-recursive functions (handled separately), `SlotAddr`, CPU ISR/syscall stubs, async spawn stubs.

At `Max`, small non-recursive-as-candidate self-recursive functions (non-entry, not extern/async/noinline/cold, at most 5 blocks and 28 instructions) are unrolled/inlined once into themselves to remove recursion overhead.

`@noinline`, `@cold`, `@inline`, and `@hot` are read from compiler attributes (`compiler/src/attr/attr.cpp`).

### 12. Register Compaction
Compacts virtual register numbering after rewrites.

## Loop Unrolling (High / Max)

### Constant-Trip-Loop Full Unrolling (`unrollConstantLoops`)
Requires:
- loop header with optional-condition blocks (at least 3 blocks total)
- header `Branch` fed by I64 `Lt`/`Le`
- single-definition `ConstInt` trip limit
- trip count 1..16
- loop index initialized to 0 and incremented by 1
- single-block body, or 2-block body with a bounds/panic check (`SetErr` or a call whose name contains `panic`)
- body at most 48 instructions and free of `Call`, `CallPtr`, `Branch`, `Jmp`, `Ret`, `SetErr`

The body is fully unrolled into the preheader.

### 4x Large Scalar Loop Unrolling (`unrollLargeScalarLoops`)
For larger single-block scalar loops, builds a 4x unrolled loop before the original header (the header remains as the 0..3 tail loop). Requirements include:
- single-definition I64 `Lt`/`Le` limit not a small constant (<=16)
- single body block at most 32 instructions
- no `Call`, `CallPtr`, `Branch`, `Jmp`, `Ret`, `SetErr`, `Alloc`, `Load`, `Store`, or `SlotAddr`
- index incremented by 1

## SIMD Vectorization

Enabled when `-e` sets an ISA or at `-OM`. Requires target x86-64 codegen; ARM64 and x86-32 codegens do not implement the SIMD IR ops.

### Reduction / Map / Dot Loops (`vectorizeReductionLoops`)
Recognizes bounds-checked loops (`idx >= 0 && idx < len`, with `len` loaded from offset 8 of the list header, index starts at 0) and emits:
- `SimdVecReduce` — integer sum (`Add i64`), integer `BitXor`, or `f64 Add` reduction
- `SimdVecDotF64` — `f64` dot-product reduction
- `SimdVecMap` — elementwise `Add/Sub` i64, `BitXor` i64, `Add/Sub/Mul` f64
- `SimdVecMapScalar` — elementwise operation with a scalar operand
- Runtime bounds guards/panic paths are emitted around the vectorized loop.

### Induction-Loop Reduction (`vectorizeInductionLoopsInFunc` → `SimdIndReduce`)
Serializes a self-accumulating integer `Add`/`BitXor` loop body into an RPN expression over loop index, constants, and variables (`I`, `C`, `V`, operators `+ - * ^ & | < >`) and emits `SimdIndReduce`. The x64 backend supports this op across SSE2/SSE3/SSE4.x/AVX2/AVX-512 paths.

### Codegen Notes
- x64 emits a CPUID/XGETBV guard when a non-zero ISA mask is required; the startup guard reports the specific missing extension name.
- `SimdVecMinMax` exists in the x64 backend but no optimizer pass currently emits it.
- Known caveats in the current x64 SIMD implementation: the SSE2 branch precedes SSE3/SSE4 branches in `SimdVecReduce`, and some AVX2/induction shift paths are limited; verify generated code for critical kernels.

## Attributes Affecting Optimization

- `@inline`/`@always_inline` — raise inlining budget; `@noinline` — exclude from inlining.
- `@hot` — doubles inlining budget; `@cold` — excludes from inlining and marks cold.
- `@packed`/`@align` — affect struct layout (not optimization passes directly); function `@align` pads the x64 function entry with NOPs to max(align, 16).
- `@deprecated` — typechecker warning at call sites.
- `@section`/`@link_name` — stored metadata; not consumed by all codegen/linker paths yet.

## Verification

- Unit/golden tests: `make -C compiler test` (or the platform build script).
- Regression tests: `bash scripts/test_regression.sh`.
- Use `ulang++ build --dump-ir --time-passes ...` to inspect optimized IR and per-pass timings.
- `ulang++ ir --no-opt file.upp` versus `ulang++ ir file.upp` shows the optimizer effect directly.

## Historical Note

Older versions of this document mentioned GVN, PGO, escape analysis, a loop-unrolling framework, and "inlining detection only". Those features are not present in the current code: CSE is local per block, loop unrolling and function inlining are implemented, SROA/TCO/self-recursive inlining/SIMD vectorization are implemented, and PGO/escape analysis are not.
