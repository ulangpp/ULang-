# Command Line Interface (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ provides an AOT compiler for compiling `.upp` files to native binaries, plus a built-in package manager.

---

## Commands

```bash
ulang++ build [options] <file>
ulang++ run [--time-passes] <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir [--no-opt] <file>
ulang++ lib <cmd> [options]             # delegated to external 'ulang-lib' tool
ulang++ init [<name>]                   # package manager commands
ulang++ install [<pkg>[@ver]... | -r <file>]
ulang++ update [<pkg>...] [--dry-run]
ulang++ uninstall <pkg>... [--purge]
ulang++ list [--tree | --outdated]
ulang++ freeze [-o <file>]
ulang++ info <pkg>[@ver] [-c <repo>]
ulang++ cache (clean | path | verify)
ulang++ search <query> [-o <off>] [-l <lim>]
ulang++ version
ulang++ --help-all
```

`--version`, `-h`/`--help`, and `help` are also accepted. An empty invocation prints the banner and exits with code 1. Unknown commands print usage and exit with code 2.

---

## 1. build — Compilation

Compiles a `.upp` source file to a native executable or shared library.

### Syntax

```bash
ulang++ build [options] <file.upp>
```

### Options

- `-o <output>` — output filename. If omitted: `<file>.exe` for Windows targets, `<file>` otherwise, or `<file>.dll`/`<file>.so` for DLL builds.
- `--target <target>` — target platform (see below). Default: `windows/amd64` on Windows, `linux/amd64` on other platforms.
- `--arch <arch>` — CPU architecture: `x86_64`, `x86_32`/`i386`, `arm64`/`aarch64`.
- `--gui` / `--no-console` — Windows GUI subsystem executable (no console window).
- `--dll` / `--shared` — build a shared library. An output name ending in `.dll`/`.so` or a target containing `dll`/`so` also enables this automatically; `dll` maps to `windows/amd64`, `so` to `linux/amd64`.
- `--static-std` — force the standard library to be compiled from source/builtins (disable the DLL-based stdlib path).
- `--shared-std` — on Linux, opt into `.so` shared-library stdlib modules. By default Linux compiles stdlib from source.
- `-OH` / `--opt-high` — high optimization level (more inlining, constant-loop unrolling, 4x large scalar-loop unrolling).
- `-OM` / `--opt-max` — maximum optimization level (includes the High passes, small-function inlining, self-recursive inlining, and SIMD vectorization when an ISA extension is enabled).
- `-e <isa>` — enable target ISA extensions: `sse2`, `sse3`, `sse4`, `sse4.1`, `sse4.2`, `avx2`, `avx512`. Enabling an extension also enables all lower extensions. Unknown names are rejected with exit code 2. Vectorization/SIMD lowering is enabled automatically when `-e` is used, even at the default optimization level.
- `--dump-ir` — after optimization, print the optimized IR to stdout.
- `--time-passes` — print per-pass timings (read/parse/modules/typecheck/lowering/optimize/codegen/link) to stderr.
- `-h` / `--help` — show CLI usage.

There are **no** `--efi`, `--multiboot`, or `--freestanding` flags; use `--target` with the appropriate string.

### Target Platforms (`--target`)

Target selection uses substring matching:

**Hosted:**
- `windows/amd64` — PE32+ exe (default on Windows)
- `windows/arm64` — PE32+ exe for Windows ARM64
- `linux/amd64` — ELF64 (default on Linux)
- `linux/arm64` — ELF64 for Linux ARM64

**Bare-metal / OS Development:**
- targets containing `freestanding`, `baremetal`, or `kernel` select the freestanding branch
  - x86-64 freestanding calls the Multiboot ELF writer (`linux/amd64/freestanding`, `windows/amd64/freestanding`, etc.)
  - ARM64 freestanding writes a freestanding ARM64 ELF
  - if the target also contains `raw` or `bin`, a raw binary is emitted instead
- `linux/amd64/multiboot` / `windows/amd64/multiboot` are accepted by the CLI, but in the current code they do not include `freestanding`, so they fall through to the normal hosted ELF/PE path. For the bootable Multiboot image path use a target string with `freestanding`/`kernel`; the placement of `multiboot` in the target string is currently not what triggers the Multiboot writer.

**UEFI Firmware:**
- target containing `efi` or `uefi` (for example `windows/amd64/efi`, `linux/amd64/efi`) — UEFI application (x86_64)
- ARM64 target with `efi`/`uefi` — UEFI ARM64 application

**Raw Binary:**
- `raw`/`bin` in the target selects raw output only inside the freestanding branch.

### Architectures (`--arch`)

