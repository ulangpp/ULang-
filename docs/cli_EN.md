# Command Line Interface (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ provides an AOT compiler for compiling `.upp` files to native binaries.

---

## Commands

```bash
ulang++ build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] [--gui] [--dll] <file>
ulang++ run <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir <file>
ulang++ lib <cmd> [options]    # install, list, uninstall, init, build
ulang++ version
```

---

## 1. build — Compilation

Compiles a `.upp` source file to a native executable or DLL.

### Syntax

```bash
ulang++ build [-o <output>] [--target <target>] [--arch <arch>] [--gui] [--dll] <file.upp>
```

### Options

- `-o <output>` — output filename
- `--target <target>` — target platform
- `--arch <arch>` — CPU architecture
- `--gui` / `--no-console` — GUI application without console window (Windows)
- `--dll` / `--shared` — compile to DLL/SO

### Target Platforms (--target)

- `windows/amd64` — PE32+ exe (default on Windows)
- `linux/amd64` — ELF64 (default on Linux)
- `freestanding-elf` — bare-metal kernel (Multiboot 1+2)
- `efi` — UEFI application
- `raw` / `bin` — raw binary

### Architectures (--arch)

- `x86_64` (default)
- `x86_32` / `i386`
- `arm64` / `aarch64`

### Examples

```bash
# Compile to exe
ulang++ build main.upp

# With output filename
ulang++ build -o app.exe main.upp

# Cross-compile for Linux
ulang++ build --target linux/amd64 main.upp

# Bare-metal kernel
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp

# UEFI application
ulang++ build --target efi -o bootx64.efi boot.upp

# DLL
ulang++ build --dll -o mylib.dll mylib.upp

# GUI application
ulang++ build --gui -o app.exe main.upp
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

### Compiling an OS Kernel

```bash
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp
```

Run in QEMU:

```bash
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

### UEFI Development

```bash
ulang++ build --target efi -o BOOTX64.EFI boot.upp
```

Run in QEMU with OVMF:

```bash
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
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

Some modules are built into the compiler (no .upp files):
- `std.cpu` — CPU intrinsics
- `std.mem` — memory management

Other modules are loaded from `std/` folder:
- `std.io` — VGA/serial I/O
- `std.time` — time and sleep
- `std.crypto` — cryptography
- `std.json` — JSON
- and 85+ other modules

---

## Exit Codes

- `0` — success
- `1` — compilation or execution error
- `2` — command-line argument error
