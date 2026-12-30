# Язык программирования ULang++

[English](README.md) | [Русский](README_RU.md) | [GitHub](https://github.com/ulangpp/ULang-)

**ULang++** — это статически типизированный язык системного программирования с собственным AOT-компилятором на C++. Поддерживает bare-metal разработку ОС, компиляцию в нативные бинарники (PE32+, ELF32/ELF64, UEFI), и имеет встроенную стандартную библиотеку (**без внешнего линковщика и libc**).

---

## Ключевые возможности

- **Самодостаточный компилятор**: собственный лексер, парсер, typechecker, SSA-like IR, генератор машинного кода (x86-64, x86-32, ARM64) и прямые генераторы форматов PE32+ (`.exe`), ELF32/ELF64, UEFI (`EFI_APPLICATION`) и Multiboot 1+2.
- **Bare-metal и разработка ОС**:
  - процессорные интринсики Ring 0 (`std.cpu`: `cli/sti/hlt/pause`, `in8/16/32`, `out8/16/32`, `read/write_cr0/cr2/cr3`, `invlpg`, `rdmsr/wrmsr`, `cpuid`, `lidt`, `iret`);
  - прямой доступ к физической памяти и MMIO (`std.mem`: `read_u8/16/32/64`, `write_u8/16/32/64`);
  - таргет `--target linux/amd64/freestanding` (или другой target с `freestanding`/`baremetal`/`kernel`) собирает Multiboot 1+2 образ под QEMU/GRUB с входом в `kernel_main`. Отдельных флагов `--efi`, `--multiboot`, `--freestanding` нет; цель выбирается через `--target`.
- **Возможности языка**:
  - дженерики (`func identity[T](x: T) -> T`), перегрузка функций и операторов (`func +(a: Vec, b: Vec)`);
  - `const` и compile-time `constexpr`;
  - детерминированное управление ресурсами: `defer`, блочные деструкторы `func ~Foo(self: Foo)` и free-list аллокатор `mem.alloc` / `mem.free`;
  - исключения `try / catch / finally / throw` с раскруткой деструкторов;
  - первоклассные значения-функции (`f := bump; f()`);
  - атрибуты компилятора (`@inline`, `@noinline`, `@hot`, `@cold`, `@packed`, `@align`, `@section`, `@link_name`, `@deprecated`), headerless FFI через `@extern("library")`, f-строки, dunder-константы и ссылки `T&` на локальные переменные/параметры/элементы списков.
- **Стандартная библиотека**: 87 отслеживаемых `.upp` модулей (60 в `std/`, 16 в `hw/`, 11 в `sys/`) плюс встроенные модули и сигнатуры typechecker'а для криптографии, файлов, сети, сжатия, bare-metal драйверов и других задач.
- **Оптимизатор**: constant folding, SROA, copy propagation, DCE, локальный CSE, LICM, TCO, встраивание функций и рекурсивных функций, развёртка циклов и x86-64 SIMD-векторизация (`-OH`, `-OM`, `-e <isa>`, `--dump-ir`).
- **Менеджер пакетов**: встроенный менеджер `ulang.toml`/`ulang.lock` (`init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search`) на базе `git` и опционально `curl`.
- **Динамическое связывание (DLL/SO)**: Компиляция Win64 PE32+ DLL и Linux ELF `.so` (`--dll` / `-o *.dll` / `-o *.so`) с реальными экспортами и метаданными модулей.

---

## Почему стоит выбрать ULang++ вместо C или Go?

ULang++ занимает нишу ровно между **C** (прямой доступ к железу, отсутствие GC, ядра ОС) и **Go** (простой синтаксис, быстрая компиляция и богатая стандартная библиотека «из коробки»):

### Сравнение с C и Go

| Критерий | **C** | **Go** | **ULang++** |
|---|---|---|---|
| **Внешний линкер и SDK** | Нужны (`ld`, `link.exe`, CRT, libc) | Встроенный | **Без SDK компилятора/линкера** (встроенные писатели PE/DLL/ELF/EFI/Multiboot; менеджеру пакетов нужен `git`) |
| **Сборщик мусора (GC)** | Нет (ручной `malloc`/`free`) | Трассирующий GC в каждом бинарнике | **Нет** — детерминированный RAII (`~Type` + `defer`) и free-list аллокатор |
| **Bare-metal / Ring-0 / UEFI** | Да | Не рассчитан на Ring-0 / Multiboot / EFI | **Нативно** (`--target .../freestanding` / `.../efi`, `std.cpu`, `hw.idt`) |
| **Сборка `.dll` / `.so`** | Нативно | Требует `cgo` (`-buildmode=c-shared`) | **Нативно через `--dll`** (EAT/relocs в PE32+, ELF64 `.so`, `pub func`) |
| **Безопасность строк и массивов** | Сырые указатели, `char*` до `\0` | Проверки границ + слайсы/строки | `list[T]` с проверкой границ, UTF-8 `string` с длиной, сужение `T \| null` |
| **Дженерики и перегрузка** | Макросы / `_Generic` | Дженерики без перегрузки | **Мономорфизация `[T]`, перегрузка функций и операторов (`+`, `-`, `*`)** |
| **Многопоточность и Async** | Ручные pthreads / Win32 API | Горутины + каналы | **И файберы** (`async/await`, `ba/wait`, `std.asyncio`), **и потоки ОС** (`std.threading`/`sys.threading`) + `cpu.atomic_*` |
| **Стандартная библиотека** | Минимальный libc | Большая stdlib | **87 отслеживаемых `.upp` модулей** (60 `std/`, 16 `hw/`, 11 `sys/`) + встроенные модули (Crypto, HTTP, SQLite3, JSON, сжатие, OSDev-помощники; часть модулей неполная/только сигнатуры) |

### Сильные стороны ULang++ относительно C
- **Никаких внешних компиляторов, линкеров и libc:** чтобы собрать или кросс-скомпилировать проект на C, нужны `gcc`/`clang`, Windows SDK и CRT. В ULang++ один файл `ulang++` сразу выдаёт Win64 `.exe`/`.dll`, Linux ELF64/`.so`, ARM64-бинарники, UEFI `.efi` и Multiboot-ядра.
- **Весь контроль уровня Ring-0 без рутинных ловушек C:** сохраняются интринсики `in8`/`out8`, `CR0`–`CR4`, `lidt`, `rdmsr`, `ud2`, MMIO и атомики — но поверх них есть неизменяемые UTF-8 строки, проверка границ `list[T]`, RAII-деструкторы (`func ~Buf`), `defer`, `try/catch/finally`, `match`, `constexpr` и сужение типов `T | null`.
- **Батарейки в комплекте:** JSON, SQLite3, SHA-256, ChaCha20, AEAD, TLS, HTTP, zlib/gzip/tar/zip доступны в `std.*`, локальные библиотеки можно ставить через `ulang-lib`, а удалённые зависимости — встроенным менеджером пакетов (`ulang++ install` в проекте с `ulang.toml`; сеть опциональна).

### Сильные стороны ULang++ относительно Go
- **Нет GC и тяжёлого рантайма — предсказуемая задержка:** Go вшивает сборщик мусора и планировщик в каждый бинарник. В ULang++ сборщика мусора нет, ресурсы освобождаются детерминированно (`defer` + `~Type`).
- **Настоящий OS Dev, UEFI и freestanding:** Go не предназначен для загрузки ядер в QEMU/GRUB или сборки чистых `EFI_APPLICATION`. ULang++ собирает эти цели нативно через `--target` (`.../freestanding` для Multiboot/freestanding, `.../efi` для UEFI) без внешней среды выполнения.
- **Честные нативные `.dll` и `.so` без `cgo`:** достаточно флага `--dll` и модификатора `pub func`, чтобы получить полноценную библиотеку с таблицей экспортов PE32+ / ELF64; помощники для динамических библиотек доступны в `sys.udll` и встроенных сигнатурах `std.udll`.
- **Выразительность там, где Go ограничивает:** перегрузка функций и операторов, compile-time `constexpr`, `enum` + `match`, f-строки, dunder-константы (`__os__`, `__arch__`, `__line__`), исключения `try/catch/finally` + ошибки-значения (`?>>>`) и прямой выбор между кооперативными файберами и нативными потоками ОС.

### Скорость компиляции, запуска и размер бинарников (`benchmarks/` на Windows x86_64)

Честные замеры на локальной машине по файлам из `benchmarks/` (`ulang++ 2.4.4`, `g++ -O2`, `Go`):

| Показатель | **C++ (`g++ -O2`)** | **Go** | **ULang++ 2.4.4** |
|---|---|---|---|
| **Время компиляции (`fib`)** | 547.0 мс | 148.6 мс | **10.8 мс** (~14x быстрее Go, ~50x быстрее `g++`) |
| **Размер `.exe` на выходе** | 40.6 КБ | 2 447.5 КБ (~2.4 МБ) | **9.5 КБ** (~4x меньше C++, ~257x меньше Go) |
| **Цикл + constant folding (`arithmetic`, 100k итераций + старт)** | 10.5 мс | 10.0 мс | **5.0 мс** |
| **Наивная двойная рекурсия (`fib(40)`)** | 169.0 мс (`-O0`: 533.6 мс) | 490.0 мс | **408.5 мс** (быстрее Go и `g++ -O0`; хвостовая рекурсия сворачивается в цикл через TCO) |

**Итог по скорости:** ULang++ кратно выигрывает по **скорости сборки (~11 мс)**, **холодному старту (~5 мс вместе с процессом)**, **размеру бинарника (9.5 КБ)**, а теперь ещё и **обгоняет Go и `g++ -O0` на наивной двойной рекурсии (`fib(40)`: 408.5 мс против 490.0 мс и 533.6 мс)** благодаря двухуровневому распределению регистров (`volatile` + `callee-saved`), пропуску `rbp`-фрейма, fast-path возврату без пролога для базовых веток и `lea`/прямому слиянию `RAX`. Быстрее остаётся только `g++ -O2` (`169.0 мс`), который превращает одну из веток рекурсии в цикл с аккумулятором.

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
| `build` | `ulang++ build [-o <out>] [--target <t>] [--arch <arch>] [--gui] [--dll] [-OH] [-OM] [-e <isa>] [--dump-ir] [--time-passes] <file>` | Компилирует .upp файл в нативный exe/DLL/ELF/EFI/freestanding образ |
| `run` | `ulang++ run [--time-passes] <file>` | Компилирует и запускает .upp файл |
| `check` | `ulang++ check <file>` | Запускает typechecker и семантическую диагностику |
| `ir` | `ulang++ ir [--no-opt] <file>` | Понижает, оптимизирует и выводит IR ULang++ |
| `parse` | `ulang++ parse <file>` | Парсит и выводит AST |
| `lex` | `ulang++ lex [--dump] <file>` | Токенизирует исходный код |
| `lib` | `ulang++ lib <cmd> [options]` | Делегирует внешнему `ulang-lib`/`ulib` |
| `init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search` | см. `docs/cli_RU.md` | Встроенный менеджер пакетов `ulang.toml` |
| `version` | `ulang++ version` | Выводит версию компилятора (`2.4.4`) |
| `--help-all` | `ulang++ --help-all` | Подробная справка по всем командам/опциям |

### Сборка ядра ОС

```ulang
// kernel.upp
#include <std.cpu>
#include <hw.idt>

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
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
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
#include <std.io>
#include <std.crypto>
#include <std.json>
#include <std.time>
```

### Категории модулей

**Bare-metal / Низкоуровневые:**
- `std.io` — VGA и Serial I/O
- `std.cpu` — процессорные интринсики (встроенный)
- `std.mem` — управление памятью (встроенный)
- `hw.idt` — Interrupt Descriptor Table (`#include <hw.idt>`)
- `hw.pic` — Programmable Interrupt Controller
- `hw.pit` — Programmable Interval Timer
- `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci` — аппаратные драйверы
- `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3` — остальные аппаратные модули

**Кроссплатформенные:**
- `std.time` (встроенный API даты/времени) и `sys.time` (время/сон/форматирование ОС)
- `std.crypto` — исходники и сигнатуры криптографии (SHA-256, ChaCha20, HMAC, PBKDF2, CSPRNG; часть сигнатур не имеет нативной реализации)
- `std.json` — помощники и сигнатуры JSON
- `std.string` — строковые помощники
- `std.stdlib` — стандартные функции
- `std.ctype` — символьная классификация

**Файлы и файловая система:**
- `sys.fs` — файловые операции ОС (`join_path`, `exists`, `read_text`, `write_text`, листинг, каталоги, ...)
- `std.files`, `std.tempfile` — дополнительные файловые помощники
- `std.path` — встроенный модуль путей

**Сжатие и архивы:**
- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib`, `std.bz2`, `std.lzma`, `std.zstd`
- Оговорка: `std.bz2` (`UBZ1`), `std.lzma` (обёртка над zstd) и `std.zstd` (`UZS1`) — ограниченные собственные форматы, а не полноценные bzip2/LZMA/Zstandard.

**Сеть:**
- `std.net`, `std.socket`, `std.http`, `std.ssl`
- Протокольные помощники: `hw.arp`, `hw.ethernet`, `hw.icmp`

**Форматы данных:**
- `std.csv`, `std.ini`, `std.xml`, `std.html`, `std.marshal`

**Утилиты:**
- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`

**Системное пространство (`sys/`):** `environ`, `errno`, `fs`, `mmap`, `multiprocessing`, `os`, `signal`, `threading`, `time`, `udll`, `win32`. Только `std.threading` и `std.multiprocessing` перенаправляются в `sys.*`.

**И многие другие:** 87 отслеживаемых `.upp` модулей всего (60 в `std/`, 16 в `hw/`, 11 в `sys/`) плюс встроенные модули и сигнатуры typechecker'а.

---

## Целевые платформы

### Платформы (--target)

**Хостинг (со стандартной библиотекой):**
- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `windows/arm64` — PE32+ exe для Windows ARM64
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `linux/arm64` — ELF64 для Linux ARM64

**Bare-metal / Разработка ОС:**
- Target с `freestanding`, `baremetal` или `kernel` выбирает freestanding-ветку:
  - `windows/amd64/freestanding` / `linux/amd64/freestanding` — x86-64 freestanding путь вызывает писатель Multiboot ELF
  - `windows/arm64/freestanding` / `linux/arm64/freestanding` — freestanding ARM64 ELF
- `windows/amd64/multiboot` / `linux/amd64/multiboot` принимаются, но сейчас не содержат `freestanding` и попадают в обычный hosted ELF/PE путь; для загрузочного образа используйте target с `freestanding`/`kernel`.

**UEFI Firmware:**
- `windows/amd64/efi` / `linux/amd64/efi` — UEFI приложение (x86_64)
- `windows/arm64/efi` / `linux/arm64/efi` — UEFI приложение (ARM64)

**Сырой бинарник:**
- `raw` / `bin` в target — сырой бинарник только внутри freestanding-ветки (архитектура из `--arch`)

### Архитектуры (--arch)

- `x86_64` (по умолчанию)
- `x86_32` / `i386` (32-битный x86, только Linux)
- `arm64` / `aarch64`

### Примеры компиляции

```bash
# Windows exe (родная платформа)
ulang++ build main.upp

# Linux ELF (родная платформа)
ulang++ build main.upp

# Кросс-компиляция Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# Кросс-компиляция в ARM64
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Bare-metal kernel (freestanding x86-64 → Multiboot ELF)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp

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

## Документация

- **Веб-сайт документации (RU):** https://ulangpp.github.io/ULang-/
- **Documentation Website (EN):** https://ulangpp.github.io/ULang-/en/
- [README.md](README.md) — основной обзор на английском
- [docs/language_RU.md](docs/language_RU.md) / [docs/language_EN.md](docs/language_EN.md) — справочник языка
- [docs/stdlib_RU.md](docs/stdlib_RU.md) / [docs/stdlib_EN.md](docs/stdlib_EN.md) — стандартная библиотека
- [docs/cli_RU.md](docs/cli_RU.md) / [docs/cli_EN.md](docs/cli_EN.md) — руководство по CLI и менеджеру пакетов
- [docs/architecture_RU.md](docs/architecture_RU.md) / [docs/architecture_EN.md](docs/architecture_EN.md) — архитектура компилятора
- [OPTIMIZATIONS.md](OPTIMIZATIONS.md) — проходы оптимизатора и флаги
- [docs/os_dev_EN.md](docs/os_dev_EN.md) — подробности по bare-metal разработке

---

## Текущие ограничения

На данный момент НЕ реализовано или реализовано частично:
- Отдельный линковщик (нет объектных файлов, таблиц символов, релокаций; только прямые писатели контейнеров)
- Mark-sweep GC (host-runtime помощники не линкуются в сгенерированные программы) и green-thread scheduler
- Полная диспетчеризация методов интерфейсов/трейтов (интерфейсы разбираются и проверяются типами, но доступ через интерфейсное значение неполон)
- Rethrow и несколько последовательных типизированных `catch`-обработчиков
- Bare-metal: нет полноценного IDT handler dispatch, вытесняющего планировщика, менеджера виртуальной памяти, реальных файловых систем или syscall-runtime; переход в Ring 3 доступен через `cpu.enter_userspace`. В hosted-программах доступен `hw.ring3` (не `std.ring3`)
- SIMD codegen только для x86-64; ARM64 и x86-32 backend'ы не реализуют SIMD IR-операции
- Функции `sys.signal` — no-op заглушки; модули сжатия `std.bz2`/`std.lzma`/`std.zstd` используют ограниченные собственные форматы; часть встроенных сигнатур не имеет нативной реализации
- `list[T]` передаётся по ссылке (изменение элементов внутри функции меняет список вызывающего)
- `T&` работает для локальных переменных, параметров и элементов списка, но возврат `T&` не поддерживается; ссылка на элемент списка (`r: T& = xs[i]`) держит сырой адрес и протухает при реаллокации

---

## Лицензия

ULang++ распространяется под лицензией [Apache License, Version 2.0](LICENSE). См. [NOTICE](NOTICE).
