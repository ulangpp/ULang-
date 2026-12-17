# Command Line Interface (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ provides an AOT compiler for compiling `.upp` files to native binaries.

---

## Commands

```bash
ulang++ build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] [--gui] [--dll] [--static-std] <file>
ulang++ run <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir <file>
ulang++ lib <cmd> [options]    # delegated to external 'ulang-lib' tool
ulang++ version
ulang++ --help-all              # show detailed help for all commands and options
```

---

## 1. build — Compilation

Compiles a `.upp` source file to a native executable or DLL.

### Syntax

```bash
ulang++ build [-o <output>] [--target <target>] [--arch <arch>] [--gui] [--dll] [--static-std] <file.upp>
```

### Options

- `-o <output>` — output filename
- `--target <target>` — target platform (see below)
- `--arch <arch>` — CPU architecture
- `--gui` / `--no-console` — GUI application without console window (Windows)
- `--dll` / `--shared` — compile to DLL/SO
- `--static-std` — force static linking of standard library (disable DLL-based stdlib)
- `--efi` — alias for `--target <platform>/efi`
- `--multiboot` — alias for `--target <platform>/multiboot`
- `--freestanding` — alias for `--target <platform>/freestanding`

### Target Platforms (--target)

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

### Architectures (--arch)

- `x86_64` (default)
- `x86_32` / `i386` (32-bit x86, Linux only)
- `arm64` / `aarch64`

### Examples

```bash
# Compile to exe (native platform)
ulang++ build main.upp

# With output filename
ulang++ build -o app.exe main.upp

# Cross-compile Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# Cross-compile to ARM64
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Bare-metal kernel (Multiboot)
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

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

## 2. run — Compile and Run

Compiles and immediately runs the program.

### Syntax

```bash
ulang++ run <file.upp>
```

### Example

```bash
ulang++ run main.upp
```

---

## 3. lex — Lexical Analysis

Tokenizes the source file and outputs the token list.

### Syntax

```bash
ulang++ lex [--dump] <file.upp>
```

### Options

- `--dump` — output tokens in readable format

### Example

```bash
ulang++ lex main.upp
ulang++ lex --dump main.upp
```

---

## 4. parse — Syntax Analysis

Parses the source file and outputs the AST (Abstract Syntax Tree).

### Syntax

```bash
ulang++ parse <file.upp>
```

### Example

```bash
ulang++ parse main.upp
```

---

## 5. check — Type Checking

Performs syntax analysis and type checking without compilation.

### Syntax

```bash
ulang++ check <file.upp>
```

### Example

```bash
ulang++ check main.upp
```

---

## 6. ir — Intermediate Representation

Outputs ULang++ IR (Intermediate Representation) for the source file.

### Syntax

```bash
ulang++ ir <file.upp>
```

### Example

```bash
ulang++ ir main.upp
```

---

## 7. lib — Library Management

Manages local libraries (install, list, uninstall, init, build).

### Syntax

```bash
ulang++ lib <cmd> [options]
```

### Commands

- `install` — install a library
- `list` — list installed libraries
- `uninstall` — uninstall a library
- `init` — initialize a new library project
- `build` — build a library

### Examples

```bash
ulang++ lib list
ulang++ lib install mylib
ulang++ lib uninstall mylib
```

---

## 8. version — Compiler Version

Outputs the compiler version.

### Syntax

```bash
ulang++ version
```

### Example

```bash
ulang++ version
# Output: ULang++ 2.4.4
```

---

## Bare-metal Development

### Compiling an OS Kernel (Multiboot)

```bash
# x86_64 Multiboot kernel
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

# ARM64 Multiboot kernel
ulang++ build --target linux/arm64/multiboot -o kernel.elf kernel.upp
```

Run in QEMU (x86_64):

```bash
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

Run in QEMU (ARM64):

```bash
qemu-system-aarch64 -machine virt -cpu cortex-a57 -kernel kernel.elf -display none -serial stdio
```

### UEFI Development

```bash
# x86_64 UEFI
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# ARM64 UEFI
ulang++ build --target linux/arm64/efi -o BOOTAA64.EFI boot.upp
```

Run in QEMU with OVMF (x86_64):

```bash
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

Run in QEMU with OVMF (ARM64):

```bash
qemu-system-aarch64 -drive if=pflash,format=raw,readonly=on,file=QEMU_EFI.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

### Freestanding Binaries (no stdlib/CRT)

```bash
# x86_64 Linux freestanding
ulang++ build --target linux/amd64/freestanding -o app main.upp

# ARM64 Linux freestanding
ulang++ build --target linux/arm64/freestanding -o app main.upp

# x86_64 Windows freestanding
ulang++ build --target windows/amd64/freestanding -o app.exe main.upp
```

---

## Cross-compilation

### Windows → Linux

```bash
ulang++ build --target linux/amd64 -o app main.upp
```

### x86_64 → ARM64

```bash
ulang++ build --arch arm64 -o app main.upp
```

---

## DLL Compilation

### Windows DLL

```bash
ulang++ build --dll -o mylib.dll mylib.upp
```

### Linux SO

```bash
ulang++ build --dll -o mylib.so mylib.upp
```

---

## Library Locations

### Windows

Local libraries are searched in:
- `ProgramData/ULangLibs/libs/`
- Next to compiler `result/std/`

### Linux

Local libraries are searched in:
- `/var/lib/ULangLibs/libs/`
- Next to compiler `result/std/`

---

## Built-in Modules

Some modules are built into the compiler (no .upp files, implemented in C++):
- `std.cpu` — CPU intrinsics (Ring-0: cli/sti/hlt, in/out ports, MSR, CR0-CR4, IDT/GDT, atomics, etc.)
- `std.mem` — memory management (alloc/free, read/write u8/u16/u32/u64, zero, copy, fill)
- `std.math` — mathematical constants (PI, E, etc.) and functions (sin, cos, sqrt, pow, etc.)
- `std.list` — list operations (push, pop, map, filter, reduce, sort, etc.)
- `std.env` — environment variables and OS info (get_env, set_env, username, hostname, etc.)
- `std.process` — process management (get_pid, exec_cmd, kill_process, cpu_count, etc.)
- `std.cli` — command-line interface helpers (args, prompt, confirm, color, progress_bar)

Other modules (87+) are loaded from `std/` folder as `.upp` source files:
- `std.io` — VGA/serial I/O (bare-metal)
- `std.time` — time and sleep (cross-platform)
- `std.crypto` — cryptography (SHA-256, ChaCha20, AES, HMAC, PBKDF2, etc.)
- `std.json` — JSON parsing/serialization
- `std.fs`, `std.files` — file operations
- `std.net`, `std.socket`, `std.http`, `std.ssl` — networking
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.zstd` — compression
- `std.threading`, `std.multiprocessing`, `std.asyncio` — concurrency
- `std.sqlite3` — SQLite3 database
- `std.regex`, `std.argparse`, `std.logging`, `std.testing` — utilities
- and many more...

---

## Exit Codes

- `0` — success
- `1` — compilation or execution error
- `2` — command-line argument error
