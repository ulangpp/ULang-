# Интерфейс командной строки (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ предоставляет AOT-компилятор для компиляции `.upp` файлов в нативные бинарники.

---

## Команды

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

## 1. build — Компиляция

Компилирует исходный файл `.upp` в нативный исполняемый файл или DLL.

### Синтаксис

```bash
ulang++ build [-o <output>] [--target <target>] [--arch <arch>] [--gui] [--dll] <file.upp>
```

### Опции

- `-o <output>` — имя выходного файла
- `--target <target>` — целевая платформа
- `--arch <arch>` — архитектура процессора
- `--gui` / `--no-console` — GUI-приложение без консольного окна (Windows)
- `--dll` / `--shared` — компиляция в DLL/SO

### Целевые платформы (--target)

- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `freestanding-elf` — bare-metal kernel (Multiboot 1+2)
- `efi` — UEFI приложение
- `raw` / `bin` — сырой бинарник

### Архитектуры (--arch)

- `x86_64` (по умолчанию)
- `x86_32` / `i386`
- `arm64` / `aarch64`

### Примеры

```bash
# Компиляция в exe
ulang++ build main.upp

# С указанием выходного файла
ulang++ build -o app.exe main.upp

# Компиляция для Linux
ulang++ build --target linux/amd64 main.upp

# Bare-metal kernel
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp

# UEFI приложение
ulang++ build --target efi -o bootx64.efi boot.upp

# DLL
ulang++ build --dll -o mylib.dll mylib.upp

# GUI приложение
ulang++ build --gui -o app.exe main.upp
```

---

## 2. run — Компиляция и запуск

Компилирует и сразу запускает программу.

### Синтаксис

```bash
ulang++ run <file.upp>
```

### Пример

```bash
ulang++ run main.upp
```

---

## 3. lex — Лексический анализ

Токенизирует исходный файл и выводит список токенов.

### Синтаксис

```bash
ulang++ lex [--dump] <file.upp>
```

### Опции

- `--dump` — вывод токенов в читаемом формате

### Пример

```bash
ulang++ lex main.upp
ulang++ lex --dump main.upp
```

---

## 4. parse — Синтаксический анализ

Парсит исходный файл и выводит AST (абстрактное синтаксическое дерево).

### Синтаксис

```bash
ulang++ parse <file.upp>
```

### Пример

```bash
ulang++ parse main.upp
```

---

## 5. check — Проверка типов

Выполняет синтаксический анализ и проверку типов без компиляции.

### Синтаксис

```bash
ulang++ check <file.upp>
```

### Пример

```bash
ulang++ check main.upp
```

---

## 6. ir — Промежуточное представление

Выводит ULang++ IR (Intermediate Representation) для исходного файла.

### Синтаксис

```bash
ulang++ ir <file.upp>
```

### Пример

```bash
ulang++ ir main.upp
```

---

## 7. lib — Управление библиотеками

Управление локальными библиотеками (установка, список, удаление, инициализация, сборка).

### Синтаксис

```bash
ulang++ lib <cmd> [options]
```

### Команды

- `install` — установить библиотеку
- `list` — список установленных библиотек
- `uninstall` — удалить библиотеку
- `init` — инициализировать новый проект библиотеки
- `build` — собрать библиотеку

### Примеры

```bash
ulang++ lib list
ulang++ lib install mylib
ulang++ lib uninstall mylib
```

---

## 8. version — Версия компилятора

Выводит версию компилятора.

### Синтаксис

```bash
ulang++ version
```

### Пример

```bash
ulang++ version
# Вывод: ULang++ 2.4.4
```

---

## Bare-metal разработка

### Компиляция ядра ОС

```bash
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp
```

Запуск в QEMU:

```bash
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

### UEFI разработка

```bash
ulang++ build --target efi -o BOOTX64.EFI boot.upp
```

Запуск в QEMU с OVMF:

```bash
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

---

## Кросс-компиляция

### Windows → Linux

```bash
ulang++ build --target linux/amd64 -o app main.upp
```

### x86_64 → ARM64

```bash
ulang++ build --arch arm64 -o app main.upp
```

---

## DLL компиляция

### Windows DLL

```bash
ulang++ build --dll -o mylib.dll mylib.upp
```

### Linux SO

```bash
ulang++ build --dll -o mylib.so mylib.upp
```

---

## Расположение библиотек

### Windows

Локальные библиотеки ищутся в:
- `ProgramData/ULangLibs/libs/`
- Рядом с компилятором `result/std/`

### Linux

Локальные библиотеки ищутся в:
- `/var/lib/ULangLibs/libs/`
- Рядом с компилятором `result/std/`

---

## Встроенные модули

Некоторые модули встроены в компилятор (без .upp файлов):
- `std.cpu` — процессорные интринсики
- `std.mem` — управление памятью

Другие модули загружаются из папки `std/`:
- `std.io` — VGA/serial I/O
- `std.time` — время и сон
- `std.crypto` — криптография
- `std.json` — JSON
- и другие 85+ модулей

---

## Коды выхода

- `0` — успешное выполнение
- `1` — ошибка компиляции или выполнения
- `2` — ошибка аргументов командной строки
