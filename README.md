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
  - `--target freestanding-elf` builds a Multiboot 1+2 image for QEMU/GRUB with `kernel_main` entry point.
- **Language Features**:
  - Generics (`func identity[T](x: T) -> T`), function and operator overloading (`func +(a: Vec, b: Vec)`);
  - `const` and compile-time `constexpr`;
  - Deterministic resource management: `defer`, block-scoped destructors `func ~Foo(self: Foo)` and free-list allocator `mem.alloc` / `mem.free`;
  - Exceptions `try / catch / finally / throw` with destructor unwinding;
  - First-class function pointers (`f := bump; f()`).
- **Standard Library (`std/`)**: 85+ modules for cryptography, file operations, networking, compression, bare-metal drivers, and more.
- **Dynamic Linking (DLL)**: Win64 PE32+ DLL compilation (`--dll` / `-o *.dll`) with real exports, `.reloc`, `DllMain`, and module metadata.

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
| `build` | `ulang++ build [-o <out>] [--target <t>] [--arch <arch>] [--gui] [--dll] <file>` | Compiles .upp file to native exe/DLL/ELF |
| `run` | `ulang++ run <file>` | Compiles and executes .upp file |
| `check` | `ulang++ check <file>` | Runs typechecker and semantic diagnostics |
| `ir` | `ulang++ ir <file>` | Emits ULang++ Intermediate Representation |
| `parse` | `ulang++ parse <file>` | Parses and displays AST |
| `lex` | `ulang++ lex [--dump] <file>` | Tokenizes source code |
| `version` | `ulang++ version` | Displays compiler version |

### Building a kernel

```ulang
// kernel.upp
use std.cpu
use std.idt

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
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp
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
use std.io
use std.crypto
use std.json
use std.time
```

### Module Categories

**Bare-metal / Low-level:**
- `std.io` — VGA and Serial I/O
- `std.cpu` — CPU intrinsics
- `std.mem` — Memory management
- `std.idt` — Interrupt Descriptor Table
- `std.pic` — Programmable Interrupt Controller
- `std.pit` — Programmable Interval Timer
- `std.vga`, `std.serial`, `std.keyboard`, `std.pci` — Hardware drivers

**Cross-platform:**
- `std.time` — Time and sleep
- `std.crypto` — Cryptography (SHA-256, ChaCha20, AES, HMAC, PBKDF2, CSPRNG)
- `std.json` — JSON
- `std.string` — Strings
- `std.stdlib` — Standard functions
- `std.ctype` — Character classification

**Files and Filesystem:**
- `std.fs`, `std.files` — File operations
- `std.tempfile` — Temporary files

**Compression and Archives:**
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.bz2`, `std.lzma`, `std.zstd`

**Networking:**
- `std.net`, `std.socket`, `std.http`, `std.ssl`, `std.arp`, `std.ethernet`, `std.icmp`

**Data Formats:**
- `std.csv`, `std.ini`, `std.xml`, `std.html`, `std.marshal`

**Utilities:**
- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`

**And many more:** 85+ modules total.

---

## Target Platforms

### Platforms (--target)

- `windows/amd64` — PE32+ exe (default on Windows)
- `linux/amd64` — ELF64 (default on Linux)
- `freestanding-elf` — bare-metal kernel (Multiboot 1+2)
- `efi` — UEFI application
- `raw` / `bin` — raw binary

### Architectures (--arch)

- `x86_64` (default)
- `x86_32` / `i386`
- `arm64` / `aarch64`

### Compilation Examples

```bash
# Windows exe
ulang++ build main.upp

# Linux ELF
ulang++ build --target linux/amd64 main.upp

# Bare-metal kernel
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp

# UEFI application
ulang++ build --target efi -o BOOTX64.EFI boot.upp

# DLL
ulang++ build --dll -o mylib.dll mylib.upp

# GUI application
ulang++ build --gui -o app.exe main.upp
```

---

## Documentation

- [README_RU.md](README_RU.md) — overview in Russian
- [docs/language_EN.md](docs/language_EN.md) / [docs/language_RU.md](docs/language_RU.md) — language reference
- [docs/stdlib_EN.md](docs/stdlib_EN.md) / [docs/stdlib_RU.md](docs/stdlib_RU.md) — standard library
- [docs/cli_EN.md](docs/cli_EN.md) / [docs/cli_RU.md](docs/cli_RU.md) — CLI guide
- [docs/os_dev_EN.md](docs/os_dev_EN.md) — bare-metal development details

---

## Current Limitations

Currently NOT implemented:
- Separate linker (no object files, symbol tables, relocations)
- Mark-sweep GC (exists in runtime/ but not linked)
- Green-thread scheduler (exists but not linked)
- Value semantics (`T&` references)
- Coroutines/atomics (beyond basic async/await)
- Bare-metal: no IDT handler dispatch, preemptive scheduling, virtual memory, real filesystems, syscalls, user mode (ring 3)
- `float` values in `println()`

---

## License

ULang++ is licensed under [Apache License, Version 2.0](LICENSE). See [NOTICE](NOTICE).
