# Язык программирования ULang++

[English](README.md) | [Русский](README_RU.md) | [GitHub](https://github.com/ulangpp/ULang-)

**ULang++** — это высокопроизводительный статически типизированный язык системного программирования, созданный для разработки операционных систем (Bare-Metal OS dev), низкоуровневых системных утилит и автономных нативных приложений с собственным AOT-компилятором на C++ (**без внешнего линковщика и `libc`**).

### Ключевые возможности:
- **Автономный AOT-компилятор**: собственный лексер, парсер, typechecker, IR, генераторы машинного кода (**x86-64**, **x86-32**, **ARM64**) и прямые генераторы форматов **PE32+** (`.exe`), **ELF32/ELF64**, **UEFI (`EFI_APPLICATION`)** и **Multiboot 1+2**.
- **Bare-Metal и разработка ОС**:
  - процессорные интринсики Ring 0 (`std.cpu`: `cli/sti/hlt/pause`, `in8/16/32`, `out8/16/32`, `read/write_cr0/cr2/cr3`, `invlpg`, `rdmsr/wrmsr`, `cpuid`, `lidt`, `iret`);
  - прямой доступ к физической памяти и MMIO (`std.mem`: `read_u8/16/32/64`, `write_u8/16/32/64`);
  - таргет `--target freestanding-elf` собирает Multiboot 1+2 образ под QEMU/GRUB с входом в `kernel_main`.
- **Средства языка**:
  - дженерики (`func identity[T](x: T) -> T`), перегрузка функций и операторов (`func +(a: Vec, b: Vec)`);
  - `const` и compile-time `constexpr`;
  - детерминированное управление ресурсами: `defer`, блочные деструкторы `func ~Foo(self: Foo)` и free-list аллокатор `mem.alloc` / `mem.free`;
  - исключения `try / catch / finally / throw` с раскруткой деструкторов;
  - первоклассные указатели на функции (`f := bump; f()`).

## Быстрый старт и сборка

```powershell
# Сборка нативного компилятора:
.\compiler\build.ps1

# Сборка приложения под Windows/Linux:
.\compiler\build\ulang++.exe build -o my_app.exe main.upp

# Быстрый запуск:
.\compiler\build\ulang++.exe run main.upp

# Сборка ядра ОС под QEMU/GRUB:
.\compiler\build\ulang++.exe build --target freestanding-elf -o kernel.elf kernel.upp
```

## Команды CLI (`u++` / `upp` / `ulang++`)

- `build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] <file>` — компиляция в нативный бинарник
- `run <file>` — компиляция и запуск
- `check <file>` — проверка типов и диагностика
- `ir <file>` — вывод IR
- `parse <file>` — вывод AST
- `lex <file>` — токенизация
- `version` — версия компилятора (`ULang++ 2.4.4`)

## Документация

- [README.md](README.md) — основной обзор на английском
- [docs/os_dev_EN.md](docs/os_dev_EN.md) — подробности по bare-metal и текущим возможностям бэкенда
- [docs/language_RU.md](docs/language_RU.md) / [docs/language_EN.md](docs/language_EN.md) — справочник языка
- [docs/stdlib_RU.md](docs/stdlib_RU.md) / [docs/stdlib_EN.md](docs/stdlib_EN.md) — стандартная библиотека `std/`
- [docs/cli_RU.md](docs/cli_RU.md) / [docs/cli_EN.md](docs/cli_EN.md) — руководство по CLI

## Лицензия

ULang++ распространяется под лицензией [Apache License, Version 2.0](LICENSE). См. [NOTICE](NOTICE).
