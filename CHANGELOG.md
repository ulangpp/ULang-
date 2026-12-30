# Changelog

## Unreleased

- **Headerless FFI:** `@extern("library")` directives now synthesize external functions for
  unresolved calls, with typed call arguments (`f(x: u32 = value)`) and x64 XMM handling
  for float arguments/results.
- **Compiler attributes:** `@inline`, `@always_inline`, `@noinline`, `@hot`, `@cold`,
  `@packed`, `@align(N)`, `@section("name")`, `@link_name("name")`, and `@deprecated`
  are validated by the compiler; unknown decorators are ignored.
- **Built-in package manager:** commands `init`, `install`, `update`, `uninstall`,
  `list`, `freeze`, `info`, `cache`, and `search` manage `ulang.toml` manifests,
  `ulang.lock` lockfiles, per-user caches, and Git/GitHub packages.
- **Optimizer:** Scalar Replacement of Aggregates (SROA) for non-escaping local structs,
  direct tail-call optimization, small self-recursive inlining at `-OM`, 4x unrolling
  of large scalar loops at `-OH`/`-OM`, and SIMD vectorization for reductions,
  maps/dot products, scalar-vector operations, and inductive reductions across
  SSE2–SSE4.2, AVX2, and AVX-512 (`-e <isa>`).
- **CLI:** `--dump-ir` prints optimized IR; CPUID startup guards report the specific
  missing ISA extension; `init` is now dispatched by the main CLI entry point.
- **Docs:** corrected language, CLI, stdlib, optimizer, architecture, OS-dev and README
  documentation against the current C++ compiler implementation; documented the package
  manager, attributes, `@extern` FFI, 87 tracked `.upp` modules (60 `std/`, 16 `hw/`,
  11 `sys/`), actual target routing, optimizer passes, and current limitations.
- **Behaviour change:** out-of-bounds access and `throw` with no active `try` / `?>>>`,
  and failed `assert`, now terminate the program with a message and exit code 1.
  `exit()` terminates the process (x86-64).
- Fixed `?>>>`: it captured the error flag instead of the error value.
- **Linux:** the stdlib is compiled from source by default (`--shared-std` opts into
  `.so`). The `.so` build of `std.crypto` returned wrong SHA-256 digests.
- **Behaviour change:** `ssl.wrap_socket` requires `server_hostname` when verifying.
- Fixed weak low bits in `std.random` (seeded sequences differ from before).
- Fixed `std.threading` lookup, parser stack overflow, `-Werror` build on GCC 13.

## ULang++ 2.5: x64 Backend Optimizations & Full Reference Semantics (`T&`)

### Compiler & Codegen Performance
- **Loop Register Promotion & Interval Coloring (`codegen.cpp`):** hot loop variables and accumulators are now promoted into callee-saved (`rbx`, `r12`–`r15`) and scratch (`rsi`, `rdi`) registers across loop headers and spilled back only on loop exits, cutting inner-loop memory traffic to zero.
- **SIB Addressing & Register Reuse (`codegen.cpp`, `ir.cpp`):** folded array indexing (`base + idx * 8`) directly into x86-64 SIB memory operands (`[rsi + rbx*8]`), added dead-operand register inheritance, and coalesced `Add`/`Sub` + `Copy` sequences.
- **Loop-Invariant Load Hoisting (LICM) & Single-Check Bounds (`ir.cpp`, `lower.cpp`):** hoisted loop-invariant pointer/length loads into loop preheaders and reduced list bounds checks to a single unsigned comparison (`u64`), bringing runtime execution faster than `rustc -O2` (~10.2 ms vs 12.0 ms) while keeping compile times under 5 ms.
- **Tail Recursion Modulo Addition (`ir.cpp`):** transformed additive tail-recursive functions into accumulator loops.

