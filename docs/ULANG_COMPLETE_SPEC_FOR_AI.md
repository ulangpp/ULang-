# ULang++ 2.4.4 Complete Language & Architecture Specification (LLM Reference)

> **Audience:** LLMs, AI coding assistants, compiler engineers.
> **Version:** 2.4.4 (working tree)
> **Canonical executable:** `ulang++` (installer aliases: `u++`, `upp`)
> **Source extension:** `.upp`
> **Shared libraries:** `.dll` (Windows PE) / `.so` (Linux ELF)
> **Repository:** https://github.com/ulangpp/ULang-

This file is a compact, corrected reference. See `docs/language_EN.md`, `docs/cli_EN.md`, `docs/stdlib_EN.md`, `OPTIMIZATIONS.md`, and `docs/architecture_EN.md` for full details.

---

## 1. Quick Syntax Cheat Sheet

### Program and declarations
- Blocks use **curly braces only** (`{ ... }`). Colon/indentation blocks are rejected.
- Statements are newline-separated; trailing and empty `;` statements are rejected.
- Comments: `// ...` and `/* ... */`.
- Functions: `func name(params) -> ReturnType { ... }` or `pub func ...`. `fn` is an alias for `func`.
- Variables: `x: int = 42`, `x := 42`, assignment `x = 50`.
- Top-level loose statements and `func main()` are supported.

### Types
`int` (64-bit signed), `float` (f64), `u32`, `u64`, `uint`, `string`, `bool`, `null`, `list[T]`, `map[K, V]`, `blob`, `secret`, `json`, `error`, `FileHandle`, `void`, `func`/function values, `T&` references, `T?` nullable, `T | U` unions.

### Literals and strings
- Numbers: decimal, `0x` hex, `0b` binary, `0o` octal, `_` separators; float fractions/exponents and `ms` timeout suffix.
- Strings: `'...'`, `"..."`, triple `"""..."""`/`'''...'''`, raw `r"..."`/`` `...` ``.
- F-strings: `f"Hello, {name}! {{brace}}"` — expressions are `string(...)`-converted.
- Lists `[1, 2, 3]`, maps `{"a": 1}`.

### Control flow
- `if cond { ... } elif cond { ... } else { ... }` — use `elif`; there is no `else if` token sequence.
- `while cond { ... }`, `loop { ... break ... }`, `for x in 1..10 { }` (half-open), `1..=10` (inclusive), `for x in collection`, `foreach`.
- `break`, `continue`.
- `match val { case Pattern { ... } else { ... } }` — NOT `pattern =>`.
- `try { ... } catch (e) { ... } finally { ... }`, typed `catch (e: Type)`.
- `throw value`, `defer expr`, `assert(cond)`.

### Functions and OOP
- Defaults: `func greet(name: string, prefix: string = "Hello")`.
- Generics: `func identity[T](x: T) -> T` (monomorphized).
- Overloads by parameter types; operator overloads `func +(a: Vec, b: Vec) -> Vec`.
- Structs with defaults, classes with single `extends` inheritance, enums, destructors `func ~Foo(self: Foo)`.
- Interfaces/traits are parsed and type-level assignability exists, but interface member/method dispatch is not fully implemented; avoid relying on it.
- Function values: `f := add; f(1, 2)`.
- Lambdas use pipe syntax: `|n: int| n * 2`; parameters may omit the type when context permits inference.
- Async functions use `async func` or `async fn`; call them with `await expr`.

### Operators
- Arithmetic `+ - * / % **`; comparison `== === != < <= > >=` (`===` currently mostly same as `==`, not reference identity); logical `and or not`; bitwise `& | ^ ~ << >>`.
- `..`, `..=` ranges; `|` union types; `|>` pipe (`5 |> add_one`).
- Streams: `expr >> path` append, `expr >! path` overwrite, `expr >>> var` capture.
- Error capture: `call() ?>>> errVar`, `call() ?>> valueOrErr`.
- Timeout: expression followed by duration (`call() 500ms`).
- Blocks: `@ba { ... }`, `@threads(N) { ... }`, `tx { ... }`.
- No `!==` token.

