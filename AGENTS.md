# AGENTS.md — написание кода на ULang++

## Назначение

Этот файл объясняет агенту, как писать исходный код языка ULang++ в этом репозитории. Это не инструкция по реализации самого компилятора.

Канонические источники языка:
- `docs/ULANG_COMPLETE_SPEC_FOR_AI.md` — краткая полная справка;
- `docs/language_RU.md` / `docs/language_EN.md` — синтаксис и семантика;
- `docs/stdlib_RU.md` / `docs/stdlib_EN.md` — стандартная библиотека;
- `docs/cli_RU.md` / `docs/cli_EN.md` — команды компилятора.

При сомнении сверяйтесь сначала с этими документами и с существующими примерами в `examples/` и `tests/`. Устаревшие `_deprecated_handbook_*` не используйте как спецификацию.

## Базовый синтаксис

- Исходные файлы имеют расширение `.upp`.
- Тело программы и функций заключено в фигурные скобки: `{ ... }`.
- Двоеточие с отступами, как в Python, не является блоком и не поддерживается.
- Инструкции разделяются переводом строки. Завершающая `;` допускается после инструкции или include, пустая `;` запрещена.
- Однострочные комментарии начинаются с `//`, многострочные — `/* ... */`.

```ulang
#include <std.io>

func greet(name: string) -> string {
    return "Привет, " + name
}

func main() {
    println(greet("ULang++"))
}
```

Точка входа может быть `main()` или содержать loose statements на верхнем уровне.

## Переменные и типы

```ulang
x: int = 42
x = 50
name := "ULang++"
items := [1, 2, 3]
const LIMIT: int = 100
constexpr BUFFER_SIZE: int = 1024 * 8
```

- `:=` объявляет переменную с выводом типа.
- Аннотированная переменная задаётся как `name: type = value`.
- `=` — присваивание и не меняет статический тип переменной.
- Основные типы: `int`, `float`, `u32`, `u64`, `uint`, `string`, `bool`, `null`, `list[T]`, `map[K, V]`, `blob`, `secret`, `json`, `error`, `void`, `func`.
- Ссылки: `T&`.
- Nullable: `T?` или `T | null`.
- Для compile-time констант используйте `constexpr`; обычные неизменяемые переменные обозначаются `const`.

## Функции

```ulang
func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string, prefix: string = "Привет") -> string {
    return prefix + ", " + name
}

func identity[T](value: T) -> T {
    return value
}

func +(a: Vec, b: Vec) -> Vec {
    return Vec(a.x + b.x, a.y + b.y)
}
```

- `func` объявляет функцию; `fn` является alias и обычно не нужен.
- Параметры записываются как `name: type`.
- Возвращаемый тип указывается после `->`.
- Параметры по умолчанию допускаются.
- Дженерики объявляются как `name[T]` и мономорфизируются.
- Перегрузка разрешается по типам параметров.
- Функцию можно сохранить в переменную: `callback := add`.
- Лямбда поддерживает pipe-синтаксис с выражением тела: `|x: int| x * 2`; параметры без аннотации и типизированные параметры допустимы.
- Асинхронные функции объявляются как `async func` или `async fn`; асинхронный вызов ожидается через `await`.

Не объявляйте флаги или встроенные APIs, которых нет в typechecker или документации.

## Управление потоком

```ulang
if x > 0 {
    println("positive")
} elif x == 0 {
    println("zero")
} else {
    println("negative")
}

while x > 0 {
    x = x - 1
}

for i in 1..10 {          // правая граница не включена
    println(i)
}

for i in 1..=10 {         // правая граница включена
    println(i)
}

foreach item in items {
    println(item)
}

match value {
    case 1 { println("один") }
    case 2 { println("два") }
    else { println("другое") }
}
```

- Для ветвления используйте `elif`, а не `else if`.
- Есть `while`, `loop`, `for`, `foreach`, `break`, `continue`.
- Логические операторы: `and`, `or`, `not`.
- Сравнение на равенство: `==` / `!=`; оператор `===` не является identity-сравнением для ссылок и обычно не нужен.
- Исключения:

```ulang
try {
    throw "ошибка"
} catch (e) {
    println(e)
} finally {
    println("завершение")
}
```

