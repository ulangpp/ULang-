# ULang++ for Visual Studio Code

Official VS Code extension for **ULang++ 2.4.4** (`.upp` and `.al` files) — [GitHub](https://github.com/ulangpp/ULang-).

## Features

- **Rich Syntax Highlighting**: Keywords (`func`, `struct`, `class`, `enum`, `interface`, `constexpr`, `defer`, `try/catch/finally`, `match`, `ba`, `threads`), destructors (`~Foo`), operator overloads (`func +`), generics `[T]`, f-strings (`f"{x}"`), raw backtick & triple-quoted strings, Ring-0 `std.cpu`/`std.mem` namespaces, pipes (`|>`), and stream redirects (`>>`, `>!`, `>>>`, `?>>`, `&>>`).
- **File Icon**: Associates `.upp` / `.al` files with `icons/ulang-file.png` (and provides the `ULang++ File Icons` icon theme).
- **Live Compiler Diagnostics**: Runs `ulang++ check` on open, save, and while typing (debounced) with line/column underlines and compiler `help:` hints.
- **IntelliSense, Hover & Signature Help**: Auto-completion and parameter hints for 109 `std.*` modules, 146 global builtins/dunders, keywords, and symbols declared in the current file.
- **Outline & Go to Definition (`F12`)**: Navigate functions, structs, classes, enums, constants, `#include <module>` imports, and `mod.member` definitions.
- **One-Click Actions**: Editor toolbar Run (`$(play)`) & Build buttons, Status Bar quick menu, plus commands to build a **Freestanding Multiboot Kernel (`.elf`)**, **UEFI Application (`.efi`)**, or inspect **IR** (`ulang++ ir`) and **AST** (`ulang++ parse`) side-by-side.

## Installation

Run in PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File installer\vscode\install.ps1
```

Then reload VS Code (`Ctrl+Shift+P` → `Developer: Reload Window`).
