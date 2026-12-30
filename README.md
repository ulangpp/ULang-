# ULang++ Programming Language

> **Repository:** https://github.com/ulangpp/ULang-
>
> **ULang++** is a statically-typed systems programming language with a native AOT compiler written in C++. It supports bare-metal OS development, native binary compilation (PE32+, ELF32/ELF64, UEFI), and includes a built-in standard library (**no external linker or libc required**).

---

## Key Features

- **Self-contained Compiler**: Custom lexer, parser, typechecker, SSA-like IR, machine code generator (x86-64, x86-32, ARM64) and direct format generators for PE32+ (`.exe`), ELF32/ELF64, UEFI (`EFI_APPLICATION`) and Multiboot 1+2.
- **Bare-metal & OS Capabilities**:
  - Ring-0 intrinsics (`std.cpu`: `cli/sti/hlt/pause`, `in8/16/32`, `out8/16/32`, `read/write_cr0/cr2/cr3`, `invlpg`, `rdmsr/wrmsr`, `cpuid`, `lidt`, `iret`);
  - Direct physical memory and MMIO access (`std.mem`: `read_u8/16/32/64`, `write_u8/16/32/64`);
  - `--target linux/amd64/freestanding` (or another target containing `freestanding`/`baremetal`/`kernel`) builds a Multiboot 1+2 image for QEMU/GRUB with a `kernel_main` entry point. There are no separate `--efi`, `--multiboot`, or `--freestanding` flags; select targets via `--target`.
- **Language Features**:
  - Generics (`func identity[T](x: T) -> T`), function and operator overloading (`func +(a: Vec, b: Vec)`);
  - `const` and compile-time `constexpr`;
  - Deterministic resource management: `defer`, block-scoped destructors `func ~Foo(self: Foo)` and free-list allocator `mem.alloc` / `mem.free`;
  - Exceptions `try / catch / finally / throw` with destructor unwinding;
  - First-class function values (`f := bump; f()`);
  - Compiler attributes (`@inline`, `@noinline`, `@hot`, `@cold`, `@packed`, `@align`, `@section`, `@link_name`, `@deprecated`), headerless FFI via `@extern("library")`, f-strings, dunder constants, and `T&` references to locals/parameters/list elements.
- **Standard Library**: 87 tracked `.upp` source modules (60 in `std/`, 16 in `hw/`, 11 in `sys/`) plus compiler built-ins and typechecker signatures for cryptography, file operations, networking, compression, bare-metal drivers, and more.
- **Optimizer**: constant folding, SROA, copy propagation, DCE, local CSE, LICM, tail-call optimization, function and self-recursive inlining, loop unrolling, and x86-64 SIMD vectorization (`-OH`, `-OM`, `-e <isa>`, `--dump-ir`).
- **Package Manager**: built-in `ulang.toml`/`ulang.lock` manager (`init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search`) using `git` and optional `curl`.
- **Dynamic Linking (DLL/SO)**: Win64 PE32+ DLL and Linux ELF `.so` compilation (`--dll` / `-o *.dll` / `-o *.so`) with real exports and module metadata.

---

## Why Choose ULang++ Over C or Go?

ULang++ sits right in the sweet spot between **C** (raw hardware control, zero GC, freestanding kernels) and **Go** (fast compilation, clean syntax, rich built-in tooling and networking):

### Comparison Snapshot