Typed catch: `catch (e: Type)`. Деструкторные/ресурсные операции можно оформлять через `defer`.

## Структуры и классы

```ulang
struct Point {
    x: int
    y: int = 0
}

p := Point(10, 20)
println(p.x)

class Counter {
    value: int = 0

    func increment(self) {
        self.value = self.value + 1
    }
}
```

- Структуры создают данные с именованными полями.
- Перечисления объявляются как `enum Color { Red, Green, Blue }`, вариант используется как `Color.Red`.
- Класс может наследоваться через `extends`.
- Деструктор объявляется как `func ~Type(self: Type) { ... }`.
- Атрибуты применяются к поддерживаемым декларациям: `@inline`, `@noinline`, `@hot`, `@cold`, `@packed`, `@align(N)`, `@section("name")`, `@link_name("name")`, `@deprecated("reason")`.
- Не опирайтесь на интерфейсы/traits как на полностью реализованную динамическую диспетчеризацию: реализация неполная.

## Модули и импорты

Актуальные варианты подключения:

```ulang
#include <std.math>
#include <std.io>
#include <./local_module.upp>
use std.string
use std.io as io
```

Namespace-модули:
- `std.*` — стандартная библиотека;
- `sys.*` — ОС, процессы, потоки, filesystem и системные APIs;
- `hw.*` — hardware/OSDev API;
- локальные `.upp` модули подключаются через include/import или относительный путь.

Для потоков используйте `sys.threading`, для процессов — `sys.multiprocessing`. Не используйте устаревшие имена вроде `std.threading`, `std.fs`, `std.idt` или `std.ring3` в новых примерах.

## Строки, коллекции и F-строки

```ulang
text := "Привет"
raw := r"C:\temp\file"
triple := """много
строк"""

items := [1, 2, 3]
items[0] = 10

mapping := {"answer": 42}
name := "ULang++"
message := f"Создано в {name}: {42}"
```

- Строки UTF-8 и имеют тип `string`.
- `list[T]` имеет bounds-проверки.
- Карты создаются через `{key: value}`.
- F-строки поддерживают выражения в `{...}`; для литеральных фигурных скобок используйте `{{` и `}}`.
- Для преобразования в строку используйте `string(value)`.

## FFI и extern-директивы

```ulang
@extern("kernel32")
func ExitProcess(code: u32)
```

Headerless FFI возможен через standalone- или declaration-форму `@extern("library")`. Не создавайте неопределённую внешнюю функцию по имени при отсутствии реальной декларации и ABI-сигнатуры.

## CLI и проверка кода

Сначала соберите компилятор при необходимости:

```bash
make -C compiler all
```

Проверка исходника:

```bash
./compiler/build/ulang++ check file.upp
./compiler/build/ulang++ parse file.upp
./compiler/build/ulang++ ir file.upp
./compiler/build/ulang++ run file.upp
./compiler/build/ulang++ build --target linux/amd64 -o /tmp/program file.upp
```

Примеры build targets:
- hosted Linux: `linux/amd64`;
- hosted Windows: `windows/amd64`;
- Linux ARM64: `linux/arm64`;
- bare-metal: target с `freestanding`, `baremetal` или `kernel`;
- UEFI: target с `efi` или `uefi`.

Ключевых флагов `--efi`, `--multiboot` и `--freestanding` не существует: режим выбирается через `--target`.

## Когда менять документацию или библиотеки

- Добавление нового публичного API в `std/`, `sys/` или `hw/` должно сопровождаться примерами и обновлением соответствующих RU/EN docs.
- Не описывайте в документации API как реализованный, если нет сигнатуры в builtin/typechecker или `.upp` реализации.
- Для host-only API не создавайте freestanding-примеры без явной проверки availability.
- Добавьте regression-программу в `tests/regression` при изменении семантики языка или поведении стандартной библиотеки.

## Качество кода

- Предпочитайте простые декларативные конструкции и явные типы там, где вывод может быть неочевиден.
- Не используйте недокументированные реализации, магические имена или host-specific инструкции в portable коде.
- Перед ответом проверьте код актуальным компилятором;
- Сообщите использованную команду и успешный или ожидаемый output.
