# Спецификация языка ULang++

[English](language_EN.md) | [Русский](language_RU.md)

ULang++ — статически типизированный язык системного программирования с собственным AOT-компилятором на C++17. Он компилирует `.upp` исходники напрямую в PE32+ (Windows `.exe`/`.dll`), ELF32/ELF64 (Linux исполняемые файлы и `.so`), UEFI-приложения и freestanding/Multiboot ядра. Внешний линкер, CRT и libc не требуются.

Документ соответствует текущему компилятору в `compiler/src/`. Текущая версия — **2.4.4**.

---

## 1. Структура программы

Файл ULang++ содержит объявления и инструкции. Блоки задаются только фигурными скобками `{ ... }`; синтаксис с двоеточием и отступами (как в Python) не поддерживается. Инструкции разделяются переводом строки. Завершающая и пустая `;` отклоняются синтаксическим анализатором.

```ulang
#include <std.math>

func area(r: float) -> float {
    return math.PI * r * r
}

func main() {
    println("Площадь: " + string(area(2.0)))
}
```

Комментарии:
- Однострочные: `// комментарий`
- Многострочные: `/* комментарий */`

---

## 2. Переменные и типы

### Объявления

```ulang
x: int = 42
y: float = 3.14
name: string = "ULang++"
flag: bool = true

value := 100            // вывод типа int
msg := "hello"          // вывод типа string
items := [1, 2, 3]      // list[int]
x = 50                  // присваивание; статический тип не меняется

const MAX_SIZE: int = 100
constexpr BUFFER_SIZE: int = 1024 * 8   // compile-time константа
```

`const` проверяется typechecker'ом. `constexpr` вычисляет литералы, арифметику и сдвиги на этапе компиляции и отклоняет неконстантные инициализаторы.

### Встроенные типы

| Тип | Описание |
|---|---|
| `int` | 64-битное знаковое целое |
| `float` | число с плавающей точкой (IEEE 754 double) |
| `u32`, `u64`, `uint` | беззнаковые псевдонимы для FFI и сигнатур stdlib |
| `string` | строка UTF-8 с длиной |
| `bool` | `true` / `false` |
| `null` | null / отсутствие значения |
| `list[T]` | динамический массив; передаётся по ссылке |
| `map[K, V]` | ассоциативный массив |
| `blob` | двоичные данные |
| `secret` | значение с меткой секрета |
| `json` | динамическое JSON-значение |
| `error` | значение ошибки, создаваемое `err()` |
| `FileHandle` | дескриптор файла |
| `func` / тип функции | функция как значение первого класса |
| `T&` | ссылка на локальную переменную, параметр или элемент списка |
| `T?` | сокращённая запись nullable-типа |
| `T \| U` | union / nullable-тип |

Элементы `list[T]` изменяемы через параметры функции (ссылочная семантика). `T&` поддерживает ссылки на локальные переменные, параметры и элементы списков; возврат `T&` не поддерживается, а ссылка на элемент списка становится висячей при реаллокации списка.

### Литералы и строки

- Целые: десятичные, hex `0x`, binary `0b`, octal `0o`, разделители `_`.
- Float: десятичные дроби и экспоненты; суффиксы длительности вроде `ms` допустимы в timeout-выражениях.
- Строки: одинарные или двойные кавычки, тройные кавычки для многострочных, raw-строки `r"..."` или обратные кавычки `` `...` ``.
- F-строки: `f"Привет, {name}! {{литеральная скобка}}"` — выражения в `{}` преобразуются через `string(...)`; для литеральных скобок используйте `{{` и `}}`.

```ulang
name := "Мир"
println(f"Привет, {name}!")
```

---

## 3. Структуры, классы и перечисления

```ulang
struct Point {
    x: int
    y: int = 0
}

p := Point(10, 20)
println(p.x)
```

Классы поддерживают поля, методы и одиночное наследование через `extends`:

```ulang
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

dog := Dog("Бобик")
println(dog.speak())
```

Перечисления:

```ulang
enum Color { Red, Green, Blue }
c := Color.Red
```

Деструкторы вызываются при выходе локального значения из лексического блока или при `return`:

```ulang
struct Buffer {
    data: int | null = null

    func ~Buffer(self: Buffer) {
        if self.data != null {
            mem.free(self.data)
        }
    }
}
```

`defer expr` планирует очистку на всех путях возврата текущей функции.

---

## 4. Функции

```ulang
func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string, prefix: string = "Привет") -> string {
    return prefix + ", " + name
}

pub func exported_func() -> int {
    return 42
}
```

### Дженерики

Дженерики мономорфизируются в каждом месте вызова:

```ulang
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string
```

### Перегрузка

Функции можно перегружать по типам параметров, а операторы — функцией с именем оператора:

```ulang
func process(x: int) -> string { return "int: " + string(x) }
func process(x: string) -> string { return "string: " + x }

func +(a: Vec, b: Vec) -> Vec { /* ... */ }
```

### Функции как значения

```ulang
func add(a: int, b: int) -> int { return a + b }

f := add
result := f(10, 20)
```

Лямбды используют pipe-синтаксис с выражением тела:

```ulang
double := |n: int| n * 2
println(double(21))

identity := |value| value
println(identity("текст"))
```

Параметры лямбды могут быть типизированными или выводиться по контексту.

### Аргументы вызова

Аргументы могут быть позиционными, именованными (`name = value`) или типизированными для FFI (`arg: Type = value`):

```ulang
greet("Bob", prefix = "Hi")
extern_call(x: u32 = value)
```

---

## 5. Управляющие конструкции

`else if` не поддерживается как ключевая последовательность; используйте `elif`.

```ulang
if score >= 90 {
    println("Отлично")
} elif score >= 75 {
    println("Хорошо")
} else {
    println("Удовлетворительно")
}
```

Циклы:

```ulang
for i in 1..10 { println(i) }      // полуоткрытый [1, 10)
for i in 1..=10 { println(i) }     // включительный [1, 10]
for item in items { println(item) }
foreach item in items { println(item) }

while condition { /* ... */ }
loop { if done { break } }
for i in 0..10 {
    if i == 5 { continue }
}
```

Сопоставление с образцом использует `case` и `else` (НЕ `pattern =>`):

```ulang
match c {
    case Color.Red {
        println("Красный")
    }
    case Color.Green {
        println("Зелёный")
    }
    else {
        println("Другой")
    }
}
```

---

## 6. Операторы и выражения

- Арифметика: `+`, `-`, `*`, `/`, `%`, `**`
- Сравнения: `==`, `===`, `!=`, `<`, `<=`, `>`, `>=`
  - `==` выполняет сравнение значений (со специальной структурной обработкой строк и списков); `===` сейчас в большинстве случаев понижается так же и не является отдельным оператором идентичности ссылок.
- Логические: `and`, `or`, `not`
- Побитовые: `&`, `|`, `^`, `~`, `<<`, `>>`
- Диапазоны: `..` (полуоткрытый), `..=` (включительный)
- Union-типы: `T | U`
- Pipe: `value |> func` передаёт значение в функцию
- Потоковые/файловые операторы: `expr >> path` (дозапись), `expr >! path` (перезапись), `expr >>> var` (захват вывода в переменную)
- Захват ошибки: `call() ?>>> errVar`, `call() ?>> valueOrErr`
- Timeout-форма: выражение, за которым следует длительность (например `call() 500ms`), разбирается как timeout-выражение
- Фоновые/потоковые блоки: `@ba { ... }`, `@threads(N) { ... }` и транзакционный блок `tx { ... }`

Для строк и списков `==`/`===` сравнивают структурно; для пользовательских значений используется обычная операция равенства. Токена `!==` нет.

---

## 7. Обработка ошибок

### Значения ошибок и захват

```ulang
err("Сообщение об ошибке", code=1)

func safe_div(a: int, b: int) -> int {
    if b == 0 {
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
```

### Try / Catch / Finally / Throw

```ulang
try {
    // код, который может завершиться ошибкой
} catch (e) {
    // обработка; типизированная форма: catch (e: SomeType)
} finally {
    // выполняется всегда
}

func validate(x: int) {
    if x < 0 {
        throw "x должен быть положительным"
    }
}
```