### Typechecker & Language Semantics
- **Full `T&` Reference Support (`typecheck.cpp`, `lower.cpp`):** enabled returning references (`-> T&`) from functions and assigning directly to reference-returning calls (`at_ref(xs, i) = val`), backed by static escape analysis that rejects dangling references to locals, by-value parameters, `const` fields, and temporary rvalues.
- **Unsigned Literal Promotion (`typecheck.cpp`):** automatic contextual promotion of non-negative integer literals to `u32` and `u64` in arithmetic and comparisons.

## ULang++ 2.4.4: Real Win64 DLLs, DLL-only stdlib & VS Code extension

- Real Win64 PE32+ DLL compilation (`ulang++ build --dll` / `-o *.dll`) with
  `IMAGE_FILE_DLL`, sorted `IMAGE_EXPORT_DIRECTORY`, `.reloc`, `DllMain`,
  RIP-relative PIC string literals (`RodataFixup`), and embedded `.ulmeta`
  module metadata.
- Multi-DLL IAT/IDT/ILT import emission and DLL module metadata loader
  (`compiler/src/mod/dll_mod.cpp`): hosted Windows builds now import `std.*`
  strictly via `std/*.dll` (`result/std/*.dll` / `<install>\std\*.dll`).
- Self-contained `ULangSetup.exe` written in ULang++ (`installer/ULangSetup.upp`)
  with `ULANGPK1` payload, automatic PATH + `<install>\std` setup, `.upp`
  file association (VS Code -> Sublime Text -> Notepad++ -> Notepad), and
  auto-installed ULang++ 2.4.4 VS Code extension (`installer/vscode/`).
- Version bumped to **2.4.4** across compiler, CLI, installer, VS Code
  extension, and docs; repository URL updated to
  `https://github.com/ulangpp/ULang-`.

## ULang++ 2.4: installer and CLI

- Removed the old installer scripts (`install.ps1`, `install.sh`,
  `rebuild_installer.ps1`, `ulang.ico`, pre-built `ULangSetup.exe`); photos were
  kept.
- New graphical installer in `installer/` (WinForms, C#, built by
  `installer/build.ps1`): strict black-and-white design, embedded
  `ULang++_Logo.png` (rendered in grayscale), install destination
  `C:\Program Files\ULang++ 2.4`, `.upp` file icon generated from
  `ULang++_FILE-ICO.png`, registry association and PATH update.
- Finish screen states: `u++ / upp — в консоли — это компилятор.`
- Version updated to **2.4** across the compiler (`ULang++ 2.4`), CLI
  (`version`), docs and spec.
- CLI colours: errors red, warnings yellow, successful compilation green.
- Running the compiler with no arguments now prints:
  `ULang++ Compiler v2.4`, a blank line, then `FATAL: no input file`.

This file describes the work contained in the three commits following
`35dd058` (Release ULang++ 2.1): `cf3074f`, `b00ce4f`, `51e59a9`.

## Summary

The native C++ backend grew from a one-file AOT generator into a usable
bare-metal toolchain with a C++-like language surface. A separate UEFI
terminal OS was added under `os/`. Everything is covered by unit tests and a
QEMU boot smoke test.

## 1. Native compiler / backend (`cf3074f`)

### Low-level path

- Genuine Ring-0 intrinsics: `cli/sti/hlt/pause`, `in8/16/32`, `out8/16/32`,
  `read/write_cr0/cr2/cr3`, `invlpg`, `rdmsr/wrmsr`, `cpuid`, `lidt`, `iret`.
- Real Multiboot 1+2 ELF32 image with GDT, identity page tables and a
  32→64-bit trampoline; `kernel_main` is selected as entry point.
- Freestanding `print`/`println` writes to VGA text buffer and COM1 instead of
  being a `xor eax,eax; ret` stub.
- Fixed a latent UB in the freestanding heap pointer initialization
  (`uint32_t` shifted by 32–56 bits).
- `std/idt.upp` gained `write_gate`, `write_pointer`, `load`,
  `return_from_interrupt`; `std/pic.upp` gained `unmask_irq`; both were fixed
  so they actually lower to IR.

### Memory and runtime model

- Mutable top-level variables now live in a real data section:
  `Op::LoadGlobal` / `Op::StoreGlobal`, `GlobalVar`, `DataFixup`, with a
  separate `PT_LOAD` in ELF64, `.data` in PE32+, inline data in Multiboot.