| Feature | **C** | **Go** | **ULang++** |
|---|---|---|---|
| **External Linker / Toolchain** | Required (`ld`, `link.exe`, CRT, libc) | Built-in | **No compiler/linker SDK** (built-in PE/DLL/ELF/EFI/Multiboot writers; package manager needs `git`) |
| **Garbage Collector** | None (manual `malloc`/`free`) | Tracing GC bundled in every binary | **None** — deterministic RAII (`~Type` + `defer`) & free-list allocator |
| **Bare-metal / Ring-0 OS Dev / UEFI** | Yes | Not designed for Ring-0 / Multiboot / EFI | **First-class** (`--target .../freestanding` / `.../efi`, `std.cpu`, `hw.idt`) |
| **Shared Libraries (`.dll` / `.so`)** | Native | Requires `cgo` (`-buildmode=c-shared`) | **Native `--dll`** (PE32+ EAT/relocs, ELF64 `.so`, `pub func`) |
| **Memory & String Safety** | Raw pointers, null-terminated traps | Bounds checks + slices/strings | Bounds-checked `list[T]`, UTF-8 length-prefixed `string`, `T \| null` narrowing |
| **Generics & Operator Overloading** | Macros / `_Generic` | Generics only (no overloading) | **Monomorphized generics `[T]`, function & operator overloading** |
| **Concurrency** | Manual pthreads / Win32 API | Goroutines + channels | **Both** cooperative fibers (`async/await`, `ba/wait`, `std.asyncio`) & native OS threads (`std.threading`/`sys.threading`) + `cpu.atomic_*` |
| **Standard Library** | Minimal libc | Large stdlib | **87 tracked `.upp` modules** (60 `std/`, 16 `hw/`, 11 `sys/`) + compiler built-ins (Crypto, HTTP, SQLite3, JSON, compression, OSDev helpers; some modules partial/signature-only) |

### ULang++ vs C — Power Without Footguns or Toolchain Pain
- **No external compiler/linker stack:** C requires platform toolchains (`gcc`/`clang`, Windows SDK, `ld`, CRT startup files) just to emit an executable or cross-compile. ULang++ ships as a single self-contained compiler (`ulang++`) that outputs Win64 `.exe`/`.dll`, Linux ELF64/`.so`, ARM64 binaries, UEFI `.efi`, and Multiboot kernels out of the box.
- **Keep Ring-0 access, gain modern ergonomics:** You still get `in8`/`out8`, `CR0`–`CR4`, `lidt`, `rdmsr`, `ud2`, MMIO `read_u64`/`write_u64`, and hardware atomics — alongside UTF-8 strings, bounds-checked lists, RAII destructors (`func ~Buf`), `defer`, `try/catch/finally`, `match`, `constexpr`, and nullable union narrowing (`T | null`).
- **Batteries included:** Instead of hunting CMake dependencies for JSON, SQLite3, SHA-256, ChaCha20, TLS, HTTP, or zlib, core modules ship in `std.*`, local libraries can be managed with `ulang-lib`, and remote dependencies with the built-in package manager (`ulang++ install` in a project with `ulang.toml`; network access is optional).

### ULang++ vs Go — Zero GC, True Bare-Metal & Native DLLs
- **No garbage collector & predictable latency:** Go embeds a runtime GC and scheduler in every binary. ULang++ has **no GC**, uses deterministic `defer` + `~Type` cleanup, and compiles straight to native instructions with zero runtime pauses.
- **Real OS Dev, UEFI & Ring-0:** Go cannot boot Multiboot kernels or emit pure `EFI_APPLICATION` firmware binaries cleanly without heavy runtime stubs. ULang++ selects these targets natively via `--target` (`.../freestanding` for Multiboot/freestanding, `.../efi` for UEFI).
- **Zero-cgo DLL / `.so` creation:** Building a native Windows DLL or Linux `.so` from ULang++ takes a single flag (`--dll`), exporting every `pub func` directly into PE32+ / ELF64 symbol tables, and dynamic-library helpers are available in `sys.udll` and the built-in `std.udll` signatures.
- **Language features Go leaves out:** Function & operator overloading, compile-time `constexpr`, `enum` + `match`, f-strings, RAII destructors, exceptions (`try/catch/finally`) alongside error values (`err()` + `?>>>`), and compile-time dunder constants (`__os__`, `__arch__`, `__line__`).

### Speed, Compile Time & Binary Size (`benchmarks/` on Windows x86_64)

Measured locally using the programs in `benchmarks/` (`ulang++ 2.4.4`, `g++ -O2`, `Go`):