- `x86_64` (default)
- `x86_32` / `i386` (32-bit x86, Linux/ELF only; ignored for Windows/EFI)
- `arm64` / `aarch64`

### Examples

```bash
# Native executable
ulang++ build main.upp

# Custom output
ulang++ build -o app.exe main.upp

# Cross-compile Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# ARM64 Linux
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Optimize and show IR / pass timings
ulang++ build -OM -e avx2 --dump-ir --time-passes main.upp

# UEFI application
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Shared libraries
ulang++ build --dll -o mylib.dll mylib.upp
ulang++ build --dll -o mylib.so mylib.upp

# Windows GUI app (no console)
ulang++ build --gui -o app.exe main.upp

# Freestanding boot image path (x86_64)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
```

---

## 2. run — Compile and Run

Compiles the source to a temporary executable (`temp_ulang_run.exe` on Windows, `temp_ulang_run` elsewhere), runs it, and deletes the temporary file. Accepts `--time-passes` and forwards it to the build step. On Windows/Linux it adds discovered runtime library directories to `PATH`/`LD_LIBRARY_PATH` for the child process.

```bash
ulang++ run main.upp
ulang++ run --time-passes main.upp
```

---

## 3. lex — Lexical Analysis

Tokenizes a source file.

```bash
ulang++ lex <file.upp>
ulang++ lex --dump <file.upp>
```

- Without `--dump`: prints human-readable tokens (`Token::toString()`).
- With `--dump`: prints tab-separated `kind<TAB>line<TAB>column<TAB>hex-bytes` (four columns, literal bytes hex-encoded).

---

## 4. parse — Syntax Analysis

Parses the source file and prints the AST. Reports syntax diagnostics on failure.

```bash
ulang++ parse main.upp
```

---

## 5. check — Type Checking

Loads imported modules, parses, and typechecks without compiling. Prints `OK: <path> passed typecheck` on success.

```bash
ulang++ check main.upp
```

---

## 6. ir — Intermediate Representation

Loads modules, typechecks, lowers to IR, optimizes (unless `--no-opt`), and prints the IR to stdout.

```bash
ulang++ ir main.upp
ulang++ ir --no-opt main.upp
```

---

## 7. lib — Local Library Manager

Delegates to the external `ulang-lib`/`ulib` executable found next to the compiler or on `PATH`. Prevents accidental recursion via `ULANG_IN_LIB=1`.

```bash
ulang++ lib <cmd> [options]
```

Typical library commands (implemented by the external tool): `install`, `list`, `uninstall`, `init`, `build`.

```bash
ulang++ lib list
ulang++ lib install mylib
ulang++ lib uninstall mylib
```

Library lookup paths include `ULANG_LIB_PATH`, the current directory, `.ulang_packages`, `<exeDir>/std`, `<exeDir>`, installation/source directories, `libs`, local app data (`%LOCALAPPDATA%/ULangLibs/libs` on Windows), XDG data dirs, `~/.ulang/libs`, `ProgramData/ULangLibs/libs`, `/usr/local/lib/ULangLibs`, and `/var/lib/ULangLibs/libs`. There is no `result/std/` search path.

---

## 8. Package Manager (`ulang.toml`)

The compiler includes a built-in package manager. It requires `git` on `PATH`; remote GitHub lookups use `curl` where available, with a `git clone` fallback. The user-agent string is `ULang++-Pkg/2.5`.

### Manifest: `ulang.toml`

The parser accepts a TOML-like subset:

```toml
[package]
name = "my_pkg"
version = "0.1.0"
description = "Example package"
author = "Author"
repository = "https://github.com/user/repo"

[dependencies]
other_pkg = "1.2.3"
another_pkg = "*"
```

- `[package]` fields: `name`, `version` (default `0.1.0`), `description`, `author`, `repository` (or `repo`).
- `[dependencies]`: `name = "version"` becomes `name@version`; empty or `*` becomes a bare `name` (latest tag). No SemVer range expressions are supported; the latest tag is the last entry returned by `git ls-remote --tags --refs`.
- `#` starts a comment; matching quotes around values are stripped.

### Commands

- `ulang++ init [-n <name> | <name>]`
  - Creates `ulang.toml` with `[package]` and `[dependencies]`.
  - Refuses to overwrite an existing `ulang.toml`.
  - Creates `<name>.upp` hello stub if neither `<name>.upp` nor `main.upp` exists.
  - Name defaults to `-n/--name`, then positional argument, then the current directory's basename, then `my_package`.
