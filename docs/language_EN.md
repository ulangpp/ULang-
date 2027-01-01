# ULang++ Language Specification

[English](language_EN.md) | [Русский](language_RU.md)

ULang++ is a statically-typed systems programming language with a native AOT compiler written in C++17. It compiles `.upp` sources directly to PE32+ (Windows `.exe`/`.dll`), ELF32/ELF64 (Linux executables and shared objects), UEFI applications, and freestanding/Multiboot kernels. No external linker, CRT, or libc is required.

This document reflects the current compiler in `compiler/src/`. The current version is **2.4.4**.

---

## 1. Program Structure

A ULang++ source file contains declarations and statements. Blocks use curly braces `{ ... }` only; Python-style colon/indentation blocks are not supported. Statements are separated by newlines. Both trailing and empty `;` statements are rejected by the parser.

```ulang
#include <std.math>

func area(r: float) -> float {
    return math.PI * r * r
}

func main() {
    println("Area: " + string(area(2.0)))
}
```

Comments:
- Single-line: `// comment`
- Multi-line: `/* comment */`

---

## 2. Variables and Types

### Declarations

```ulang
x: int = 42
y: float = 3.14
name: string = "ULang++"
flag: bool = true

value := 100            // inferred int
msg := "hello"          // inferred string
items := [1, 2, 3]      // list[int]
x = 50                  // assignment; the static type does not change

const MAX_SIZE: int = 100
constexpr BUFFER_SIZE: int = 1024 * 8   // compile-time constant
```

`const` is enforced by the typechecker. `constexpr` evaluates literals, arithmetic, and shifts at compile time and rejects non-constant initializers.

### Built-in Types

| Type | Description |
|---|---|
| `int` | 64-bit signed integer |
| `float` | floating-point number (IEEE 754 double) |
| `u32`, `u64`, `uint` | unsigned integer aliases used by FFI and standard-library signatures |
| `string` | UTF-8 string with length |
| `bool` | `true` / `false` |
| `null` | null value / absence of value |
| `list[T]` | dynamic array; passed by reference |
| `map[K, V]` | associative map |
| `blob` | binary data |
| `secret` | secret-marked value |
| `json` | dynamic JSON value |
| `error` | error value produced by `err()` / errors |
| `FileHandle` | file handle type |
| `func` / function type | first-class function value |
| `T&` | reference to a local, parameter, or list element |
| `T?` | nullable shorthand |
| `T \| U` | union / nullable type |

`list[T]` elements are mutable through function parameters (reference semantics). `T&` supports references to locals, parameters, and list elements; returning `T&` is not supported, and a reference to a list element dangles if the list reallocates.

### Literals and Strings

- Integers: decimal, `0x` hex, `0b` binary, `0o` octal, and `_` digit separators.
- Floats: decimal fractions and exponents; duration suffixes such as `ms` are accepted in timeout expressions.
- Strings: single or double quotes, triple-quoted multiline strings, raw strings with `r"..."` or backticks `` `...` ``.
- F-strings: `f"Hello, {name}! {{literal brace}}"` — expressions in `{}` are converted with `string(...)`; use `{{` and `}}` for literal braces.

```ulang
name := "World"
println(f"Hello, {name}!")
```

---

## 3. Structs, Classes, and Enums

```ulang
struct Point {
    x: int
    y: int = 0
}

p := Point(10, 20)
println(p.x)
```

Classes support fields, methods, and single inheritance with `extends`:

```ulang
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

dog := Dog("Buddy")
println(dog.speak())
```

Enums:

```ulang
enum Color { Red, Green, Blue }
c := Color.Red
```

Destructors run when a local value leaves its lexical block or on `return`:

```ulang
struct Buffer {
    data: int | null = null

    func ~Buffer(self: Buffer) {
        if self.data != null {
            mem.free(self.data)
        }
    }
}
```

`defer expr` schedules cleanup on every return path of the current function.

---

## 4. Functions

```ulang
func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string, prefix: string = "Hello") -> string {
    return prefix + ", " + name
}

pub func exported_func() -> int {
    return 42
}
```

### Generics

Generics are monomorphized at each call site:

```ulang
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string
```

### Overloading

Functions can be overloaded by parameter types, and operators can be overloaded with a function named after the operator:

```ulang
func process(x: int) -> string { return "int: " + string(x) }
func process(x: string) -> string { return "string: " + x }

func +(a: Vec, b: Vec) -> Vec { /* ... */ }
```

