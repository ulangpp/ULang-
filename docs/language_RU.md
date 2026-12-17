# Спецификация языка ULang++

[English](language_EN.md) | [Русский](language_RU.md)

ULang++ — это статически типизированный язык системного программирования с собственным AOT-компилятором на C++. Поддерживает bare-metal разработку ОС, компиляцию в нативные бинарники (PE32+, ELF32/ELF64, UEFI), и имеет встроенную стандартную библиотеку.

---

## 1. Структура программы

Программа на ULang++ состоит из инструкций. Язык поддерживает два синтаксиса блоков:
- Фигурные скобки: `{ ... }`
- Отступы с двоеточием: `:` + 4 пробела (как в Python)

### Примеры

```ulang
#include <std.math>

// Синтаксис со скобками
func area(r: float) -> float {
    return math.PI * r * r
}

// Синтаксис с отступами
func greeting(name: string):
    if len(name) == 0:
        println("Привет, Гость!")
    else:
        println("Привет, " + name + "!")
```

### Комментарии
- Однострочные: `// комментарий`
- Многострочные: `/* комментарий */`

---

## 2. Переменные и типы

### Объявление переменных

```ulang
// Явное указание типа
x: int = 42
y: float = 3.14
name: string = "ULang++"
flag: bool = true

// Вывод типа (:=)
value := 100           // int
msg := "hello"         // string
items := [1, 2, 3]     // list[int]

// Присваивание (не меняет тип)
x = 50
```

### Встроенные типы

- `int` — 64-битное целое число
- `float` — число с плавающей точкой
- `string` — строка (UTF-8)
- `bool` — булево значение (`true`, `false`)
- `null` — отсутствие значения
- `list[T]` — динамический массив (например, `list[int]`)
- `map[K, V]` — ассоциативный массив (например, `map[string, int]`)
- `func` — тип функции

### Union types

```ulang
// Переменная может быть int или string
data: int | string = "text"

// Nullable тип
value: int | null = null
```

### Const и Constexpr

```ulang
// Константа (нельзя переназначить)
const MAX_SIZE: int = 100

// Compile-time константа (вычисляется при компиляции)
constexpr BUFFER_SIZE: int = 1024 * 8
```

---

## 3. Структуры и классы

### Структуры

```ulang
struct Point {
    x: int
    y: int = 0
}

p := Point(10, 20)
println(p.x)
```

### Классы и наследование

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

### Деструкторы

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

---

## 4. Функции

### Объявление функций

```ulang
// Простая функция
func add(a: int, b: int) -> int {
    return a + b
}

// Функция с дефолтным параметром
func greet(name: string, prefix: string = "Привет") -> string {
    return prefix + ", " + name
}

// Публичная функция (экспортируется из модуля)
pub func public_func() -> int {
    return 42
}
```

### Дженерики (Generics)

```ulang
func identity[T](x: T) -> T {
    return x
}

i := identity(42)       // identity_int
s := identity("text")   // identity_string
```

### Перегрузка функций

```ulang
func process(x: int) -> string {
    return "int: " + string(x)
}

func process(x: string) -> string {
    return "string: " + x
}
```

### Указатели на функции

```ulang
func add(a: int, b: int) -> int {
    return a + b
}

f := add
result := f(10, 20)
```

---

## 5. Управляющие конструкции

### If / Elif / Else

```ulang
if score >= 90 {
    println("Отлично")
} elif score >= 75 {
    println("Хорошо")
} else {
    println("Удовлетворительно")
}
```

### Циклы

```ulang
// For с диапазоном (half-open [1, 10))
for i in 1..10 {
    println(i)
}

// For с inclusive диапазоном ([1, 10])
for i in 1..=10 {
    println(i)
}

// For по коллекции
items := ["a", "b", "c"]
for item in items {
    println(item)
}

// While
while condition {
    // ...
}

// Loop (бесконечный)
loop {
    if should_break {
        break
    }
}

// Continue
for i in 0..10 {
    if i == 5 {
        continue
    }
    println(i)
}
```

### Match

```ulang
enum Color {
    Red,
    Green,
    Blue
}

c := Color.Red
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

## 6. Операторы

### Арифметические
- `+`, `-`, `*`, `/`, `%` (деление с остатком)
- `**` (возведение в степень)

### Сравнения
- `==` — структурное равенство
- `===` — строгое равенство (идентичность)
- `!=`, `<`, `<=`, `>`, `>=`

### Логические
- `and`, `or`, `not`

### Побитовые
- `&`, `|`, `^`, `~`, `<<`, `>>`

### Другие
- `..` — half-open диапазон `[a, b)`
- `..=` — inclusive диапазон `[a, b]`
- `|` — union types

---

## 7. Обработка ошибок

### Создание ошибок

```ulang
err("Сообщение об ошибке", code=1)
```

### Перехват ошибок

```ulang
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
```

### Try / Catch / Finally

```ulang
try {
    // код, который может вызвать ошибку
} catch (e) {
    // обработка ошибки
} finally {
    // выполняется всегда
}
```

### Throw

```ulang
func validate(x: int) {
    if x < 0 {
        throw "x должен быть положительным"
    }
}
```

---

## 8. Модули и импорт

### Импорт модулей

```ulang
#include <std.math>
#include <std.crypto>
#include <std.json>

// Импорт с псевдонимом
#include <std.path> as p

// Относительный импорт
#include "./local_module.upp"
```

### Публичные экспорты

```ulang
// Публичная функция экспортируется из модуля
pub func exported_func() -> int {
    return 42
}