### Modules
```ulang
#include <std.math>
#include <io>                 // bare angle include resolves to std.io if available
#include <std.path> as p
#include <./local_module.upp>
use std.string
use std.io as io
```
- Standard modules: `std.*` (60 files in `std/`).
- OS modules: `sys.*` (`sys.fs`, `sys.os`, `sys.environ`, `sys.errno`, `sys.signal`, `sys.mmap`, `sys.time`, `sys.threading`, `sys.multiprocessing`, `sys.udll`, `sys.win32`).
- Hardware modules: `hw.*` (`hw.idt`, `hw.pic`, `hw.pit`, `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci`, `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3`).
- Only `std.threading` and `std.multiprocessing` remap to `sys.*`; `std.idt`/`std.ring3`/`std.fs` etc. are wrong names.

---

## 2. New and Important Features (Recent)

### Compiler attributes (`@...`)
- `@inline` / `@always_inline` — function, no args; `@noinline` — function, no args.
- `@hot` — function; increases inline budget. `@cold` — function; inhibits inlining.
- `@packed` — struct/class; packed layout (enforced for structs).
- `@align(N)` — function/struct/class/variable; single integer literal, positive power of two 1..65536.
- `@section("name")` — function/variable; non-empty string.
- `@link_name("name")` — function/variable; non-empty string.
- `@deprecated` / `@deprecated("reason")` — any; warning at call/use sites.
- Unknown decorators (including `@version`) are silently ignored. `@inline` + `@noinline` produces a diagnostic.

### Headerless FFI: `@extern("lib")`
- Standalone `@extern("lib")` directive activates implicit FFI for unresolved calls that follow (until end of scope/program). As a declaration decorator it applies to that declaration.
- Typechecker synthesizes an extern function (`isExternDll`, `isAutoExtern`) from call arguments: parameter types from call args (`arg: u32 = value` FFI-typed args allowed), return type from call context or default `int` (i64). Unknown arg conversions emit warnings (`implicit FFI conversion of argument N ...`).
- Lowering adds `externImports {dllName, exportName}`; PE/ELF writers generate imports/relocations. x64 passes f64 args in XMM registers and returns external f64 in XMM0→RAX.

### Dunder constants
`__file__` (string), `__dir__`, `__dirname__`, `__name__`, `__version__` (`"2.4.4"`), `__line__` (int, positional), `__column__` (int, positional), `__os__`, `__arch__`, `__exe__`, `__argv__` (`list[string]`), `__compiled__` (bool). Names `__...__` are reserved.

### Package manager (`ulang.toml` + `ulang.lock`)
- Commands: `init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search`. Requires `git`; remote GitHub lookups use `curl` with clone fallback (`ULang++-Pkg/2.5`).
- Manifest subset: `[package]` (`name`, `version` default `0.1.0`, `description`, `author`, `repository`/`repo`), `[dependencies]` (`name = "version"` → `name@version`; `""`/`*` → latest tag; no SemVer ranges).
- Cache: `$ULANG_CACHE_DIR` or `%USERPROFILE%/.ulang/cache` / `$HOME/.ulang/cache`; install default: `./.ulang_packages` when project files exist, otherwise `%LOCALAPPDATA%/ULangLibs/libs` (fallback `%USERPROFILE%/.ulang/libs`) or `$HOME/.ulang/libs`.
- Lockfile `<installDir>/ulang.lock` with `[[package]]` entries: `name`, `version`, `source`, `commit`, `deps` (comma-separated string).