`throw` без активного `try` / `?>>>`, неудачный `assert` и выход за границы массива завершают программу с сообщением и кодом выхода 1. `catch (e: Type)` фильтрует по статическому типу выброшенного значения. Повторный выброс (rethrow) и несколько последовательных типизированных обработчиков пока не поддерживаются.

---

## 8. Модули и импорт

Поддерживаются стили `#include` и `use`/`import`:

```ulang
#include <std.math>
#include <std.crypto>
#include <std.json>

// необязательный псевдоним
#include <std.path> as p

// угловые include без std. разрешаются в std.<name>, если модуль есть: <io> -> std.io
#include <io>

// относительный исходный файл
#include <./local_module.upp>

// современная форма со списком символов / псевдонимом
use std.string
use std.io as io
```

Объявления `pub` экспортируются из модулей и разделяемых библиотек. Объявления без `pub` приватны для модуля. Поддерживаются `pub func`, `pub struct`, `pub class`, `pub const` и аналогичные формы.

Аппаратные и системные модули находятся в собственных пространствах имён:
- `std.*` — переносимые модули в `std/`
- `sys.*` — системные модули в `sys/` (`sys.fs`, `sys.os`, `sys.environ`, `sys.errno`, `sys.signal`, `sys.mmap`, `sys.time`, `sys.threading`, `sys.multiprocessing`, `sys.udll`, `sys.win32`)
- `hw.*` — аппаратные модули в `hw/` (`hw.idt`, `hw.pic`, `hw.pit`, `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci`, `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3`)

Совместимые перенаправления: `std.threading` и `std.multiprocessing` разрешаются в исходники `sys.*`. Остальные `sys.*` и `hw.*` требуют своего пространства имён.

---

## 9. Встроенные функции

### Ввод/вывод
- `print(...)` — вывод без новой строки
- `println(...)` — вывод с новой строкой (поддерживает строки, целые, float и значения, преобразуемые в строку)
- `input(prompt?)` — ввод с консоли
- `console(...)` — консольный помощник

### Строки и преобразования
- `len(x)` — длина строки/списка
- `string(x)` — преобразовать в строку
- `int(x)` — преобразовать в int
- `float(x)` — преобразовать во float

### Коллекции
- `len(list)`, `append(list, elem)`, `push(list, elem)`, `pop(list)`

### Математика и система
- `abs(x)`, `min(a, b)`, `max(a, b)`
- `sleep(ms)`, `exit(code)`, `assert(cond)`

Компилятор также предоставляет `__async_*` помощники, используемые при понижении async, и нативные помощники вида `__native_*` в таблице сигнатур.

---

## 10. Декораторы и атрибуты компилятора

Декораторы записываются как `@name` или `@name(arg)`. Компилятор распознаёт следующие атрибуты:

| Атрибут | Цели | Значение |
|---|---|---|
| `@inline` / `@always_inline` | функция | предпочитать встраивание |
| `@noinline` | функция | запретить встраивание |
| `@hot` | функция | увеличить бюджет встраивания |
| `@cold` | функция | пометить холодной и запретить встраивание |
| `@packed` | struct, class | упакованная структура (применяется к struct) |
| `@align(N)` | функция, struct, class, переменная | выравнивание; степень двойки от 1 до 65536 (padding входа функции) |
| `@section("name")` | функция, переменная | имя секции метаданных |
| `@link_name("name")` | функция, переменная | имя символа/метаданные |
| `@deprecated` / `@deprecated("reason")` | любое объявление | предупреждение при использовании |

Неизвестные декораторы игнорируются. `@inline` вместе с `@noinline` вызывает диагностику. Проверка атрибутов выдаёт предупреждения при неверных аргументах или цели; неверные значения пропускаются.

```ulang
@inline
func fast_path(x: int) -> int {
    return x + 1
}

@deprecated("use new_api")
func old_func() -> int {
    return 0
}

@packed
struct Header {
    tag: u32
    len: u32
}
```

---

## 11. Headerless FFI через `@extern`