// Приватная функция не экспортируется
func private_func() -> int {
    return 10
}
```

---

## 9. Встроенные функции

### Ввод/вывод
- `print(...)` — вывод без новой строки
- `println(...)` — вывод с новой строкой
- `input(prompt?)` — ввод с консоли

### Строки
- `len(s)` — длина строки
- `string(x)` — конвертация в строку
- `int(x)` — конвертация в int
- `float(x)` — конвертация в float

### Коллекции
- `len(list)` — длина списка
- `append(list, elem)` — добавить элемент
- `push(list, elem)` — добавить в конец
- `pop(list)` — удалить последний элемент

### Математика
- `abs(x)` — абсолютное значение
- `min(a, b)` — минимум
- `max(a, b)` — максимум

### Системные
- `sleep(ms)` — пауза в миллисекундах
- `exit(code)` — выход из программы

---

## 10. Декораторы

```ulang
@deprecated
func old_func() -> int {
    return 0
}

@version("1.0")
class MyClass {
    // ...
}
```

---

## 11. Интерфейсы

```ulang
interface Writer {
    func write(data: string) -> bool
}

class FileWriter {
    pub func write(data: string) -> bool {
        // реализация
        return true
    }
}

w: Writer = FileWriter()
w.write("hello")
```

---

## 12. Особенности компиляции

### Целевые платформы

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

### Архитектуры

- `x86_64` (по умолчанию)
- `x86_32` / `i386` (32-битный x86, только Linux)
- `arm64` / `aarch64`

### DLL компиляция

```bash
# Windows DLL
ulang++ build --dll -o mylib.dll mylib.upp

# Linux shared library
ulang++ build --dll -o mylib.so mylib.upp
```

---

## 13. Bare-metal разработка

ULang++ поддерживает bare-metal разработку ОС с Ring-0 интринсиками:

```ulang
#include <std.cpu>
#include <std.mem>
#include <std.idt>

func kernel_main() {
    println("Hello from ring 0")
    cpu.cli()
    cpu.hlt()
}
```

Сборка для bare-metal:
```bash
# Multiboot ядро (x86_64)
ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp

# Multiboot ядро (ARM64)
ulang++ build --target linux/arm64/multiboot -o kernel.elf kernel.upp

# UEFI приложение
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp
```

Поддерживаемые интринсики (`std.cpu`):
- `cpu.cli()`, `cpu.sti()`, `cpu.hlt()`, `cpu.pause()`
- `cpu.in8(port)`, `cpu.in16(port)`, `cpu.in32(port)`
- `cpu.out8(port, val)`, `cpu.out16(port, val)`, `cpu.out32(port, val)`
- `cpu.read_cr0()`, `cpu.write_cr0(val)`, `cpu.read_cr2()`, `cpu.read_cr3()`, `cpu.write_cr3(val)`, `cpu.read_cr4()`, `cpu.write_cr4(val)`
- `cpu.invlpg(addr)`, `cpu.wrmsr(msr, val)`, `cpu.rdmsr(msr)`, `cpu.cpuid(eax, ecx)`, `cpu.lidt(addr)`, `cpu.lgdt(addr)`, `cpu.ltr(sel)`, `cpu.iret()`, `cpu.eret()`
- `cpu.wfi()`, `cpu.swapgs()`, `cpu.sysretq()`, `cpu.rdtsc()`
- `cpu.atomic_load(addr)`, `cpu.atomic_store(addr, val)`, `cpu.atomic_add(addr, val)`, `cpu.atomic_cas(addr, old, new)`
- ARM64: `cpu.dsb()`, `cpu.dmb()`, `cpu.isb()`, `cpu.mfence()`, `cpu.wfe()`, `cpu.sev()`
- ARM64 системные регистры: `cpu.read_vbar_el1()`, `cpu.write_vbar_el1(val)`, `cpu.read_ttbr0_el1()`, и др.
- Переход в userspace: `cpu.enter_userspace(rip, rsp, rflags, cs, ss)`

---

## 14. Ограничения

На данный момент НЕ реализовано:
- Отдельный линковщик (нет объектных файлов, таблиц символов, relocs)
- Mark-sweep GC (существует в runtime/, но не линкуется)
- Green-thread scheduler (существует, но не линкуется)
- Value semantics (`T&` ссылки)
- Корутины/атомики (кроме базовых атомиков в `std.cpu`)
- **async/await**: синтаксис есть и IR-операции определены, но codegen — заглушка (возвращает только task ID); полный async runtime ещё не реализован
- **Интерфейсы**: объявлены в парсере/AST, но не полностью реализованы в typechecker
- Bare-metal: нет IDT handler dispatch, preemptive scheduling, виртуальной памяти, реальных файловых систем и syscalls; переход в Ring 3 доступен через `cpu.enter_userspace`, но полноценного ядерного runtime для user mode нет
- Вывод `float` в `println()`

---

## 15. Пример полной программы

```ulang
#include <std.math>

struct Counter {
    value: int = 0

    func increment(self: Counter) {
        self.value = self.value + 1
    }
}

func main() {
    counter := Counter()
    for i in 0..10 {
        counter.increment()
    }
    println("Счётчик: " + string(counter.value))
    println("Площадь круга: " + string(area(5.0)))
}

func area(r: float) -> float {
    return math.PI * r * r
}
```

---

## 16. Ring 3 (пользовательский режим)

Прикладные программы ULang++ исполняются в Ring 3 под управлением ОС. Модуль `std.ring3` — высокоуровневый фасад над `std.env`, `std.fs`, `std.process`, `std.multiprocessing`, `std.threading` и `std.time`:

```ulang
#include <std.ring3>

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

В bare-metal ядре переход из Ring 0 в Ring 3 выполняется инструкцией `cpu.enter_userspace(rip, rsp, rflags, cs, ss)` (`iretq` с селекторами пользовательского режима). `std.ring3` в ядре недоступен — он рассчитан на программу, уже запущенную ОС.
