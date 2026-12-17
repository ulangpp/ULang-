# ULang++ 2.4.4 Complete Language & Architecture Specification (LLM Reference)

> **Target Audience: Large Language Models (LLMs), AI code assistants, compiler engineers.**
> **Language Name:** ULang++ (version 2.4.4)
> **Repository:** https://github.com/ulangpp/ULang-
> **Primary Executable:** `u++` (alias `ulang++`)
> **Source File Extension:** `.upp`
> **Dynamic Library Extension:** `.dll` (PE x64 on Windows) / `.so` (ELF on Linux)
> **Default Custom Libs Location:** `ProgramData/ULangLibs/libs/` (Windows) or `/var/lib/ULangLibs/libs/` (Linux)

---

## 1. Quick Syntax & Grammar Cheat Sheet for Code Generation

### 1.1 Program Entry & Statements
- Files have `.upp` extension.
- Functions are declared using `func name(params) -> returnType { body }` or `pub func ...` for module exports.
- Top-level executable scripts can have loose statements or a `func main()`.
- Variables are declared with `:=` (type-inferred assignment) or assigned with `=`.
- Dynamic and loose equality (`==` for structural/value comparison, `===` for strict reference/identity equality).

### 1.2 Primitive Types
- `int` (64-bit signed integer)
- `float` (floating-point number)
- `string` (UTF-8 immutable byte slice with length)
- `bool` (`true`, `false`)
- `null` (absence of value)
- `list[T]` (resizable dynamic array)
- `map[K, V]` (hash map)
- `void` (unit / no value)

### 1.3 Control Flow
- `if condition { ... } else if condition { ... } else { ... }`
- `while condition { ... }`
- `loop { ... break ... }`
- `for item in collection { ... }`
- `for i in 1..=10 { }` (inclusive range) or `1..10` (half-open)
- Pattern matching: `match val { pattern => { ... }, _ => { ... } }`

### 1.4 Module System & Imports
- `#include <std.io>` - Automatically searches adjacent compiler `result/` and system `ULangLibs` directories.
- `#include <mymodule>` - Imports `mymodule.upp` in the local directory or custom library path.
- `#include <./relative/path/mod.upp>` - Explicit relative path.

### 1.5 Low-Level Bare-Metal & OS Development Features
- `std.cpu`: `cpu.in8(port)`, `cpu.out8(port, val)`, `cpu.cli()`, `cpu.sti()`, `cpu.hlt()`.
- `std.mem`: `mem.read_u8(addr, offset)`, `mem.write_u8(addr, offset, val)`.
- VGA buffer base: `0xB8000` (753664). COM1 base port: `0x3F8` (1016).

---

## 2. CLI Toolchain Reference (`u++` / `ulang++`)

```bash
ulang++ build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] [--gui] [--dll] [--static-std] <file.upp>
ulang++ run <file.upp>
ulang++ check <file.upp>
ulang++ parse <file.upp>
ulang++ lex [--dump] <file.upp>
ulang++ ir <file.upp>
ulang++ lib <cmd> [options]    # delegated to external 'ulang-lib' tool
ulang++ version
ulang++ --help-all             # show detailed help for all commands and options
```

### Build Targets
**Hosted (with standard library):**
- `windows/amd64` (default on Windows)
- `windows/arm64` (Windows ARM64)
- `linux/amd64` (default on Linux)
- `linux/arm64` (Linux ARM64)

**Bare-metal / OS Development:**
- `windows/amd64/multiboot` / `linux/amd64/multiboot` (Multiboot 1+2 kernel, x86_64)
- `windows/arm64/multiboot` / `linux/arm64/multiboot` (Multiboot kernel, ARM64)
- `windows/amd64/freestanding` / `linux/amd64/freestanding` (Freestanding, no stdlib/CRT, x86_64)
- `windows/arm64/freestanding` / `linux/arm64/freestanding` (Freestanding, ARM64)

**UEFI Firmware:**
- `windows/amd64/efi` / `linux/amd64/efi` (UEFI application, x86_64)
- `windows/arm64/efi` / `linux/arm64/efi` (UEFI application, ARM64)

**Raw Binary:**
- `raw` / `bin` (raw binary, architecture from `--arch`)

- DLL/Shared library with `--dll` or `-o *.dll` / `-o *.so`