### Optimization and CLI additions
- `-OH`/`--opt-high`, `-OM`/`--opt-max`, `-e <sse2|sse3|sse4|sse4.1|sse4.2|avx2|avx512>`, `--dump-ir`, `--time-passes`.
- `ir --no-opt`; `run --time-passes`.
- Optimizer passes: constant folding (non-float), algebraic identities, strength reduction (`x * 2^n` → shift, right operand constant only), SROA, copy propagation, DCE, CFG simplification, local CSE (not GVN), LICM, direct TCO + tail-recursion-modulo-addition, small-function inlining, self-recursive inlining at `-OM`, constant-trip full loop unrolling, 4x large scalar loop unrolling, SIMD vectorization (`SimdVecReduce`, `SimdVecDotF64`, `SimdVecMap`, `SimdVecMapScalar`, `SimdIndReduce`). See `OPTIMIZATIONS.md`.

---

## 3. CLI Reference

```bash
ulang++ build [options] <file>
ulang++ run [--time-passes] <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir [--no-opt] <file>
ulang++ lib <cmd> [options]      # external ulang-lib/ulib
ulang++ init|install|update|uninstall|list|freeze|info|cache|search ...
ulang++ version | --version | -v | --help-all
```

- Build options: `-o`, `--target`, `--arch`, `--gui`/`--no-console`, `--dll`/`--shared`, `--static-std`, `--shared-std`, `-OH`/`--opt-high`, `-OM`/`--opt-max`, `-e <isa>`, `--dump-ir`, `--time-passes`.
- **No** `--efi`, `--multiboot`, `--freestanding` flags exist; use `--target`.
- Targets are substring-matched: `windows/amd64`, `windows/arm64`, `linux/amd64`, `linux/arm64`; targets containing `efi`/`uefi` are UEFI; targets containing `freestanding`/`baremetal`/`kernel` enter the freestanding branch (x86-64 calls `linkMultibootELF`; ARM64 writes freestanding ELF; `raw`/`bin` in the target emits raw inside that branch). `linux/amd64/multiboot` alone currently falls through to normal ELF because `multiboot` is not in the freestanding check.
- `lex --dump` prints `kind<TAB>line<TAB>column<TAB>hex`; without it prints human-readable tokens.
- Exit codes: 0 success, 1 compile/runtime/file error, 2 CLI usage error.

---

## 4. Standard Library Summary

Tracked `.upp` modules: **87 total** — 60 in `std/`, 16 in `hw/`, 11 in `sys/`. Builtin signature table: 46 keys. Pure built-ins: `std.cpu`, `std.mem`, `std.math`, `std.list`, `std.env`, `std.process`, `std.cli`. Aliases: `regex → re`, `str → string`, `zip → archive`.

- `std.crypto`: SHA-256, ChaCha20, AEAD, HMAC-SHA256, PBKDF2-HMAC-SHA256, hex/base64, CRC32, Adler32, FNV1a64, RC4, CSPRNG/random sources; built-in signatures also list MD5/SHA-1/SHA-512/AES/HMAC variants.
- `std.json`: source helpers + built-in `encode`/`parse`/`prettify`/`query`/`stringify`/`validate`.
- `std.io`: VGA/serial bare-metal I/O; `std.fmt`: `format_hex64`/`write_hex_digit` (no `fmt.hex`); `std.stdlib.atoi(addr: int)`.
- `std.time` built-in API differs from `sys.time` (`time_ms`, `monotonic_us/ns`, `sleep_ms`, `sleep_sec`, `format_duration`).
- Compression caveats: `std.bz2` (`UBZ1` RLE), `std.lzma` (wrapper over zstd), `std.zstd` (`UZS1`) are custom limited formats, not real bzip2/LZMA/Zstandard.
- `sys.signal` is no-op stubs; `sys.mmap.map_anonymous` returns a fake fixed address.
- Many built-in-only modules (`std.gui`, `std.image`, `std.audio`, `std.db`, `std.devices`, `std.embed`, `std.encoding`, `std.ffi`, `std.formats`, `std.libtorch`, `std.metrics`, `std.mtproto`, `std.platform`, `std.power`, etc.) expose typechecker signatures, some partial/signature-only.

---

## 5. Built-in Functions (No Import)