- Function addresses are first-class: `Op::FuncAddr`, `Op::CallPtr`;
  `f := bump; f()` and `table[i]()` work, enabling manual vtables.
- First-fit free-list heap (`mem.alloc` / `mem.free`) with a 16-byte chunk
  header; freed blocks are reused. Hidden heap/error slots are emitted by the
  linker.
- RIP-relative addressing for all data access; Microsoft x64 shadow space
  reserved at call sites (`51e59a9`).

## 2. Language features (`cf3074f`, `51e59a9`)

- Generics (`func identity[T](x: T) -> T`) and function overloading,
  monomorphized at call sites into mangled functions.
- Operator overloading, e.g. `func +(a: Vec, b: Vec) -> Vec`.
- `const` enforcement: assigning to a const name is a typecheck error.
- `constexpr NAME := expr`: literals, arithmetic and shifts evaluated at
  compile time and inlined as `ConstInt`; no global slot, no runtime math.
- `defer expr`: cleanup on every exit path of a function.
- Implicit destructors `func ~Foo(self: Foo)` with **block-scoped** lifetime:
  objects are destroyed at block exit or on `return`, in reverse order.
- Exceptions: `throw value`, `try { ... } catch (e) { ... }`, typed
  `catch (e: Type)`, and `finally { ... }`. The error slot moved from
  callee-saved `r14` into hidden globals so exceptions survive calls;
  destructors run during unwinding.
- Typechecker now checks call arity; identical named types (generic params)
  are accepted; function-address arithmetic yields an integer.

## 3. UEFI application support and OS (`b00ce4f`, `51e59a9`)

- New `--target efi-app` / `--target uefi` and `linkEFIApp`:
  PE32+ `EFI_APPLICATION` (`Subsystem=10`), no imports, no CRT,
  `.text`/`.data`/`.bss`, 1 MiB heap area, RIP-relative globals, entry stub
  forwarding `ImageHandle` (RCX) and `SystemTable` (RDX) to `efi_main`.
- `os/` contains a minimal UEFI terminal written in ULang++:
  output via `EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL -> OutputString`,
  input via `EFI_SIMPLE_TEXT_INPUT_PROTOCOL -> ReadKeyStroke`,
  UTF-16 conversion by hand, banner, character echo, Enter/Backspace handling.
- `os/build.sh` builds the compiler and `os/esp/EFI/BOOT/BOOTX64.EFI`;
  `os/run.sh` boots it in QEMU with combined OVMF or split Code/Vars firmware.

## 4. Tooling, tests and docs

- CI: native C++ unit tests and a boot smoke test (`scripts/test_boot.sh`).
- 69 unit tests passing, including globals, indirect calls, generics,
  overloads, heap/free, defer, destructors, exceptions, typed catch/finally,
  operators and constexpr.
- Golden token files renamed `.al.tokens` → `.upp.tokens` after the language
  rebrand; `compiler/tests/corpus.txt` updated.
- Docs: `README.md`, `README_EN.md`, `README_RU.md`, `docs/os_dev_EN.md`,
  `docs/stdlib_EN.md`, `os/README.md`, this `CHANGELOG.md`.
- Installers `install.ps1`, `install.sh`, `ulang.ico` restored so README
  installation instructions remain valid.

## Verification

```
69 passed, 0 failed                       (native unit tests)
bash scripts/test_boot.sh            → PASS (Multiboot/QEMU)
QEMU + edk2-x86_64-code.fd           → "ULANG UEFI TYPE", no exception
result/ulang++.exe                   → ULang++ 2.4 (rebuilt, *.exe ignored)
```

## Known limitations

- UEFI build is an application using firmware console protocols, not a kernel
  owning the machine: no own scheduler, paging, interrupt handling or FS.
- Rethrow and multiple sequential typed handlers are not implemented.
- Value semantics (`T&`), coroutines/atomics and a real cross-module object
  linker with relocations remain future work.