### Architectures
- `x86_64` (default)
- `x86_32` / `i386`
- `arm64` / `aarch64`

---

## 3. Language Features (ACTUALLY IMPLEMENTED)

### Working Features
- ✅ Static typing with type inference
- ✅ Union types (`int | string | null`)
- ✅ Structs with default values
- ✅ Class inheritance with method overriding
- ✅ Generics (monomorphized at call sites)
- ✅ Function overloading
- ✅ Operator overloading (`func +(a: Vec, b: Vec)`)
- ✅ Destructors (`func ~Foo(self: Foo)`)
- ✅ Defer statements
- ✅ Error handling with `err()`, `?>>>`, `try/catch/finally`, `throw`
- ✅ Match expressions
- ✅ Enums
- ✅ Interfaces (declarative)
- ✅ Decorators
- ✅ Const/constexpr
- ✅ Public/private visibility
- ✅ Module system with `#include <module>`
- ✅ All standard control flow (if/elif/else, while, for, loop)
- ✅ Break/continue
- ✅ Lambda functions
- ✅ Assert statements

### Partial/Stub Implementation
- ⚠️ `std.math` - Defined in builtins_table.cpp but NO .upp file exists. Use your own constants/functions.
- ⚠️ Many stdlib modules - Defined in builtins_table with signatures but may be stubs.
- ⚠️ AI/ML features - Type signatures exist but unclear if actual integration works.

### Not Working / Missing
- ❌ Garbage collection (mark-sweep GC exists in runtime/ but not linked)
- ❌ Green-thread scheduler (exists but not linked)
- ❌ Real filesystems (bare-metal)
- ⚠️ Ring 3: `std.ring3` covers hosted user-mode programs (process, threads, env, files); bare-metal user-mode entry exists via `cpu.enter_userspace`, but there is no syscall/ISR runtime
- ❌ Separate object files/relocations
- ❌ Value semantics (`T&` references)
- ❌ Coroutines/atomics (beyond basic atomics in `std.cpu`)
- ❌ `float` values in `println()`
- ⚠️ **async/await**: syntax exists and IR ops defined, but codegen is stubbed (returns task ID only); full async runtime not implemented
- ⚠️ **Interfaces**: declared in parser/AST but not fully implemented in typechecker

---

## 4. Standard Library Modules (85+ modules)

### Bare-metal / Low-level (with .upp files)
- `std.io` - VGA console, serial port I/O
- `std.cpu` - x86/ARM intrinsics (cli, sti, hlt, pause, in/out, cr0, lidt, iret, etc.)
- `std.mem` - Memory allocation (bump allocator), read/write
- `std.string` - strlen, strcmp, memcpy, memset (C-style)
- `std.fmt` - Hex formatting
- `std.stdlib` - abs, atoi, rand, srand
- `std.ctype` - is_digit, is_alpha, etc.
- `std.idt` - Interrupt Descriptor Table
- `std.pic` - Programmable Interrupt Controller
- `std.pit` - Programmable Interval Timer
- `std.vga`, `std.serial`, `std.keyboard`, `std.pci` - Hardware primitives
- `std.fat32`, `std.iso9660`, `std.elf_loader` - Header parsers only

### Cross-platform (via native DLL loading)
- `std.time` - time_ms, monotonic_us/ns, sleep_ms
- `std.fs` - File operations via Win32/POSIX
- `std.crypto` - SHA-256, HMAC, RC4, ChaCha20, base64, hex, CSPRNG
- `std.json` - JSON parsing, serialization, field extraction
- `std.csv` - CSV parsing
- `std.ini` - INI parsing
- `std.base64` - Base64 encode/decode
- `std.bytes` - Byte operations
- `std.random` - Random number generation
- `std.tempfile` - Temporary file operations
- `std.os` - OS operations
- `std.ring3` - Ring 3 user-mode facade (process, threads, env, files, time)
- `std.environ` - Environment variables
- `std.system` - System operations
- `std.libpath` - Library path operations
- `std.files` - File operations