| Metric | **C++ (`g++ -O2`)** | **Go** | **ULang++ 2.4.4** |
|---|---|---|---|
| **Compile time (`fib`)** | 547.0 ms | 148.6 ms | **10.8 ms** (~14x faster than Go, ~50x faster than `g++`) |
| **Output `.exe` size** | 40.6 KB | 2,447.5 KB (~2.4 MB) | **9.5 KB** (~4x smaller than C++, ~257x smaller than Go) |
| **Constant-folded loop (`arithmetic`, 100k iter + startup)** | 10.5 ms | 10.0 ms | **5.0 ms** |
| **Naive double recursion (`fib(40)`)** | 169.0 ms (`-O0`: 533.6 ms) | 490.0 ms | **408.5 ms** (faster than Go & `g++ -O0`; tail recursion runs via TCO loop) |

**Bottom line on speed:** ULang++ wins on **compile latency (~11 ms)**, **cold startup (~5 ms end-to-end)**, **tiny standalone binaries (9.5 KB)**, and now also **beats Go and `g++ -O0` on naive double recursion (`fib(40)`: 408.5 ms)** thanks to two-tier volatile/callee-saved register allocation, frame-pointer omission, shrink-wrapped fast base-case guards, `lea` argument fusion, and direct `RAX` return/call chaining. Only `g++ -O2` (`169.0 ms`) remains ahead by transforming one recursive branch into an accumulator loop.

---

## Quick Start

### Installation (Windows)

Build and run the graphical installer (requires administrator rights):

```powershell
powershell -ExecutionPolicy Bypass -File installer/build.ps1
Start-Process .\ULangSetup.exe -Verb RunAs
```

It installs into `C:\Program Files\ULang++ 2.4.4`, registers the `.upp` file icon, and adds the folder to your PATH. After setup, open a **new** terminal and type `u++` or `upp` — that is the compiler.

### Building & Running Programs

Create `main.upp`:
```ulang
func main() {
    println("Hello from ULang++!")
    x := 42
    println(x)
}
```

Compile directly to native binary:
```powershell
ulang++ build main.upp
.\main.exe
```

Or compile and run immediately:
```powershell
ulang++ run main.upp
```

### Compiler Commands

| Command | Usage | Description |
|:---|:---|:---|
| `build` | `ulang++ build [-o <out>] [--target <t>] [--arch <arch>] [--gui] [--dll] [-OH] [-OM] [-e <isa>] [--dump-ir] [--time-passes] <file>` | Compiles .upp file to native exe/DLL/ELF/EFI/freestanding image |
| `run` | `ulang++ run [--time-passes] <file>` | Compiles and executes .upp file |
| `check` | `ulang++ check <file>` | Runs typechecker and semantic diagnostics |
| `ir` | `ulang++ ir [--no-opt] <file>` | Lowers, optimizes, and prints ULang++ IR |
| `parse` | `ulang++ parse <file>` | Parses and displays AST |
| `lex` | `ulang++ lex [--dump] <file>` | Tokenizes source code |
| `lib` | `ulang++ lib <cmd> [options]` | Delegates to external `ulang-lib`/`ulib` library manager |
| `init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search` | see `docs/cli_EN.md` | Built-in `ulang.toml` package manager commands |
| `version` | `ulang++ version` | Displays compiler version (`2.4.4`) |
| `--help-all` | `ulang++ --help-all` | Shows detailed help for all commands/options |

### Building a kernel

```ulang
// kernel.upp
#include <std.cpu>
#include <hw.idt>

func kernel_main() {
    println("Hello from ring 0")
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
    loop {
        cpu.hlt()
    }
}
```

```powershell
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

`println()` in freestanding mode writes to both the VGA text buffer and COM1. Automated smoke test: `bash scripts/test_boot.sh` (needs `g++` and QEMU).

---

## Language Features

### Types and Variables

```ulang
// Explicit type annotation
x: int = 42
y: float = 3.14
name: string = "ULang++"

// Type inference
value := 100
items := [1, 2, 3]

// Union types
data: int | string = "text"
optional: int | null = null

// Const and constexpr
const MAX_SIZE: int = 100
constexpr BUFFER_SIZE: int = 1024 * 8
```

### Structs and Classes

```ulang
struct Point {
    x: int
    y: int = 0
}

class Animal {
    pub name: string
    pub func speak() -> string {
        return "..."
    }
}

class Dog extends Animal {
    pub func speak() -> string {
        return "Woof!"
    }
}
```

### Functions and Generics

```ulang
// Simple function
func add(a: int, b: int) -> int {
    return a + b
}

