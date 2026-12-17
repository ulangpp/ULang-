# Интерфейс командной строки (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ предоставляет AOT-компилятор для компиляции `.upp` файлов в нативные бинарники.

---

## Команды

```bash
ulang++ build [-o <out>] [--target <t>] [--arch x86_64|x86_32|arm64] [--gui] [--dll] [--static-std] <file>
ulang++ run <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir <file>
ulang++ lib <cmd> [options]    # делегируется внешнему инструменту 'ulang-lib'
ulang++ version
ulang++ --help-all              # показать подробную справку по всем командам и опциям
```

---

## 1. build — Компиляция

Компилирует исходный файл `.upp` в нативный исполняемый файл или DLL.

### Синтаксис

```bash
ulang++ build [-o <output>] [--target <target>] [--arch <arch>] [--gui] [--dll] [--static-std] <file.upp>
```

### Опции

- `-o <output>` — имя выходного файла
- `--target <target>` — целевая платформа (см. ниже)
- `--arch <arch>` — архитектура процессора
- `--gui` / `--no-console` — GUI-приложение без консольного окна (Windows)
- `--dll` / `--shared` — компиляция в DLL/SO
- `--static-std` — принудительная статическая линковка стандартной библиотеки (отключить DLL-based stdlib)
- `--efi` — псевдоним для `--target <platform>/efi`
- `--multiboot` — псевдоним для `--target <platform>/multiboot`
- `--freestanding` — псевдоним для `--target <platform>/freestanding`

### Целевые платформы (--target)

**Хостинг (со стандартной библиотекой):**
- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `windows/arm64` — PE32+ exe для Windows ARM64
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `linux/arm64` — ELF64 для Linux ARM64

**Bare-metal / Разработка ОС:**
- `windows/amd64/multiboot` / `linux/amd64/multiboot` — ядро Multiboot 1+2 (x86_64)
- `windows/arm64/multiboot` / `linux/arm64/multiboot` — ядро Multiboot (ARM64)
- `windows/amd64/freestanding` / `linux/amd64/freestanding` — freestanding бинарник (без stdlib/CRT, x86_64)
- `windows/arm64/freestanding` / `linux/arm64/freestanding` — freestanding бинарник (ARM64)

**UEFI Firmware:**
- `windows/amd64/efi` / `linux/amd64/efi` — UEFI приложение (x86_64)
- `windows/arm64/efi` / `linux/arm64/efi` — UEFI приложение (ARM64)

**Сырой бинарник:**
- `raw` / `bin` — сырой бинарник (архитектура из `--arch`)

### Архитектуры (--arch)

- `x86_64` (по умолчанию)
- `x86_32` / `i386` (32-битный x86, только Linux)
- `arm64` / `aarch64`

### Примеры

```bash
# Компиляция в exe (родная платформа)
ulang++ build main.upp

# С указанием выходного файла
ulang++ build -o app.exe main.upp

# Кросс-компиляция Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# Кросс-компиляция в ARM64
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Bare-metal kernel (Multiboot)
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

# UEFI приложение
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# DLL (Windows)
ulang++ build --dll -o mylib.dll mylib.upp

# Shared library (Linux)
ulang++ build --dll -o mylib.so mylib.upp

# GUI приложение (Windows, без консоли)
ulang++ build --gui -o app.exe main.upp

# Freestanding (без stdlib)
ulang++ build --target linux/amd64/freestanding -o app main.upp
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

### Компиляция ядра ОС (Multiboot)

```bash
# x86_64 Multiboot kernel
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

# ARM64 Multiboot kernel
ulang++ build --target linux/arm64/multiboot -o kernel.elf kernel.upp
```

Запуск в QEMU (x86_64):

```bash
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

Запуск в QEMU (ARM64):

```bash
qemu-system-aarch64 -machine virt -cpu cortex-a57 -kernel kernel.elf -display none -serial stdio
```

### UEFI разработка

```bash
# x86_64 UEFI
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# ARM64 UEFI
ulang++ build --target linux/arm64/efi -o BOOTAA64.EFI boot.upp
```

Запуск в QEMU с OVMF (x86_64):

```bash
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

Запуск в QEMU с OVMF (ARM64):

```bash
qemu-system-aarch64 -drive if=pflash,format=raw,readonly=on,file=QEMU_EFI.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

### Freestanding бинарники (без stdlib/CRT)

```bash
# x86_64 Linux freestanding
ulang++ build --target linux/amd64/freestanding -o app main.upp

# ARM64 Linux freestanding
ulang++ build --target linux/arm64/freestanding -o app main.upp

# x86_64 Windows freestanding
ulang++ build --target windows/amd64/freestanding -o app.exe main.upp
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

Некоторые модули встроены в компилятор (нет .upp файлов, реализованы на C++):
- `std.cpu` — процессорные интринсики (Ring-0: cli/sti/hlt, in/out порты, MSR, CR0-CR4, IDT/GDT, атомики и др.)
- `std.mem` — управление памятью (alloc/free, чтение/запись u8/u16/u32/u64, zero, copy, fill)
- `std.math` — математические константы (PI, E и др.) и функции (sin, cos, sqrt, pow и др.)
- `std.list` — операции со списками (push, pop, map, filter, reduce, sort и др.)
- `std.env` — переменные окружения и информация ОС (get_env, set_env, username, hostname и др.)
- `std.process` — управление процессами (get_pid, exec_cmd, kill_process, cpu_count и др.)
- `std.cli` — помощники командной строки (args, prompt, confirm, color, progress_bar)

Остальные модули (87+) загружаются из папки `std/` как исходные файлы `.upp`:
- `std.io` — VGA/serial I/O (bare-metal)
- `std.time` — время и задержки (кроссплатформенно)
- `std.crypto` — криптография (SHA-256, ChaCha20, AES, HMAC, PBKDF2 и др.)
- `std.json` — парсинг/сериализация JSON
- `std.fs`, `std.files` — файловые операции
- `std.net`, `std.socket`, `std.http`, `std.ssl` — сеть
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.zstd` — сжатие
- `std.threading`, `std.multiprocessing`, `std.asyncio` — конкурентность
- `std.sqlite3` — база данных SQLite3
- `std.regex`, `std.argparse`, `std.logging`, `std.testing` — утилиты
- и многие другие...

---

## Коды выхода

- `0` — успешное выполнение
- `1` — ошибка компиляции или выполнения
- `2` — ошибка аргументов командной строки