### Function Values and Lambdas

Functions are first-class values:

```ulang
func add(a: int, b: int) -> int { return a + b }

f := add
result := f(10, 20)
```

Lambdas use pipe syntax with an expression body:

```ulang
double := |n: int| n * 2
println(double(21))

identity := |value| value
println(identity("text"))
```

Lambda parameters may have explicit types or infer their types from context.

### Call Arguments

Arguments may be positional, named (`name = value`), or FFI-typed (`arg: Type = value`) when calling external functions:

```ulang
greet("Bob", prefix = "Hi")
extern_call(x: u32 = value)
```

---

## 5. Control Flow

`else if` is not a keyword sequence; use `elif`.

```ulang
if score >= 90 {
    println("Excellent")
} elif score >= 75 {
    println("Good")
} else {
    println("Satisfactory")
}
```

Loops:

```ulang
for i in 1..10 { println(i) }      // half-open [1, 10)
for i in 1..=10 { println(i) }     // inclusive [1, 10]
for item in items { println(item) }
foreach item in items { println(item) }

while condition { /* ... */ }
loop { if done { break } }
for i in 0..10 {
    if i == 5 { continue }
}
```

Pattern matching uses `case` and `else` (NOT `pattern =>`):

```ulang
match c {
    case Color.Red {
        println("Red")
    }
    case Color.Green {
        println("Green")
    }
    else {
        println("Other")
    }
}
```

---

## 6. Operators and Expressions

- Arithmetic: `+`, `-`, `*`, `/`, `%`, `**`
- Comparison: `==`, `===`, `!=`, `<`, `<=`, `>`, `>=`
  - `==` performs value/equality comparison (with special structural handling for strings and lists); `===` is currently lowered the same way in most cases and is not a separate reference-identity operator.
- Logical: `and`, `or`, `not`
- Bitwise: `&`, `|`, `^`, `~`, `<<`, `>>`
- Ranges: `..` (half-open), `..=` (inclusive)
- Union types: `T | U`
- Pipes: `value |> func` chains a value into a function
- Stream/file operators: `expr >> path` (append write), `expr >! path` (overwrite), `expr >>> var` (capture output to variable)
- Error capture: `call() ?>>> errVar`, `call() ?>> valueOrErr`
- Timeout form: expression followed by a duration value (for example `call() 500ms`) is parsed as a timeout expression
- Foreground/background blocks: `@ba { ... }`, `@threads(N) { ... }`, and `tx { ... }` transaction blocks

`==`/`===` compare strings and lists structurally in the lowering path; for custom values they use the normal equality operation. There is no `!==` token.

---

## 7. Error Handling

### Error values and capture

```ulang
err("Error message", code=1)

func safe_div(a: int, b: int) -> int {
    if b == 0 {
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

### Try / Catch / Finally / Throw

```ulang
try {
    // code that may fail
} catch (e) {
    // handle error; typed form: catch (e: SomeType)
} finally {
    // always runs
}

func validate(x: int) {
    if x < 0 {
        throw "x must be positive"
    }
}
```

A `throw` with no active `try` / `?>>>`, a failed `assert`, and out-of-bounds access terminate the program with a message and exit code 1. `catch (e: Type)` filters by the static type of the thrown value. Rethrowing and multiple sequential typed handlers are not supported yet.

---

## 8. Modules and Imports

Both `#include` and `use`/`import` styles are supported:

```ulang
#include <std.math>
#include <std.crypto>
#include <std.json>

// optional alias
#include <std.path> as p

// angle includes without std. resolve to std.<name> when available: <io> -> std.io
#include <io>

// relative source file
#include <./local_module.upp>

// modern form with symbol list / alias
use std.string
use std.io as io
```

`pub` declarations are exported from modules and shared libraries. Non-`pub` declarations are private to the module. `pub func`, `pub struct`, `pub class`, `pub const` and similar forms are supported.

Hardware and OS modules live in their own namespaces:
- `std.*` — portable modules in `std/`
- `sys.*` — OS modules in `sys/` (`sys.fs`, `sys.os`, `sys.environ`, `sys.errno`, `sys.signal`, `sys.mmap`, `sys.time`, `sys.threading`, `sys.multiprocessing`, `sys.udll`, `sys.win32`)
- `hw.*` — hardware modules in `hw/` (`hw.idt`, `hw.pic`, `hw.pit`, `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci`, `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3`)

Compatibility remaps: `std.threading` and `std.multiprocessing` resolve to `sys.*` source files. Other `sys.*` and `hw.*` modules require their own namespace.

