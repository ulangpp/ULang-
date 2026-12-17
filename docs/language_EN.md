# ULang++ Language Specification

[English](language_EN.md) | [Русский](language_RU.md)

ULang++ is a statically-typed systems programming language with a native AOT compiler written in C++. It supports bare-metal OS development, native binary compilation (PE32+, ELF32/ELF64, UEFI), and includes a built-in standard library.

---

## 1. Program Structure

A ULang++ program consists of statements. The language supports two block syntaxes:
- Curly braces: `{ ... }`
- Indentation with colon: `:` + 4 spaces (Python-like)

### Examples

```ulang
#include <std.math>

// Brace syntax
func area(r: float) -> float {
    return math.PI * r * r
}

// Indentation syntax
func greeting(name: string):
    if len(name) == 0:
        println("Hello, Guest!")
    else:
        println("Hello, " + name + "!")
```

### Comments
- Single-line: `// comment`
- Multi-line: `/* comment */`

---

## 2. Variables and Types

### Variable Declaration

```ulang
// Explicit type annotation
x: int = 42
y: float = 3.14
name: string = "ULang++"
flag: bool = true

// Type inference (:=)
value := 100           // int
msg := "hello"         // string
items := [1, 2, 3]     // list[int]

// Assignment (doesn't change type)
x = 50
```

### Built-in Types

- `int` — 64-bit integer
- `float` — floating-point number
- `string` — UTF-8 string
- `bool` — boolean value (`true`, `false`)
- `null` — absence of value
- `list[T]` — dynamic array (e.g., `list[int]`)
- `map[K, V]` — associative array (e.g., `map[string, int]`)
- `func` — function type

### Union Types

```ulang
// Variable can be int or string
data: int | string = "text"

// Nullable type
value: int | null = null
```

### Const and Constexpr

```ulang
// Constant (cannot be reassigned)
const MAX_SIZE: int = 100

// Compile-time constant (evaluated at compilation)
constexpr BUFFER_SIZE: int = 1024 * 8
```

---

## 3. Structs and Classes

### Structs

```ulang
struct Point {
    x: int
    y: int = 0
}

p := Point(10, 20)
println(p.x)
```

### Classes and Inheritance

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

### Destructors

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

---

## 4. Functions

### Function Declaration

```ulang
// Simple function
func add(a: int, b: int) -> int {
    return a + b
}

// Function with default parameter
func greet(name: string, prefix: string = "Hello") -> string {
    return prefix + ", " + name
}

// Public function (exported from module)
pub func public_func() -> int {
    return 42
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

### Function Overloading

```ulang
func process(x: int) -> string {
    return "int: " + string(x)
}

func process(x: string) -> string {
    return "string: " + x
}
```

### Function Pointers

```ulang
func add(a: int, b: int) -> int {
    return a + b
}

f := add
result := f(10, 20)
```

---

## 5. Control Flow

### If / Elif / Else

```ulang
if score >= 90 {
    println("Excellent")
} elif score >= 75 {
    println("Good")
} else {
    println("Satisfactory")
}
```

### Loops

```ulang
// For with half-open range [1, 10)
for i in 1..10 {
    println(i)
}

// For with inclusive range [1, 10]
for i in 1..=10 {
    println(i)
}

// For over collection
items := ["a", "b", "c"]
for item in items {
    println(item)
}

// While
while condition {
    // ...
}

// Loop (infinite)
loop {
    if should_break {
        break
    }
}

// Continue
for i in 0..10 {
    if i == 5 {
        continue
    }
    println(i)
}
```

### Match

```ulang
enum Color {
    Red,
    Green,
    Blue
}

c := Color.Red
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

## 6. Operators

### Arithmetic
- `+`, `-`, `*`, `/`, `%` (modulo)
- `**` (power)

### Comparison
- `==` — structural equality
- `===` — strict equality (identity)
- `!=`, `<`, `<=`, `>`, `>=`

### Logical
- `and`, `or`, `not`

### Bitwise
- `&`, `|`, `^`, `~`, `<<`, `>>`

### Other
- `..` — half-open range `[a, b)`
- `..=` — inclusive range `[a, b]`
- `|` — union types

---

## 7. Error Handling

### Creating Errors

```ulang
err("Error message", code=1)
```

### Error Capture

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

### Try / Catch / Finally

```ulang
try {
    // code that may raise an error
} catch (e) {
    // error handling
} finally {
    // always executed
}
```

### Throw

```ulang
func validate(x: int) {
    if x < 0 {
        throw "x must be positive"
    }
}
```

---

## 8. Modules and Imports

### Importing Modules

```ulang
#include <std.math>
#include <std.crypto>
#include <std.json>

// Import with alias
#include <std.path> as p

// Relative import
#include "./local_module.upp"
```

### Public Exports

```ulang
// Public function (exported from module)
pub func exported_func() -> int {
    return 42
}

// Private function (not exported)
func private_func() -> int {
    return 10
}
```

---

## 9. Built-in Functions

### I/O
- `print(...)` — output without newline
- `println(...)` — output with newline
- `input(prompt?)` — console input

### Strings
- `len(s)` — string length
- `string(x)` — convert to string
- `int(x)` — convert to int
- `float(x)` — convert to float

### Collections
- `len(list)` — list length
- `append(list, elem)` — append element
- `push(list, elem)` — push to end
- `pop(list)` — pop last element

### Math
- `abs(x)` — absolute value
- `min(a, b)` — minimum
- `max(a, b)` — maximum

### System
- `sleep(ms)` — sleep in milliseconds
- `exit(code)` — exit program

---

## 10. Decorators

```ulang
@deprecated
func old_func() -> int {
    return 0
}

@version("1.0")
class MyClass {
    // ...
}
```

---