### Compression/Archives
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.bz2`, `std.lzma`, `std.zstd`

### Networking
- `std.net`, `std.socket`, `std.http`, `std.ssl`, `std.arp`, `std.ethernet`, `std.icmp`

### Data Structures
- `std.heap`, `std.queue`, `std.rbtree`, `std.ringbuf`, `std.cache`, `std.itertools`

### Utilities
- `std.argparse`, `std.logging`, `std.testing`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.xml`, `std.html`, `std.email`, `std.datetime`, `std.path`, `std.marshal`, `std.mmap`, `std.functools`, `std.fractions`, `std.statistics`, `std.colorsys`, `std.unicodedata`, `std.endian`, `std.errno`, `std.signal`, `std.udll`, `std.hmac`, `std.secrets`, `std.multiprocessing`, `std.threading`, `std.asyncio`, `std.sqlite3`, `std.urllib2`, `std.netrc`, `std.numulang`, `std.bitmap`, `std.wave`, `std.curses`, `std.sched`

### Builtin/Stub Modules (in builtins_table.cpp only)
These have type signatures but may not have actual implementations:
- `std.math` - PI, E, sin, cos, sqrt, etc. (NO .upp file exists!)
- `std.libtorch` - PyTorch integration (AI/ML)
- `std.audio` - Audio processing
- `std.gui` - GUI operations
- `std.image` - Image processing
- `std.db` - Database operations
- `std.devices` - Device operations
- `std.embed` - Embedded resources
- `std.encoding` - Text encoding
- `std.ffi` - Foreign Function Interface
- `std.formats` - Format parsers
- `std.http` - HTTP (has both .upp and builtin)
- `std.metrics` - Metrics/prometheus
- `std.mtproto` - Telegram protocol
- `std.compress` - Compression (duplicate of individual modules)
- `std.list` - List operations (builtin, but list is a primitive type)
- `std.map` - Map operations (builtin, but map is a primitive type)
- `std.log` - Logging (has both .upp and builtin)

---

## 5. Built-in Functions (No Import Required)

### I/O
- `print(...)` - output without newline
- `println(...)` - output with newline
- `input(prompt?)` - console input

### Strings and Types
- `len(x)` - length
- `string(x)` - convert to string
- `int(x)` - convert to int
- `float(x)` - convert to float
- `bool(x)` - convert to bool

### Collections
- `append(list, elem)` - append element
- `push(list, elem)` - push to end
- `pop(list)` - pop last element
- `keys(map)` - map keys
- `values(map)` - map values

### Math
- `abs(x)` - absolute value
- `min(a, b)` - minimum
- `max(a, b)` - maximum

### System
- `sleep(ms)` - sleep
- `exit(code)` - exit

---

## 6. Example Code

### Hello World
```ulang
func main() {
    println("Hello from ULang++!")
}
```

### Bare-metal Kernel
```ulang
#include <std.cpu>
#include <std.idt>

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

### Generics
```ulang
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string
```

### Error Handling
```ulang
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
```

---

## 7. Key Differences from the Previous (Incorrect) Documentation

### What was documented but DOES NOT exist:
- ❌ Bytecode VM with JIT acceleration
- ❌ Dynamic type `json`
- ❌ Async/await (syntax exists but basic implementation only)
- ❌ Capability-based sandboxing with `--allow-read`, `--allow-net` flags
- ❌ Pipeline operators `>>`, `>!`, `>>>` (for files - some syntax exists but not fully implemented)
- ❌ Background execution `@ba`, `@threads`
- ❌ Commands: `dll`, `test`, `fmt`, `repl`, `lsp`, `init`, `targets`, `build-runtimes`
- ❌ Zero-import sandbox system

### What IS actually implemented:
- ✅ AOT C++ compiler to native binaries
- ✅ Bare-metal OS development with Ring-0 intrinsics
- ✅ Generics, overloading, destructors, defer
- ✅ Cross-platform stdlib via native DLL/so loading
- ✅ Real cryptography (SHA-256, ChaCha20, etc.)
- ✅ DLL compilation with exports
- ✅ UEFI application support

---

## 8. Verification

Always verify against actual .upp files in the `std/` directory before using stdlib modules. Some modules are just type stubs in builtins_table.cpp without implementations.

For the most accurate information, refer to:
- `compiler/src/cli/main.cpp` - Real CLI commands
- `std/*.upp` - Actual stdlib implementations
- `examples/*.upp` - Working code examples
- `compiler/tests/corpus.txt` - Test files that compile