Отдельная директива `@extern("library")` включает неявные FFI-объявления для неразрешённых вызовов, следующих за ней (до конца области/программы):

```ulang
@extern("libm.so.6")
func use_math(x: float) -> int {
    // неразрешённый вызов синтезируется как внешний импорт из libm.so.6
    return (int)some_libm_function(x)
}
```

- Парсер распознаёт отдельный `@extern("lib")` как `ExternDirectiveStatement`, если следующий токен не начинает объявление. Как декоратор объявления он применяется к этому объявлению.
- Typechecker автоматически синтезирует `isExternDll`-функцию для неразрешённых вызовов при активной extern-библиотеке. Типы аргументов берутся из аргументов вызова; неизвестные/опущенные типы приводятся с предупреждением (`implicit FFI conversion of argument N ...`). Возвращаемый тип берётся из контекста или по умолчанию `int` (64-битный).
- Lowering создаёт `externImports` (`dllName`, `exportName`); PE и ELF писатели формируют импорты/релокации. Тело для синтезированной внешней функции не требуется и не генерируется.
- Аргументы вызова могут быть FFI-типизированы: `f(x: u32 = value)`.
- x64 backend передаёт `float`/`f64` аргументы в XMM-регистрах и переносит внешний `f64`-результат из XMM0 в RAX.

---

## 12. Dunder-константы и метаданные

Компилятор предоставляет следующие глобальные идентификаторы:

| Имя | Тип | Значение |
|---|---|---|
| `__file__` | `string` | путь к исходному файлу |
| `__dir__` | `string` | директория исходного файла |
| `__dirname__` | `string` | имя директории |
| `__name__` | `string` | имя модуля/программы |
| `__version__` | `string` | версия компилятора (`2.4.4`) |
| `__line__` | `int` | текущая строка исходника |
| `__column__` | `int` | текущий столбец |
| `__os__` | `string` | целевая ОС (`windows`, `linux`, ...) |
| `__arch__` | `string` | целевая архитектура |
| `__exe__` | `string` | путь выходного исполняемого файла |
| `__argv__` | `list[string]` | аргументы командной строки |
| `__compiled__` | `bool` | флаг компилируемого режима |

`__line__` и `__column__` вычисляются позиционно в месте использования. Имена вида `__...__` зарезервированы.

---

## 13. Async, конкурентность и интерфейсы

### Async / Await

Компилятор поддерживает `async func`, `await`, `__async_spawn`, `__async_await`, `__async_task_id`, `__async_sleep_ms`, `__async_yield`, `__async_wait_all` и `Future[T]`. Lowering генерирует операции spawn/await/cancel/is-done/sleep, а x64 backend содержит runtime-помощники и кооперативный планировщик. `std.asyncio` предоставляет API задач, каналов, мьютексов и event loop.

### Фоновые блоки

```ulang
@ba {
    // изолированная фоновая задача; опционально timeout/ограничение памяти
}

@threads(4) {
    // управляемый пул рабочих потоков
}

tx {
    // транзакционный блок
}
```

### Интерфейсы

Интерфейсы и трейты разбираются и имеют проверки назначаемости на уровне типов, но доступ к членам/методам через значение интерфейсного типа не полностью реализован в typechecker и lowerer. В продакшн-коде предпочитайте структуры, классы или указатели на функции.

---

## 14. Цели компиляции и backend'ы

Строки target в CLI сопоставляются по подстроке:

**Hosted (со стандартной библиотекой):**
- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `windows/arm64` — PE32+ exe для Windows ARM64
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `linux/arm64` — ELF64 для Linux ARM64
- `windows/amd64/dll`, `linux/amd64/so` или имя выхода с `.dll`/`.so` включает сборку разделяемой библиотеки

**Bare-metal / разработка ОС:**
- `linux/amd64/multiboot` / `windows/amd64/multiboot` — сейчас идут по обычному ELF/PE пути, если target не содержит также `freestanding`/`baremetal`/`kernel`; freestanding x86-64 путь (`*/amd64/freestanding`) вызывает `linkMultibootELF`
- `linux/arm64/freestanding` / `windows/arm64/freestanding` — freestanding ARM64 ELF
- суффикс `raw`/`bin` даёт сырой бинарник только внутри freestanding-ветки