---

## 9. Built-in Functions

### I/O
- `print(...)` — output without newline
- `println(...)` — output with newline (supports strings, ints, floats, and values converted to string)
- `input(prompt?)` — console input
- `console(...)` — console/terminal helper

### Strings and Conversions
- `len(x)` — length of string/list
- `string(x)` — convert to string
- `int(x)` — convert to int
- `float(x)` — convert to float

### Collections
- `len(list)`, `append(list, elem)`, `push(list, elem)`, `pop(list)`

### Math and System
- `abs(x)`, `min(a, b)`, `max(a, b)`
- `sleep(ms)`, `exit(code)`, `assert(cond)`

The compiler also exposes `__async_*` helpers used by async lowering and native helpers such as `__native_*` in the builtin signature table.

---

## 10. Decorators and Compiler Attributes

Decorators use `@name` or `@name(arg)`. The compiler recognizes these attributes:

| Attribute | Targets | Meaning |
|---|---|---|
| `@inline` / `@always_inline` | function | prefer inlining |
| `@noinline` | function | inhibit inlining |
| `@hot` | function | increase inline budget |
| `@cold` | function | mark cold and inhibit inlining |
| `@packed` | struct, class | packed struct layout (enforced for structs) |
| `@align(N)` | function, struct, class, variable | alignment; power of two from 1 to 65536 (function entry padding) |
| `@section("name")` | function, variable | metadata section name |
| `@link_name("name")` | function, variable | metadata/link symbol name |
| `@deprecated` / `@deprecated("reason")` | any declaration | emit a warning at use sites |

Unknown decorators are ignored. `@inline` together with `@noinline` produces a diagnostic. Attribute validation emits warnings for invalid arguments or targets; invalid values are skipped.

```ulang
@inline
func fast_path(x: int) -> int {
    return x + 1
}

@deprecated("use new_api")
func old_func() -> int {
    return 0
}

@packed
struct Header {
    tag: u32
    len: u32
}
```

---

## 11. Headerless FFI with `@extern`

`@extern("library")` as a standalone directive enables implicit FFI declarations for unresolved calls that follow it (until the end of the containing scope/program):

```ulang
@extern("libm.so.6")
func use_math(x: float) -> int {
    // any unresolved call is synthesized as an external import from libm.so.6
    return (int)some_libm_function(x)
}
```

- The parser recognizes a standalone `@extern("lib")` as an `ExternDirectiveStatement` when the next token does not start a declaration. As a declaration decorator it applies to that declaration.
- The typechecker auto-synthesizes an `isExternDll` function for unresolved calls while an active extern library is present. Argument types come from the call arguments; omitted/unknown argument types convert with a warning (`implicit FFI conversion of argument N ...`). The return type comes from context or defaults to `int` (64-bit).
- Lowering emits `externImports` entries (`dllName`, `exportName`); the PE and ELF writers create imports/relocations. No body is required or emitted for the synthesized external.
- Call arguments can be FFI-typed: `f(x: u32 = value)`.
- The x64 backend passes `float`/`f64` arguments in XMM registers and moves external `f64` results from XMM0 to RAX.

---

## 12. Dunder Constants and Metadata

The following identifiers are compiler-provided globals:

| Name | Type | Meaning |
|---|---|---|
| `__file__` | `string` | source file path |
| `__dir__` | `string` | source file directory |
| `__dirname__` | `string` | directory name |
| `__name__` | `string` | module/program name |
| `__version__` | `string` | compiler version (`2.4.4`) |
| `__line__` | `int` | current source line |
| `__column__` | `int` | current source column |
| `__os__` | `string` | target OS (`windows`, `linux`, ...) |
| `__arch__` | `string` | target architecture |
| `__exe__` | `string` | output executable path |
| `__argv__` | `list[string]` | command-line arguments |
| `__compiled__` | `bool` | compiled-mode flag |

`__line__` and `__column__` are resolved positionally at the use site. Names of the form `__...__` are reserved.

---

## 13. Async, Concurrency, and Interfaces

### Async / Await

The compiler supports `async func`, `await`, `__async_spawn`, `__async_await`, `__async_task_id`, `__async_sleep_ms`, `__async_yield`, `__async_wait_all`, and `Future[T]`. Lowering emits async spawn/await/cancel/is-done/sleep operations and the x64 backend has runtime helpers and a cooperative scheduler. `std.asyncio` exposes task/channel/mutex/event-loop APIs.