- `ulang++ install [<pkg>[@ver]...] [-r <requirements-file>] [-c <repo>] [-p <install-path>] [--no-cache-clean]`
  - Without package specs (and without `-r`), installs dependencies from `./ulang.toml` and forces the install directory to `./.ulang_packages`.
  - `-r/--requirements` reads a line-based package list (`#` comments allowed).
  - `-c/--custom-repository` supplies a GitHub repository prefix/URL.
  - `-p/--install-path` overrides the install directory (except when reading `./ulang.toml`).
  - Clones with `git clone --depth 1` (optionally `--branch <tag>`), caches, records the commit, copies into `<installDir>/<pkg>` excluding `.git`, recursively resolves dependencies, and writes/updates the lockfile. Cache is deleted after copying unless `--no-cache-clean`.
- `ulang++ update [<pkg>...] [-c <repo>] [--dry-run]`
  - Uses the lockfile to check remote latest tags/commits; updates changed packages. `--dry-run` reports without applying.
- `ulang++ uninstall <pkg>... [--purge] [-p <install-path>]`
  - Removes `<installDir>/<pkg>`. `--purge` also removes cache entries named `<pkg>` or `<pkg>-*`. Rewrites the lockfile.
- `ulang++ list [--tree | --outdated] [-p <install-path>]`
  - Lists installed packages as `name@version (source)`. `--tree` currently prints the dependency listing in flat form; `--outdated` checks remote updates.
- `ulang++ freeze [-o/--output <file>]`
  - Outputs installed packages as `name@version` lines (or writes them to the given file).
- `ulang++ info <pkg>[@ver] [-c <repo>]`
  - Shows remote package metadata/tags without keeping a clone.
- `ulang++ cache (clean | path | verify)`
  - `clean` — delete cache contents; `path` — print cache root; `verify` — verify cached package directories.
- `ulang++ search <query> [-o/--offset <n>] [-l/--limit <n>]`
  - Searches GitHub repositories under topic `ulang-package`; limit is clamped to 1..100.

### Default paths and environment variables

- Cache root: `$ULANG_CACHE_DIR` if set; otherwise `%USERPROFILE%/.ulang/cache` on Windows or `$HOME/.ulang/cache` on Unix; fallback is a temporary `/ulang_cache`. Package cache directory: `<cacheRoot>/<name>-<requested-tag-or-manifest-version>`.
- Default install directory: `./.ulang_packages` if the current directory already has `ulang.toml`, `ulang.lock`, or `.ulang_packages`; otherwise `%LOCALAPPDATA%/ULangLibs/libs` (fallback `%USERPROFILE%/.ulang/libs`) on Windows, `$HOME/.ulang/libs` on Unix; final fallback `./.ulang_packages`.
- Lockfile: `<installDir>/ulang.lock`, or `ulang.lock` next to the project if `installDir` is named `.ulang_packages`. Format:

```toml
[[package]]
name = "..."
version = "..."
source = "..."
commit = "..."
deps = "a, b"
```

- Package repo resolution: a full URL is used as-is; a bare `owner/repo` is checked against the GitHub topic `ulang-package`; a bare name is searched via GitHub topic search; `-c` values are prefixed with `https://github.com/` when not already a URL. Remote manifests are fetched from raw.githubusercontent/raw GitLab/Codeberg, with a git-clone fallback.

---

## 9. version — Compiler Version

```bash
ulang++ version
# Output: ULang++ 2.4.4
```

Also accepts `--version` (and `-v` in the library entry point `ulang_main`).

---

## Module Resolution and Built-in Modules

`#include <name>` / `use name` resolution:
- Bare angle includes without a slash and without an `std.` prefix are tried as `std.<name>` when that module resolves or is builtin (`<io>` → `std.io`).
- `.upp` source modules load recursively; shared libraries (`.dll`/`.so`) can be loaded directly or via module metadata.
- `std.threading` and `std.multiprocessing` are remapped to `sys.*` source files; other OS modules use `sys.*` and hardware modules use `hw.*`.
- Built-in pure modules (implemented directly in the compiler, no `.upp`): `std.cpu`, `std.mem`, `std.math`, `std.list`, `std.env`, `std.process`, `std.cli`.
- The typechecker's builtin signature table defines 46 module keys (including pure builtins and modules that also have `.upp` sources) and aliases `regex → re`, `str → string`, `zip → archive`.
- The tracked source tree contains 87 `.upp` modules in total: 60 in `std/`, 16 in `hw/`, 11 in `sys/`. See `docs/stdlib_EN.md` for the exact inventory and caveats.

---

## Exit Codes

- `0` — success
- `1` — compilation, typecheck, runtime, or file error
- `2` — command-line/usage error (unknown command/option, missing input, bad ISA name)