**UEFI:**
- `*/amd64/efi` (или target с `efi`/`uefi`) — UEFI-приложение (x86_64)
- `*/arm64/efi` — UEFI-приложение (ARM64)

**Архитектуры (`--arch`):**
- `x86_64` (по умолчанию)
- `x86_32` / `i386` (32-битный x86; в этом пути только Linux/ELF)
- `arm64` / `aarch64`

**Разделяемые библиотеки:**
```bash
ulang++ build --dll -o mylib.dll mylib.upp
ulang++ build --dll -o mylib.so mylib.upp
```

Флагов `--efi`, `--multiboot`, `--freestanding` нет; используйте `--target`.

---

## 15. Bare-metal разработка

```ulang
#include <std.cpu>
#include <std.mem>
#include <hw.idt>

func kernel_main() {
    println("Hello from ring 0")
    cpu.cli()
    cpu.hlt()
}
```

Команды сборки (именно `multiboot` target описан в `os_dev_EN.md` для загрузочного образа):

```bash
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio
```

Поддерживаемые интринсики (`std.cpu`):
- `cpu.cli()`, `cpu.sti()`, `cpu.hlt()`, `cpu.pause()`
- `cpu.in8(port)`, `cpu.in16(port)`, `cpu.in32(port)`
- `cpu.out8(port, val)`, `cpu.out16(port, val)`, `cpu.out32(port, val)`
- `cpu.read_cr0()`, `cpu.write_cr0(val)`, `cpu.read_cr2()`, `cpu.read_cr3()`, `cpu.write_cr3(val)`, `cpu.read_cr4()`, `cpu.write_cr4(val)`
- `cpu.invlpg(addr)`, `cpu.wrmsr(msr, val)`, `cpu.rdmsr(msr)`, `cpu.cpuid(eax, ecx)`, `cpu.cpuid_eax/ebx/ecx/edx(eax, ecx)`, `cpu.lidt(addr)`, `cpu.lgdt(addr)`, `cpu.ltr(sel)`, `cpu.iret()`, `cpu.eret()`
- `cpu.wfi()`, `cpu.swapgs()`, `cpu.sysretq()`, `cpu.rdtsc()`, `cpu.ud2()`, `cpu.syscall(...)`
- `cpu.atomic_load(addr)`, `cpu.atomic_store(addr, val)`, `cpu.atomic_add(addr, val)`, `cpu.atomic_cas(addr, old, new)`
- ARM64: `cpu.dsb()`, `cpu.dmb()`, `cpu.isb()`, `cpu.mfence()`, `cpu.wfe()`, `cpu.sev()`
- ARM64 системные регистры: `cpu.read_vbar_el1()`, `cpu.write_vbar_el1(val)`, `cpu.read_ttbr0_el1()`, `cpu.write_ttbr0_el1(val)`, `cpu.read_ttbr1_el1()`, `cpu.write_ttbr1_el1(val)`, `cpu.read_sctlr_el1()`, `cpu.write_sctlr_el1(val)`, `cpu.read_tcr_el1()`, `cpu.write_tcr_el1(val)`, `cpu.read_mair_el1()`, `cpu.write_mair_el1(val)`, `cpu.read_elr_el1()`, `cpu.write_elr_el1(val)`, `cpu.read_spsr_el1()`, `cpu.write_spsr_el1(val)`, `cpu.read_esr_el1()`, `cpu.read_far_el1()`, `cpu.read_sp()`, `cpu.write_sp(val)`
- Переход в userspace: `cpu.enter_userspace(rip, rsp, rflags, cs, ss)`
- Заглушки прерываний/сисколлов: `cpu.isr_stub(handler, vector)`, `cpu.syscall_stub(handler, vector)`

Аппаратные модули находятся в `hw.*`: `hw.idt`, `hw.pic`, `hw.pit`, `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci`, `hw.fat32`, `hw.iso9660`, `hw.elf_loader`, `hw.ringbuf`, `hw.bitmap`, `hw.arp`, `hw.ethernet`, `hw.icmp`, `hw.ring3`.