### Background blocks

```ulang
@ba {
    // isolated background task; optional timeout/memory options
}

@threads(4) {
    // managed worker pool
}

tx {
    // transaction block
}
```

### Interfaces

Interfaces and traits are parsed and have type-level assignability checks, but member/method dispatch through an interface-typed value is not fully implemented in the typechecker and lowerer. Prefer structs, classes, or function pointers in production code.

---

## 14. Compilation Targets and Backends

Target strings are matched by substring in the CLI:

**Hosted (standard library available):**
- `windows/amd64` — PE32+ exe (default on Windows)
- `windows/arm64` — PE32+ exe for Windows ARM64
- `linux/amd64` — ELF64 (default on Linux)
- `linux/arm64` — ELF64 for Linux ARM64
- `windows/amd64/dll`, `linux/amd64/so`, or an output name ending in `.dll`/`.so` enables shared-library output

**Bare-metal / OS development:**
- `linux/amd64/multiboot` / `windows/amd64/multiboot` — currently reaches the normal ELF/PE path unless the target also contains `freestanding`/`baremetal`/`kernel`; the freestanding x86-64 path (`*/amd64/freestanding`) calls `linkMultibootELF`
- `linux/arm64/freestanding` / `windows/arm64/freestanding` — freestanding ARM64 ELF
- `raw`/`bin` suffix only produces a raw binary inside the freestanding branch

**UEFI firmware:**
- `*/amd64/efi` (or target containing `efi`/`uefi`) — UEFI application (x86_64)
- `*/arm64/efi` — UEFI application (ARM64)

**Architectures (`--arch`):**
- `x86_64` (default)
- `x86_32` / `i386` (32-bit x86; Linux/ELF output only in this path)
- `arm64` / `aarch64`

**Shared libraries:**
```bash
ulang++ build --dll -o mylib.dll mylib.upp
ulang++ build --dll -o mylib.so mylib.upp
```

There are no `--efi`, `--multiboot`, or `--freestanding` flags; use `--target`.

---

## 15. Bare-metal Development

```ulang
#include <std.cpu>
#include <std.mem>
#include <hw.idt>

func kernel_main() {
    println("Hello from ring 0")
    cpu.cli()
    cpu.hlt()
}
```

Build commands (the `multiboot` target is what `os_dev_EN.md` describes for the boot image):

```bash
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

Supported intrinsics (`std.cpu`):
- `cpu.cli()`, `cpu.sti()`, `cpu.hlt()`, `cpu.pause()`
- `cpu.in8(port)`, `cpu.in16(port)`, `cpu.in32(port)`
- `cpu.out8(port, val)`, `cpu.out16(port, val)`, `cpu.out32(port, val)`
- `cpu.read_cr0()`, `cpu.write_cr0(val)`, `cpu.read_cr2()`, `cpu.read_cr3()`, `cpu.write_cr3(val)`, `cpu.read_cr4()`, `cpu.write_cr4(val)`
- `cpu.invlpg(addr)`, `cpu.wrmsr(msr, val)`, `cpu.rdmsr(msr)`, `cpu.cpuid(eax, ecx)`, `cpu.cpuid_eax/ebx/ecx/edx(eax, ecx)`, `cpu.lidt(addr)`, `cpu.lgdt(addr)`, `cpu.ltr(sel)`, `cpu.iret()`, `cpu.eret()`
- `cpu.wfi()`, `cpu.swapgs()`, `cpu.sysretq()`, `cpu.rdtsc()`, `cpu.ud2()`, `cpu.syscall(...)`
- `cpu.atomic_load(addr)`, `cpu.atomic_store(addr, val)`, `cpu.atomic_add(addr, val)`, `cpu.atomic_cas(addr, old, new)`
- ARM64: `cpu.dsb()`, `cpu.dmb()`, `cpu.isb()`, `cpu.mfence()`, `cpu.wfe()`, `cpu.sev()`
- ARM64 system registers: `cpu.read_vbar_el1()`, `cpu.write_vbar_el1(val)`, `cpu.read_ttbr0_el1()`, `cpu.write_ttbr0_el1(val)`, `cpu.read_ttbr1_el1()`, `cpu.write_ttbr1_el1(val)`, `cpu.read_sctlr_el1()`, `cpu.write_sctlr_el1(val)`, `cpu.read_tcr_el1()`, `cpu.write_tcr_el1(val)`, `cpu.read_mair_el1()`, `cpu.write_mair_el1(val)`, `cpu.read_elr_el1()`, `cpu.write_elr_el1(val)`, `cpu.read_spsr_el1()`, `cpu.write_spsr_el1(val)`, `cpu.read_esr_el1()`, `cpu.read_far_el1()`, `cpu.read_sp()`, `cpu.write_sp(val)`
- Userspace transition: `cpu.enter_userspace(rip, rsp, rflags, cs, ss)`
- Interrupt/syscall stubs: `cpu.isr_stub(handler, vector)`, `cpu.syscall_stub(handler, vector)`

Hardware helper modules live under `hw.*`: `hw.idt`, `hw.pic`, `hw.pit`, `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci`, `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3`.

---

## 16. Limitations

Currently NOT implemented or only partial:
- Separate linker (no object files, symbol tables, relocations; direct container writers only)
- Mark-sweep GC (host runtime helpers are not linked into generated programs)
- Value semantics beyond `T&` references; returning `T&` is unsupported
- Full interface/trait dynamic dispatch (parsed and type-checked, member access not fully implemented)
- Rethrowing and multiple sequential typed catch handlers
- Bare-metal: no full IDT handler dispatch, preemptive scheduler, virtual-memory manager, real filesystems, or syscall runtime in the boot image; Ring 3 entry exists via `cpu.enter_userspace`
- SIMD vectorization is only emitted by the IR optimizer for x86-64; ARM64 and x86-32 backends do not implement SIMD ops
- `sys.signal` functions are currently no-op stubs
- Attribute metadata `@section` / `@link_name` is parsed and stored but not yet consumed by all linkers/codegen paths
- Compression modules `std.bz2`, `std.lzma`, and `std.zstd` use custom limited formats/wrappers, not full bzip2/LZMA/Zstandard implementations
- Some `std.*` built-in entries are typechecker signatures only and are not lowered to native implementations

---

## 17. Complete Example

```ulang
#include <std.math>