// Generics (monomorphization)
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string

// Function overloading
func process(x: int) -> string {
    return "int: " + string(x)
}

func process(x: string) -> string {
    return "string: " + x
}
```

### Control Flow

```ulang
// If / elif / else
if score >= 90 {
    println("Excellent")
} elif score >= 75 {
    println("Good")
} else {
    println("Satisfactory")
}

// Loops
for i in 1..=10 {
    println(i)
}

items := ["a", "b", "c"]
for item in items {
    println(item)
}

while condition {
    // ...
}

// Match
enum Color { Red, Green, Blue }
c := Color.Red
match c {
    case Color.Red { println("Red") }
    case Color.Green { println("Green") }
    else { println("Other") }
}
```

### Error Handling

```ulang
// Create error
err("Error message", code=1)

// Capture error
func safe_div(a: int, b: int) -> int {
    if b === 0 {
        err("Division by zero", code=1)
        return 0
    }
    return a / b
}

failure: error | null = null
safe_div(10, 0) ?>>> failure

if failure != null {
    println("Error: " + failure.msg)
}

// Try / catch / finally
try {
    // code
} catch (e) {
    // handle
} finally {
    // always runs
}
```

### Destructors and Defer

```ulang
// Defer
func process() {
    ptr := mem.alloc(1024)
    defer mem.free(ptr)
    // ptr will be freed on exit
}

// Destructors
struct Buffer {
    data: int | null = null

    func ~Buffer(self: Buffer) {
        if self.data != null {
            mem.free(self.data)
        }
    }
}
```

---

## Standard Library

### Importing Modules

```ulang
#include <std.io>
#include <std.crypto>
#include <std.json>
#include <std.time>
```

### Module Categories

**Bare-metal / Low-level:**
- `std.io` — VGA and Serial I/O
- `std.cpu` — CPU intrinsics (built-in)
- `std.mem` — Memory management (built-in)
- `hw.idt` — Interrupt Descriptor Table (`#include <hw.idt>`)
- `hw.pic` — Programmable Interrupt Controller
- `hw.pit` — Programmable Interval Timer
- `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci` — Hardware drivers
- `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3` — Other hardware modules

**Cross-platform:**
- `std.time` (built-in date/time API) and `sys.time` (OS timing/sleep/format)
- `std.crypto` — Cryptography sources and signatures (SHA-256, ChaCha20, HMAC, PBKDF2, CSPRNG; some signatures are not implemented natively)
- `std.json` — JSON helpers and signatures
- `std.string` — String helpers
- `std.stdlib` — Standard functions
- `std.ctype` — Character classification

**Files and Filesystem:**
- `sys.fs` — OS file operations (`join_path`, `exists`, `read_text`, `write_text`, listing, directories, ...)
- `std.files`, `std.tempfile` — Additional file helpers
- `std.path` — Built-in path module

**Compression and Archives:**
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.bz2`, `std.lzma`, `std.zstd`
- Caveat: `std.bz2` (`UBZ1`), `std.lzma` (wrapper over zstd), and `std.zstd` (`UZS1`) are limited custom formats, not full bzip2/LZMA/Zstandard.

**Networking:**
- `std.net`, `std.socket`, `std.http`, `std.ssl`
- Protocol helpers: `hw.arp`, `hw.ethernet`, `hw.icmp`

**Data Formats:**
- `std.csv`, `std.ini`, `std.xml`, `std.html`, `std.marshal`

**Utilities:**
- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`

**OS / system namespace (`sys/`):** `environ`, `errno`, `fs`, `mmap`, `multiprocessing`, `os`, `signal`, `threading`, `time`, `udll`, `win32`. Only `std.threading` and `std.multiprocessing` are remapped to `sys.*`.

**And many more:** 87 tracked `.upp` modules total (60 in `std/`, 16 in `hw/`, 11 in `sys/`) plus compiler built-ins and typechecker signatures.

---

## Target Platforms

### Platforms (--target)

**Hosted (with standard library):**
- `windows/amd64` — PE32+ exe (default on Windows)
- `windows/arm64` — PE32+ exe for Windows ARM64
- `linux/amd64` — ELF64 (default on Linux)
- `linux/arm64` — ELF64 for Linux ARM64

