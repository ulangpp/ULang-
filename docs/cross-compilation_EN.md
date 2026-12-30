# Cross-compilation

ULang++ is a self-contained native AOT compiler written in C++. It can cross-compile to multiple targets without requiring external toolchains (no gcc, clang, ld, or Windows SDK needed on the build machine).

## Supported Cross-compilation Targets

| Build Host | Target Platform | Architecture | Output Format |
|---|---|---|---|
| Linux x86_64 | Linux | x86_64, arm64 | ELF64 |
| Linux x86_64 | Windows | x86_64, arm64 | PE32+ |
| Linux x86_64 | UEFI | x86_64, arm64 | EFI Application |
| Linux x86_64 | Bare-metal | x86_64, arm64 | Multiboot ELF / Raw |
| Windows x86_64 | Windows | x86_64, arm64 | PE32+ |
| Windows x86_64 | Linux | x86_64, arm64 | ELF64 |
| Windows x86_64 | UEFI | x86_64, arm64 | EFI Application |
| Windows x86_64 | Bare-metal | x86_64, arm64 | Multiboot ELF / Raw |

## Usage

```bash
# Cross-compile Linux -> Windows
ulang++ build --target windows/amd64 -o app.exe main.upp

# Cross-compile Windows -> Linux ARM64
ulang++ build --target linux/arm64 -o app main.upp

# Cross-compile to UEFI (any host)
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Cross-compile bare-metal kernel (freestanding x86-64 -> Multiboot ELF)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp

# Specify architecture explicitly
ulang++ build --arch arm64 --target linux/amd64 -o app main.upp
```

Target strings are matched by substring. Targets containing `efi`/`uefi` select UEFI; targets containing `freestanding`/`baremetal`/`kernel` enter the freestanding branch (x86-64 calls the Multiboot ELF writer, ARM64 writes a freestanding ELF, and `raw`/`bin` in the target selects raw output). A target such as `linux/amd64/multiboot` without `freestanding`/`kernel` currently falls through to the normal hosted path.

## How It Works

The compiler contains built-in:
- **PE32+ writer** (Windows exe/DLL, UEFI)
- **ELF64 writer** (Linux exe/SO, Multiboot kernels)
- **ELF32 writer** (32-bit Linux, legacy)
- **ARM64 codegen** (AArch64)
- **x86-64 codegen** (AMD64)
- **x86-32 codegen** (i386, Linux only)

No runtime stubs, VM bytecode, or external linkers are needed. The compiler directly emits native machine code and container formats.

## Standard Library

When cross-compiling to hosted targets (`windows/amd64`, `linux/amd64`, etc.), the standard library is automatically included. For bare-metal targets (`freestanding`/`kernel` and `efi`), use only freestanding-compatible modules (`std.cpu`, `std.mem`, `std.io`, `hw.*`); hosted OS modules in `sys.*` are not available in a bare-metal image.

## Examples

```bash
# On Linux, build Windows 64-bit exe
ulang++ build --target windows/amd64 main.upp

# On Windows, build Linux 64-bit ELF
ulang++ build --target linux/amd64 main.upp

# On Linux, build ARM64 Linux binary
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Build UEFI bootloader
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Build Multiboot kernel for QEMU/GRUB
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
```

## Verification

Test cross-compiled binaries with QEMU:

```bash
# Test Windows exe on Linux
wine app.exe

# Test Linux ARM64 on x86_64
qemu-aarch64 ./app

# Test Multiboot kernel
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio

# Test UEFI application
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```
