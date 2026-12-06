# Язык программирования ULang++

[English](README.md) | [Русский](README_RU.md) | [GitHub](https://github.com/ulangpp/ULang-)

**ULang++** — это статически типизированный язык системного программирования с собственным AOT-компилятором на C++. Поддерживает bare-metal разработку ОС, компиляцию в нативные бинарники (PE32+, ELF32/ELF64, UEFI), и имеет встроенную стандартную библиотеку (**без внешнего линковщика и libc**).

---

## Ключевые возможности

- **Самодостаточный компилятор**: собственный лексер, парсер, typechecker, SSA-like IR, генератор машинного кода (x86-64, x86-32, ARM64) и прямые генераторы форматов PE32+ (`.exe`), ELF32/ELF64, UEFI (`EFI_APPLICATION`) и Multiboot 1+2.
- **Bare-metal и разработка ОС**:
  - процессорные интринсики Ring 0 (`std.cpu`: `cli/sti/hlt/pause`, `in8/16/32`, `out8/16/32`, `read/write_cr0/cr2/cr3`, `invlpg`, `rdmsr/wrmsr`, `cpuid`, `lidt`, `iret`);
  - прямой доступ к физической памяти и MMIO (`std.mem`: `read_u8/16/32/64`, `write_u8/16/32/64`);
  - таргет `--target freestanding-elf` собирает Multiboot 1+2 образ под QEMU/GRUB с входом в `kernel_main`.
- **Возможности языка**:
  - дженерики (`func identity[T](x: T) -> T`), перегрузка функций и операторов (`func +(a: Vec, b: Vec)`);
  - `const` и compile-time `constexpr`;
  - детерминированное управление ресурсами: `defer`, блочные деструкторы `func ~Foo(self: Foo)` и free-list аллокатор `mem.alloc` / `mem.free`;
  - исключения `try / catch / finally / throw` с раскруткой деструкторов;
  - первоклассные указатели на функции (`f := bump; f()`).
- **Стандартная библиотека (`std/`)**: 85+ модулей для криптографии, работы с файлами, сетью, сжатия, bare-metal драйверов и других задач.
- **Динамическое связывание (DLL)**: Компиляция Win64 PE32+ DLL (`--dll` / `-o *.dll`) с реальными экспортами, `.reloc`, `DllMain` и метаданными модулей.

---

## Быстрый старт

### Установка (Windows)

Запустите графический установщик (требуются права администратора):

```powershell
powershell -ExecutionPolicy Bypass -File installer/build.ps1
Start-Process .\ULangSetup.exe -Verb RunAs
```

Установщик помещает компилятор в `C:\Program Files\ULang++ 2.4.4`, регистрирует иконку `.upp` файлов и добавляет папку в PATH. После установки откройте **новый** терминал и введите `u++` или `upp` — это компилятор.

### Сборка и запуск программ

Создайте `main.upp`:
```ulang
func main() {
    println("Hello from ULang++!")
    x := 42
    println(x)
}
```

Скомпилируйте в нативный бинарник:
```powershell
ulang++ build main.upp
.\main.exe
```

Или скомпилируйте и запустите сразу:
```powershell
ulang++ run main.upp
```

### Команды CLI

| Команда | Использование | Описание |
|:---|:---|:---|
| `build` | `ulang++ build [-o <out>] [--target <t>] [--arch <arch>] [--gui] [--dll] <file>` | Компилирует .upp файл в нативный exe/DLL/ELF |
| `run` | `ulang++ run <file>` | Компилирует и запускает .upp файл |
| `check` | `ulang++ check <file>` | Запускает typechecker и семантическую диагностику |
| `ir` | `ulang++ ir <file>` | Выводит ULang++ Intermediate Representation |
| `parse` | `ulang++ parse <file>` | Парсит и выводит AST |
| `lex` | `ulang++ lex [--dump] <file>` | Токенизирует исходный код |
| `version` | `ulang++ version` | Выводит версию компилятора |

### Сборка ядра ОС

```ulang
// kernel.upp
use std.cpu
use std.idt

func kernel_main() {
    println("Hello from ring 0")
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
    loop {
        cpu.hlt()
    }
}
```

```powershell
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

`println()` в freestanding режиме выводит в VGA текстовый буфер и COM1. Автоматический тест: `bash scripts/test_boot.sh` (требует `g++` и QEMU).

---

## Особенности языка

### Типы и переменные

```ulang
// Явное указание типа
x: int = 42
y: float = 3.14
name: string = "ULang++"

// Вывод типа
value := 100
items := [1, 2, 3]

// Union types
data: int | string = "text"
optional: int | null = null

// Const и constexpr
const MAX_SIZE: int = 100
constexpr BUFFER_SIZE: int = 1024 * 8
```

### Структуры и классы

```ulang
struct Point {
    x: int
    y: int = 0
}

class Animal {
    pub name: string
    pub func speak() -> string {
        return "..."
    }
}

class Dog extends Animal {
    pub func speak() -> string {
        return "Гав!"
    }
}
```

### Функции и дженерики

```ulang
// Простая функция
func add(a: int, b: int) -> int {
    return a + b
}

// Дженерики (мономорфизация)
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string

// Перегрузка функций
func process(x: int) -> string {
    return "int: " + string(x)
}

func process(x: string) -> string {
    return "string: " + x
}
```

### Управляющие конструкции

```ulang
// If / elif / else
if score >= 90 {
    println("Отлично")
} elif score >= 75 {
    println("Хорошо")
} else {
    println("Удовлетворительно")
}

// Циклы
for i in 1..=10 {
    println(i)
}

items := ["a", "b", "c"]
for item in items {
    println(item)
}

while condition {
    // ...
}

// Match
enum Color { Red, Green, Blue }
c := Color.Red
match c {
    case Color.Red { println("Красный") }
    case Color.Green { println("Зелёный") }
    else { println("Другой") }
}
```

### Обработка ошибок

```ulang
// Создание ошибки
err("Сообщение об ошибке", code=1)

// Перехват ошибки
func safe_div(a: int, b: int) -> int {
    if b === 0 {
        err("Деление на ноль", code=1)
        return 0
    }
    return a / b
}

failure: error | null = null
safe_div(10, 0) ?>>> failure

if failure != null {
    println("Ошибка: " + failure.msg)
}

// Try / catch / finally
try {
    // код
} catch (e) {
    // обработка
} finally {
    // всегда выполняется
}
```

### Деструкторы и defer

```ulang
// Defer
func process() {
    ptr := mem.alloc(1024)
    defer mem.free(ptr)
    // ptr будет освобождён при выходе
}

// Деструкторы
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

## Стандартная библиотека

### Импорт модулей

```ulang
use std.io
use std.crypto
use std.json
use std.time
```

### Категории модулей

**Bare-metal / Низкоуровневые:**
- `std.io` — VGA и Serial I/O
- `std.cpu` — процессорные интринсики
- `std.mem` — управление памятью
- `std.idt` — Interrupt Descriptor Table
- `std.pic` — Programmable Interrupt Controller
- `std.pit` — Programmable Interval Timer
- `std.vga`, `std.serial`, `std.keyboard`, `std.pci` — аппаратные драйверы

**Кроссплатформенные:**
- `std.time` — время и задержки
- `std.crypto` — криптография (SHA-256, ChaCha20, AES, HMAC, PBKDF2, CSPRNG)
- `std.json` — JSON
- `std.string` — строки
- `std.stdlib` — стандартные функции
- `std.ctype` — символьная классификация

**Файлы и файловая система:**
- `std.fs`, `std.files` — файловые операции
- `std.tempfile` — временные файлы

**Сжатие и архивы:**
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.bz2`, `std.lzma`, `std.zstd`

**Сеть:**
- `std.net`, `std.socket`, `std.http`, `std.ssl`, `std.arp`, `std.ethernet`, `std.icmp`

**Форматы данных:**
- `std.csv`, `std.ini`, `std.xml`, `std.html`, `std.marshal`

**Утилиты:**
- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`

**И многие другие:** 85+ модулей всего.

---

## Целевые платформы

### Платформы (--target)

- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `freestanding-elf` — bare-metal kernel (Multiboot 1+2)
- `efi` — UEFI приложение
- `raw` / `bin` — сырой бинарник

### Архитектуры (--arch)

- `x86_64` (по умолчанию)
- `x86_32` / `i386`
- `arm64` / `aarch64`

### Примеры компиляции

```bash
# Windows exe
ulang++ build main.upp

# Linux ELF
ulang++ build --target linux/amd64 main.upp

# Bare-metal kernel
ulang++ build --target freestanding-elf -o kernel.elf kernel.upp

# UEFI приложение
ulang++ build --target efi -o BOOTX64.EFI boot.upp

# DLL
ulang++ build --dll -o mylib.dll mylib.upp

# GUI приложение
ulang++ build --gui -o app.exe main.upp
```

---

## Документация

- [README.md](README.md) — основной обзор на английском
- [docs/language_RU.md](docs/language_RU.md) / [docs/language_EN.md](docs/language_EN.md) — справочник языка
- [docs/stdlib_RU.md](docs/stdlib_RU.md) / [docs/stdlib_EN.md](docs/stdlib_EN.md) — стандартная библиотека
- [docs/cli_RU.md](docs/cli_RU.md) / [docs/cli_EN.md](docs/cli_EN.md) — руководство по CLI
- [docs/os_dev_EN.md](docs/os_dev_EN.md) — подробности по bare-metal разработке

---

## Текущие ограничения

На данный момент НЕ реализовано:
- Отдельный линковщик (нет объектных файлов, таблиц символов, relocs)
- Mark-sweep GC (существует в runtime/, но не линкуется)
- Green-thread scheduler (существует, но не линкуется)
- Value semantics (`T&` ссылки)
- Корутины/атомики (кроме базового async/await)
- Bare-metal: нет IDT handler dispatch, preemptive scheduling, виртуальной памяти, реальных файловых систем, syscalls, user mode (ring 3)
- Вывод `float` в `println()`

---

## Лицензия

ULang++ распространяется под лицензией [Apache License, Version 2.0](LICENSE). См. [NOTICE](NOTICE).