**Bare-metal / OS Development:**
- Targets containing `freestanding`, `baremetal`, or `kernel` select the freestanding branch:
  - `windows/amd64/freestanding` / `linux/amd64/freestanding` — x86-64 freestanding path calls the Multiboot ELF writer
  - `windows/arm64/freestanding` / `linux/arm64/freestanding` — freestanding ARM64 ELF
- `windows/amd64/multiboot` / `linux/amd64/multiboot` are accepted, but currently lack `freestanding` in the target string and therefore fall through to the normal hosted ELF/PE path; use a `freestanding`/`kernel` target for the bootable image path.

**UEFI Firmware:**
- `windows/amd64/efi` / `linux/amd64/efi` — UEFI application (x86_64)
- `windows/arm64/efi` / `linux/arm64/efi` — UEFI application (ARM64)

**Raw Binary:**
- `raw` / `bin` in the target — raw binary only inside the freestanding branch (architecture from `--arch`)

### Architectures (--arch)

- `x86_64` (default)
- `x86_32` / `i386` (32-bit x86, Linux only)
- `arm64` / `aarch64`

### Compilation Examples

```bash
# Windows exe (native)
ulang++ build main.upp

# Linux ELF (native)
ulang++ build main.upp

# Cross-compile Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# Cross-compile to ARM64
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Bare-metal kernel (freestanding x86-64 → Multiboot ELF)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp

# UEFI application
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# DLL (Windows)
ulang++ build --dll -o mylib.dll mylib.upp

# Shared library (Linux)
ulang++ build --dll -o mylib.so mylib.upp

# GUI application (Windows, no console)
ulang++ build --gui -o app.exe main.upp

# Freestanding (no stdlib)
ulang++ build --target linux/amd64/freestanding -o app main.upp
```

---

## Documentation

- **Website (EN):** https://ulangpp.github.io/ULang-/en/
- **Website (RU):** https://ulangpp.github.io/ULang-/
- [README_RU.md](README_RU.md) — overview in Russian
- [docs/language_EN.md](docs/language_EN.md) / [docs/language_RU.md](docs/language_RU.md) — language reference
- [docs/stdlib_EN.md](docs/stdlib_EN.md) / [docs/stdlib_RU.md](docs/stdlib_RU.md) — standard library
- [docs/cli_EN.md](docs/cli_EN.md) / [docs/cli_RU.md](docs/cli_RU.md) — CLI and package manager guide
- [docs/architecture_EN.md](docs/architecture_EN.md) / [docs/architecture_RU.md](docs/architecture_RU.md) — compiler architecture
- [OPTIMIZATIONS.md](OPTIMIZATIONS.md) — optimizer passes and flags
- [docs/os_dev_EN.md](docs/os_dev_EN.md) — bare-metal development details

---

## Current Limitations

Currently NOT implemented or only partial:
- Separate linker (no object files, symbol tables, relocations; direct container writers only)
- Mark-sweep GC (host runtime helpers are not linked into generated programs) and green-thread scheduler
- Full interface/trait member dispatch (interfaces are parsed and type-checked, but dispatch through interface-typed values is incomplete)
- Rethrowing and multiple sequential typed `catch` handlers
- Bare-metal: no full IDT handler dispatch, preemptive scheduling, virtual memory manager, real filesystems, or syscall runtime; Ring 3 entry exists via `cpu.enter_userspace`. Hosted user-space code can use `hw.ring3` (not `std.ring3`)
- SIMD codegen is x86-64 only; ARM64 and x86-32 backends do not implement SIMD IR ops
- `sys.signal` functions are no-op stubs; compression modules `std.bz2`/`std.lzma`/`std.zstd` use limited custom formats; some built-in signatures have no native implementation
- `list[T]` is passed by reference (mutating elements inside a function mutates the caller's list)
- `T&` works for locals, parameters, and list elements, but returning `T&` is not supported; a reference to a list element (`r: T& = xs[i]`) holds a raw address and dangles if the list reallocates


---

## License

ULang++ is licensed under [Apache License, Version 2.0](LICENSE). See [NOTICE](NOTICE).
