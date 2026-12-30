# Architecture

[English](architecture_EN.md) | [Русский](architecture_RU.md)

ULang++ is a self-contained native AOT compiler written in C++17. It has no bytecode VM, interpreter, JIT, or Go implementation in the current tree. The source tree is organized around a single front end, a typed IR and optimizer, per-architecture code generators, and direct binary writers.

## Repository Layout

- `compiler/src/lexer` — tokenizer (keywords, literals, f-strings/raw/triple strings, comments, `#include`/`use` tokens, newlines/indentation tokens for diagnostics).
- `compiler/src/token` — token kinds and keyword tables.
- `compiler/src/ast` — AST node definitions and printing.
- `compiler/src/parser` — recursive-descent/Pratt parser producing AST and structured syntax diagnostics.
- `compiler/src/attr` — compiler attribute/decorator validation (`@inline`, `@noinline`, `@hot`, `@cold`, `@packed`, `@align`, `@section`, `@link_name`, `@deprecated`).
- `compiler/src/typecheck` — typechecker, builtin signatures (`builtins_table.cpp`), FFI synthesis.
- `compiler/src/dunder` — registry of compiler-provided dunder constants.
- `compiler/src/ir` — IR definitions, lowering from AST (`lower.cpp`), IR optimizer (`ir.cpp`), IR printer.
- `compiler/src/codegen/x64` — x86-64 machine code generator with Win64/SysV ABI, PIC strings, SIMD paths and runtime helpers.
- `compiler/src/codegen/x86` — 32-bit x86 code generator.
- `compiler/src/codegen/arm64` — ARM64/AArch64 code generator.
- `compiler/src/link` — direct container writers: PE32+ exe/DLL, PE ARM64, EFI x64/ARM64, ELF32, ELF64, ELF64 ARM64, ELF `.so`, freestanding/Multiboot ELF, raw binary.
- `compiler/src/mod` — module resolution (`std.*`, `sys.*`, `hw.*`, relative paths, DLL/SO modules, metadata).
- `compiler/src/pkg` — built-in package manager (`ulang.toml`, lockfile, cache, git/GitHub helpers).
- `compiler/src/diag` — diagnostic formatting with source locations.
- `compiler/src/cli` — command-line dispatch, build pipeline, `ulang_main()`/C API exports (`libulang`).
- `std/`, `sys/`, `hw/` — standard, OS, and hardware `.upp` modules.
- `compiler/tests`, `tests`, `examples`, `benchmarks`, `scripts` — unit/golden/regression tests and examples.

## Compilation Pipeline

```text
source .upp
  -> lexer/parser          tokens + AST (syntax diagnostics)
  -> module loader         resolve/load includes/use, .upp sources, .dll/.so, builtins
  -> typecheck             static types, scopes, builtin signatures, FFI synthesis
  -> IR lowering           AST -> ULang++ IR (lower.cpp)
  -> IR optimizer          constant folding, SROA, copy prop, DCE, CSE, LICM,
                           TCO, inlining, loop unrolling, SIMD vectorization
  -> codegen               x86-64 / x86-32 / ARM64 machine code and relocations
  -> direct linker/writer  PE32+, PE ARM64, EFI, ELF32/64, ELF64 ARM64,
                           .dll/.so, Out-of-band: `compiler/src/runtime` contains host/runtime helper headers used during native linking; they are not a separate execution tier.

## Front End

- **Lexer** produces tokens with line/column positions, decodes escapes, raw/triple strings, f-string tokens, numeric bases/suffixes, and `#include <...>` paths.
- **Parser** uses recursive descent for declarations/statements and Pratt-style precedence for expressions. Blocks require `{ ... }`; colon/indentation blocks are rejected. It supports decorators, `@extern` directives, `use`/`import`, generic parameter lists, classes/structs/enums/interfaces, `match` with `case`, exception statements, `defer`, `async`/`await`, and stream/pipe/timeout expressions.
- **Typechecker** is a static pass with no runtime effects. It checks declarations, scopes, argument counts/types, `const`, `constexpr`, nullable/union narrowing, generics via monomorphization, attributes (warnings for invalid targets/arguments and `@deprecated` use sites), dunder constants, and synthesizes unresolved calls under an active `@extern("lib")` directive. The builtin module signature table lives in `builtins_table.cpp` (46 module keys plus aliases).
- **Module resolver** searches `ULANG_LIB_PATH`, current directory, `.ulang_packages`, compiler-relative `std/`/install dirs, local app data/XDG/`~/.ulang/libs`, `ProgramData`, and `/usr/local`/`/var/lib` paths. `std.threading`/`std.multiprocessing` map to `sys.*`; other `sys.*`/`hw.*` keep their namespace. Shared-library modules can be loaded from `.dll`/`.so` with embedded metadata.

## IR and Optimizer

The IR is a typed, basic-block-based three-address representation. Lowering (`lower.cpp`) resolves functions, symbols, intrinsics (`std.cpu`/`std.mem`/`std.math`/`std.io`/`std.string`/etc.), destructors/`defer`, exceptions, async helpers, and FFI imports. The optimizer (`ir.cpp`) is covered in detail in `OPTIMIZATIONS.md`; main passes include constant folding, algebraic identities, strength reduction, SROA, copy propagation, DCE, CFG simplification, local CSE, LICM, direct TCO, function inlining, constant/4x loop unrolling, and SIMD vectorization (`SimdVecReduce`, `SimdVecDotF64`, `SimdVecMap`, `SimdVecMapScalar`, `SimdIndReduce`).

## Backends and Linkers

- **x86-64**: Windows PE (Win64 ABI) and Linux ELF (SysV ABI), shared libraries, EFI and freestanding/Multiboot targets. Includes bounds checks, runtime helpers (`int_to_str`, float formatting, string/list operations, async scheduler), PIC string handling, optional SIMD codegen with CPUID/XGETBV guards.
- **x86-32**: legacy 32-bit ELF writer for Linux.
- **ARM64**: PE ARM64, ELF64 ARM64, EFI ARM64 and freestanding ARM64 writers.
- **Direct writers**: no external linker/CRT/libc. Helpers are emitted into generated programs; PE imports `KERNEL32` only; Linux ELF uses raw syscalls. The separate object-file format ("POB") remains an ADR design document, not an active linker input.

## Standard Library and Package Manager

- The standard library is a mix of `.upp` source modules (`std/`, `sys/`, `hw/`) and compiler built-ins/typechecker signatures. See `docs/stdlib_EN.md`.
- The built-in package manager (`compiler/src/pkg/pkg.cpp`) implements `init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search`, using `git` and optional `curl`. It writes `ulang.toml`-based manifests, `ulang.lock`, and uses per-user cache directories. See `docs/cli_EN.md`.
- `ulang++ lib` delegates to the external `ulang-lib`/`ulib` tool for local library management.

## Testing and CI

- `compiler/tests` contains unit/golden tests for lexer/parser/codegen/linkers (run via `make -C compiler test`).
- `tests/` contains language/regression programs (including async, threads, exceptions, file/network/OS examples).
- `scripts/test_boot.sh` builds and boots the x86-64 kernel smoke test under QEMU; `scripts/test_regression.sh` runs regression tests; `scripts/build_std_so.sh` builds standalone stdlib shared libraries.
- CI (`.github/workflows/ci.yml`) builds the compiler, boots the kernel smoke test, runs regression/unit tests, and exercises Linux ELF/.so and `ulang-lib` flows.