## 11. Interfaces

```ulang
interface Writer {
    func write(data: string) -> bool
}

class FileWriter {
    pub func write(data: string) -> bool {
        // implementation
        return true
    }
}

w: Writer = FileWriter()
w.write("hello")
```

---

## 12. Compilation Targets

### Target Platforms

**Hosted (with standard library):**
- `windows/amd64` — PE32+ exe (default on Windows)
- `windows/arm64` — PE32+ exe for Windows ARM64
- `linux/amd64` — ELF64 (default on Linux)
- `linux/arm64` — ELF64 for Linux ARM64

**Bare-metal / OS Development:**
- `windows/amd64/multiboot` / `linux/amd64/multiboot` — Multiboot 1+2 kernel (x86_64)
- `windows/arm64/multiboot` / `linux/arm64/multiboot` — Multiboot kernel (ARM64)
- `windows/amd64/freestanding` / `linux/amd64/freestanding` — Freestanding binary (no stdlib/CRT, x86_64)
- `windows/arm64/freestanding` / `linux/arm64/freestanding` — Freestanding binary (ARM64)

**UEFI Firmware:**
- `windows/amd64/efi` / `linux/amd64/efi` — UEFI application (x86_64)
- `windows/arm64/efi` / `linux/arm64/efi` — UEFI application (ARM64)

**Raw Binary:**
- `raw` / `bin` — raw binary (architecture from `--arch`)

### Architectures

- `x86_64` (default)
- `x86_32` / `i386` (32-bit x86, Linux only)
- `arm64` / `aarch64`

### DLL Compilation

```bash
# Windows DLL
ulang++ build --dll -o mylib.dll mylib.upp

# Linux shared library
ulang++ build --dll -o mylib.so mylib.upp
```

---

## 13. Bare-metal Development

ULang++ supports bare-metal OS development with Ring-0 intrinsics:

```ulang
#include <std.cpu>
#include <std.mem>
#include <std.idt>

func kernel_main() {
    println("Hello from ring 0")
    cpu.cli()
    cpu.hlt()
}
```

Compile for bare-metal:
```bash
# Multiboot kernel (x86_64)
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

# Multiboot kernel (ARM64)
ulang++ build --target linux/arm64/multiboot -o kernel.elf kernel.upp

# UEFI application
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp
```

Supported intrinsics (`std.cpu`):
- `cpu.cli()`, `cpu.sti()`, `cpu.hlt()`, `cpu.pause()`
- `cpu.in8(port)`, `cpu.in16(port)`, `cpu.in32(port)`
- `cpu.out8(port, val)`, `cpu.out16(port, val)`, `cpu.out32(port, val)`
- `cpu.read_cr0()`, `cpu.write_cr0(val)`, `cpu.read_cr2()`, `cpu.read_cr3()`, `cpu.write_cr3(val)`, `cpu.read_cr4()`, `cpu.write_cr4(val)`
- `cpu.invlpg(addr)`, `cpu.wrmsr(msr, val)`, `cpu.rdmsr(msr)`, `cpu.cpuid(eax, ecx)`, `cpu.lidt(addr)`, `cpu.lgdt(addr)`, `cpu.ltr(sel)`, `cpu.iret()`, `cpu.eret()`
- `cpu.wfi()`, `cpu.swapgs()`, `cpu.sysretq()`, `cpu.rdtsc()`
- `cpu.atomic_load(addr)`, `cpu.atomic_store(addr, val)`, `cpu.atomic_add(addr, val)`, `cpu.atomic_cas(addr, old, new)`
- ARM64: `cpu.dsb()`, `cpu.dmb()`, `cpu.isb()`, `cpu.mfence()`, `cpu.wfe()`, `cpu.sev()`
- ARM64 system registers: `cpu.read_vbar_el1()`, `cpu.write_vbar_el1(val)`, `cpu.read_ttbr0_el1()`, etc.
- Userspace transition: `cpu.enter_userspace(rip, rsp, rflags, cs, ss)`

---

## 14. Limitations

Currently NOT implemented:
- Separate linker (no object files, symbol tables, relocations)
- Mark-sweep GC (exists in runtime/ but not linked)
- Green-thread scheduler (exists but not linked)
- Value semantics (`T&` references)
- Coroutines/atomics (beyond basic atomics in `std.cpu`)
- **async/await**: syntax exists and IR ops are defined, but codegen is stubbed (returns task ID only); full async runtime not yet implemented
- **Interfaces**: declared in parser/AST but not fully implemented in typechecker
- Bare-metal: no IDT handler dispatch, preemptive scheduling, virtual memory, real filesystems, or syscalls; Ring 3 entry is available via `cpu.enter_userspace`, but there is no full user-mode kernel runtime
- `float` values in `println()`

---

## 15. Complete Example

```ulang
#include <std.math>

struct Counter {
    value: int = 0

    func increment(self: Counter) {
        self.value = self.value + 1
    }
}

func main() {
    counter := Counter()
    for i in 0..10 {
        counter.increment()
    }
    println("Counter: " + string(counter.value))
    println("Circle area: " + string(area(5.0)))
}

func area(r: float) -> float {
    return math.PI * r * r
}
```

---

## 16. Ring 3 (User Mode)

ULang++ applications run in Ring 3 under the control of the operating system. The `std.ring3` module is a high-level facade over `std.env`, `std.fs`, `std.process`, `std.multiprocessing`, `std.threading`, and `std.time`:

```ulang
#include <std.ring3>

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

In a bare-metal kernel the Ring 0 → Ring 3 transition is performed by `cpu.enter_userspace(rip, rsp, rflags, cs, ss)` (`iretq` with user-mode selectors). `std.ring3` is not available inside the kernel — it targets a program that is already started by the OS.