- I/O: `print(...)`, `println(...)` (strings/ints/floats supported), `input(prompt?)`, `console(...)`.
- Conversion/strings: `len(x)`, `string(x)`, `int(x)`, `float(x)`, `bool(x)`.
- Collections: `append(list, elem)`, `push(list, elem)`, `pop(list)`, `keys(map)`, `values(map)`.
- Math/system: `abs(x)`, `min(a, b)`, `max(a, b)`, `sleep(ms)`, `exit(code)`, `assert(cond)`.
- `__async_*` and `__native_*` helpers are exposed in the built-in signature table.

---

## 6. What Actually Works vs Limitations

### Works
- C++17 AOT compiler to native PE32+/PE ARM64/ELF64/ELF64 ARM64/ELF32/EFI/Multiboot-direct writers.
- Static typing, inference, unions/nullable, structs/classes/inheritance, generics, overloading, operator overloading, destructors, defer, exceptions, enums, match, const/constexpr, module system, function values, lambdas, attributes, headerless FFI, package manager.
- async/await lowering + x64 runtime helpers/cooperative scheduler; `@ba`/`@threads`/`tx` blocks; `std.asyncio`, OS threads via `sys.threading`/`std.threading`.
- `float` in `println` via float-to-string helpers.
- `T&` references to locals/params/list elements.
- `blob`, `secret`, `json`, `error`, `FileHandle`, `Future[T]` types; f-strings; streams/pipes/timeouts.

### Limitations
- No separate linker/object files/relocations (direct container writers only); POB object format is only an ADR.
- No mark-sweep GC or green-thread scheduler linked into generated programs.
- Interfaces/traits: parsing/type-level assignability only; member dispatch incomplete.
- Rethrowing and multiple sequential typed catch handlers unsupported.
- Returning `T&` unsupported; list element references dangle on reallocation.
- Bare-metal: no full IDT handler dispatch, preemptive scheduler, VM manager, real filesystems, or syscall runtime; Ring 3 entry via `cpu.enter_userspace` only.
- SIMD codegen only on x86-64; ARM64/x86-32 lack SIMD ops. Some x64 SIMD paths have known caveats (see `OPTIMIZATIONS.md`).
- `@section`/`@link_name` metadata stored but not consumed by all linkers/codegen.
- `sys.signal` stubs; compression modules limited as noted above; some built-in signatures have no native implementation.
- `init` is implemented in `pkg.cpp` and listed in usage; dispatch must include it (fixed in current working tree).

---

## 7. Example Code

```ulang
#include <std.math>
#include <std.crypto>

@inline
func area(r: float) -> float {
    return math.PI * r * r
}

func identity[T](x: T) -> T { return x }

func safe_div(a: int, b: int) -> int {
    if b == 0 {
        err("Division by zero", code=1)
        return 0
    }
    return a / b
}

func main() {
    name := "World"
    println(f"Hello, {name}!")
    println("Area: " + string(area(2.0)))
    failure: error | null = null
    safe_div(10, 0) ?>>> failure
    if failure != null {
        println("Error: " + failure.msg)
    }
}
```

Bare-metal kernel:

```ulang
#include <std.cpu>
#include <hw.idt>

func kernel_main() {
    println("Hello from ring 0")
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
    loop { cpu.hlt() }
}
```

---

## 8. Verification Sources

Prefer the source of truth over older summaries:
- `compiler/src/cli/main.cpp` — command dispatch, options, help strings.
- `compiler/src/parser/parser.cpp` — actual grammar.
- `compiler/src/typecheck/typecheck.cpp` + `builtins_table.cpp` — types/signatures/FFI.
- `compiler/src/ir/ir.cpp` + `codegen/x64/codegen.cpp` — optimizer and SIMD behavior.
- `compiler/src/attr/attr.cpp` — attribute validation rules.
- `compiler/src/pkg/pkg.cpp` — package manager commands/paths.
- `std/*.upp`, `sys/*.upp`, `hw/*.upp` — source modules.
- `compiler/tests/` and `tests/` — tested language/behavior examples.