struct Counter {
    value: int = 0

    func increment(self: Counter) {
        self.value = self.value + 1
    }
}

func area(r: float) -> float {
    return math.PI * r * r
}

func main() {
    counter := Counter()
    for i in 0..10 {
        counter.increment()
    }
    println("Counter: " + string(counter.value))
    println("Circle area: " + string(area(5.0)))
}
```

---

## 18. Ring 3 (User Mode)

Hosted ULang++ programs run in Ring 3 under the OS. The Ring 3 facade lives in `hw/ring3.upp` and is imported as `hw.ring3`; it wraps `sys.*` facilities, `std.env`, `sys.fs`, `std.process`, `sys.multiprocessing`, `sys.threading`, and `sys.time`:

```ulang
#include <hw.ring3>

func main() {
    println("PID: " + string(ring3.getpid()))
    println("CPUs: " + string(ring3.process_cpu_count()))
    println("cwd: " + ring3.get_working_dir())

    path := ring3.join_path(ring3.get_working_dir(), "ring3_demo.txt")
    _ := ring3.write_file(path, "hello from ring 3")
    println("size: " + string(ring3.file_size(path)))
    println("read: " + ring3.read_file(path))

    println("thread: " + string(ring3.thread_current_id()))
    ring3.sleep_ms(1)
}
```

Main function groups:
- **Process:** `ring3.getpid()`, `ring3.exit_process(code)`, `ring3.process_spawn(cmd)`, `ring3.process_alive(p)`, `ring3.process_join(p)`, `ring3.process_terminate(p)`, `ring3.process_cpu_count()`
- **Environment:** `ring3.getenv(name)`, `ring3.setenv(name, value)`, `ring3.get_working_dir()`
- **Filesystem:** `ring3.exists`, `ring3.is_file`, `ring3.is_dir`, `ring3.listdir`, `ring3.file_size`, `ring3.read_file`, `ring3.write_file`, `ring3.join_path`, `ring3.parent_dir`
- **Threads & time:** `ring3.thread_current_id()`, `ring3.thread_yield()`, `ring3.thread_spawn(entry, arg)`, `ring3.thread_join(t)`, `ring3.thread_is_finished(t)`, `ring3.sleep_ms(ms)`, `ring3.uptime_ms()`

In a bare-metal kernel the Ring 0 → Ring 3 transition is performed by `cpu.enter_userspace(rip, rsp, rflags, cs, ss)` (`iretq` with user-mode selectors). `hw.ring3` is not available inside the kernel — it targets a program already started by the OS.