---

## 16. Ограничения

Сейчас НЕ реализовано или реализовано частично:
- Отдельный линкер (нет объектных файлов, таблиц символов, релокаций; только прямые писатели контейнеров)
- Mark-sweep GC (host-runtime помощники не линкуются в сгенерированные программы)
- Value semantics за пределами `T&`; возврат `T&` не поддерживается
- Полная динамическая диспетчеризация интерфейсов/трейтов (разбираются и проверяются типами, доступ к членам не полностью реализован)
- Rethrow и несколько последовательных типизированных catch-обработчиков
- Bare-metal: нет полноценного IDT handler dispatch, вытесняющего планировщика, менеджера виртуальной памяти, реальных файловых систем или syscall-runtime в загрузочном образе; переход в Ring 3 доступен через `cpu.enter_userspace`
- SIMD-векторизация генерируется IR-оптимизатором только для x86-64; ARM64 и x86-32 backend'ы не реализуют SIMD-операции
- Функции `sys.signal` сейчас являются no-op заглушками
- Метаданные атрибутов `@section` / `@link_name` разбираются и хранятся, но ещё не всеми линкерами/codegen используются
- Модули сжатия `std.bz2`, `std.lzma`, `std.zstd` используют собственные ограниченные форматы/обёртки, а не полноценные bzip2/LZMA/Zstandard
- Часть встроенных записей `std.*` — только сигнатуры typechecker'а без нативной реализации

---

## 17. Пример полной программы

```ulang
#include <std.math>

struct Counter {
    value: int = 0

    func increment(self: Counter) {
        self.value = self.value + 1
    }
}

func area(r: float) -> float {
    return math.PI * r * r
}

func main() {
    counter := Counter()
    for i in 0..10 {
        counter.increment()
    }
    println("Счётчик: " + string(counter.value))
    println("Площадь круга: " + string(area(5.0)))
}
```

---

## 18. Ring 3 (пользовательский режим)

Hosted-программы ULang++ исполняются в Ring 3 под управлением ОС. Фасад Ring 3 находится в `hw/ring3.upp` и импортируется как `hw.ring3`; он оборачивает `sys.*`, `std.env`, `sys.fs`, `std.process`, `sys.multiprocessing`, `sys.threading` и `sys.time`:

```ulang
#include <hw.ring3>

func main() {
    println("PID: " + string(ring3.getpid()))
    println("CPUs: " + string(ring3.process_cpu_count()))
    println("cwd: " + ring3.get_working_dir())

    path := ring3.join_path(ring3.get_working_dir(), "ring3_demo.txt")
    _ := ring3.write_file(path, "hello from ring 3")
    println("size: " + string(ring3.file_size(path)))
    println("read: " + ring3.read_file(path))

    println("thread: " + string(ring3.thread_current_id()))
    ring3.sleep_ms(1)
}
```

Основные группы функций:
- **Процесс:** `ring3.getpid()`, `ring3.exit_process(code)`, `ring3.process_spawn(cmd)`, `ring3.process_alive(p)`, `ring3.process_join(p)`, `ring3.process_terminate(p)`, `ring3.process_cpu_count()`
- **Окружение:** `ring3.getenv(name)`, `ring3.setenv(name, value)`, `ring3.get_working_dir()`
- **Файловая система:** `ring3.exists`, `ring3.is_file`, `ring3.is_dir`, `ring3.listdir`, `ring3.file_size`, `ring3.read_file`, `ring3.write_file`, `ring3.join_path`, `ring3.parent_dir`
- **Потоки и время:** `ring3.thread_current_id()`, `ring3.thread_yield()`, `ring3.thread_spawn(entry, arg)`, `ring3.thread_join(t)`, `ring3.thread_is_finished(t)`, `ring3.sleep_ms(ms)`, `ring3.uptime_ms()`

В bare-metal ядре переход из Ring 0 в Ring 3 выполняется через `cpu.enter_userspace(rip, rsp, rflags, cs, ss)` (`iretq` с селекторами пользовательского режима). `hw.ring3` в ядре недоступен — он рассчитан на программу, уже запущенную ОС.
