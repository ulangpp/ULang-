# Архитектура

[English](architecture_EN.md) | [Русский](architecture_RU.md)

ULang++ — самодостаточный нативный AOT-компилятор на C++17. В текущем дереве нет байткод-VM, интерпретатора, JIT или Go-реализации. Архитектура строится вокруг единого frontend'а, типизированного IR и оптимизатора, кодогенераторов под архитектуры и прямых писателей бинарных форматов.

## Структура репозитория

- `compiler/src/lexer` — токенизатор (ключевые слова, литералы, f-строки/raw/triple строки, комментарии, токены `#include`/`use`, переводы строк/отступы для диагностик).
- `compiler/src/token` — виды токенов и таблицы ключевых слов.
- `compiler/src/ast` — определения AST и печать.
- `compiler/src/parser` — рекурсивный спуск/Pratt-парсер, строящий AST и структурированные синтаксические диагностики.
- `compiler/src/attr` — проверка атрибутов/декораторов (`@inline`, `@noinline`, `@hot`, `@cold`, `@packed`, `@align`, `@section`, `@link_name`, `@deprecated`).
- `compiler/src/typecheck` — typechecker, встроенные сигнатуры (`builtins_table.cpp`), синтез FFI.
- `compiler/src/dunder` — реестр dunder-констант компилятора.
- `compiler/src/ir` — определения IR, lowering из AST (`lower.cpp`), оптимизатор (`ir.cpp`), печать IR.
- `compiler/src/codegen/x64` — генератор x86-64 кода с ABI Win64/SysV, PIC-строками, SIMD-путями и runtime-помощниками.
- `compiler/src/codegen/x86` — генератор 32-битного x86.
- `compiler/src/codegen/arm64` — генератор ARM64/AArch64.
- `compiler/src/link` — прямые писатели контейнеров: PE32+ exe/DLL, PE ARM64, EFI x64/ARM64, ELF32, ELF64, ELF64 ARM64, ELF `.so`, freestanding/Multiboot ELF, сырой бинарник.
- `compiler/src/mod` — разрешение модулей (`std.*`, `sys.*`, `hw.*`, относительные пути, DLL/SO-модули, метаданные).
- `compiler/src/pkg` — встроенный менеджер пакетов (`ulang.toml`, lock-файл, кеш, git/GitHub).
- `compiler/src/diag` — форматирование диагностик с позициями в исходнике.
- `compiler/src/cli` — диспетчер CLI, конвейер сборки, `ulang_main()`/C API-экспорты (`libulang`).
- `std/`, `sys/`, `hw/` — стандартные, системные и аппаратные `.upp` модули.
- `compiler/tests`, `tests`, `examples`, `benchmarks`, `scripts` — unit/golden/regression тесты и примеры.

## Конвейер компиляции

```text
исходник .upp
  -> lexer/parser          токены + AST (синтаксические диагностики)
  -> загрузчик модулей     разрешение/загрузка include/use, .upp, .dll/.so, builtins
  -> typecheck             статические типы, области видимости, сигнатуры, синтез FFI
  -> IR lowering           AST -> IR ULang++ (lower.cpp)
  -> оптимизатор IR        constant folding, SROA, copy prop, DCE, CSE, LICM,
                           TCO, inlining, развёртка циклов, SIMD-векторизация
  -> codegen               машинный код и релокации x86-64 / x86-32 / ARM64
  -> прямой линкер/писатель PE32+, PE ARM64, EFI, ELF32/64, ELF64 ARM64,
                           .dll/.so, freestanding/Multiboot, raw binary
```

Все стадии — часть одного исполняемого файла `ulang++`. `compiler/src/runtime` содержит заголовки host/runtime-помощников, используемые при нативной линковке; это не отдельный уровень исполнения.

## Frontend

- **Lexer** выдаёт токены с позициями строка/столбец, декодирует escape-последовательности, raw/triple строки, f-string токены, числовые базы/суффиксы и пути `#include <...>`.
- **Parser** использует рекурсивный спуск для объявлений/инструкций и Pratt-приоритеты для выражений. Блоки требуют `{ ... }`; блоки с двоеточием/отступами отклоняются. Поддерживаются декораторы, директивы `@extern`, `use`/`import`, списки обобщений, классы/структуры/перечисления/интерфейсы, `match` с `case`, исключения, `defer`, `async`/`await`, потоковые/pipe/timeout выражения.
- **Typechecker** — статический проход без runtime-эффектов. Проверяет объявления, области видимости, количество/типы аргументов, `const`, `constexpr`, сужение nullable/union, дженерики через мономорфизацию, атрибуты (предупреждения о неверных целях/аргументах и об использованиях `@deprecated`), dunder-константы и синтезирует неразрешённые вызовы при активной директиве `@extern("lib")`. Таблица сигнатур встроенных модулей находится в `builtins_table.cpp` (46 ключей модулей плюс псевдонимы).
- **Загрузчик модулей** ищет в `ULANG_LIB_PATH`, текущем каталоге, `.ulang_packages`, `std/`/install-каталогах рядом с компилятором, local app data/XDG/`~/.ulang/libs`, `ProgramData`, `/usr/local` и `/var/lib`. `std.threading`/`std.multiprocessing` отображаются в `sys.*`; остальные `sys.*`/`hw.*` сохраняют своё пространство имён. Разделяемые модули могут загружаться из `.dll`/`.so` со встроенными метаданными.

## IR и оптимизатор

IR — типизированное трёхадресное представление на основе базовых блоков. Lowering (`lower.cpp`) разрешает функции, символы, интринсики (`std.cpu`/`std.mem`/`std.math`/`std.io`/`std.string` и др.), деструкторы/`defer`, исключения, async-помощники и FFI-импорты. Оптимизатор (`ir.cpp`) подробно описан в `OPTIMIZATIONS.md`; основные проходы: constant folding, алгебраические тождества, strength reduction, SROA, copy propagation, DCE, упрощение CFG, локальный CSE, LICM, прямой TCO, встраивание функций, развёртка константных/4x циклов и SIMD-векторизация (`SimdVecReduce`, `SimdVecDotF64`, `SimdVecMap`, `SimdVecMapScalar`, `SimdIndReduce`).

## Backend'ы и линкеры

- **x86-64**: Windows PE (Win64 ABI) и Linux ELF (SysV ABI), разделяемые библиотеки, EFI и freestanding/Multiboot цели. Включает проверки границ, runtime-помощники (`int_to_str`, форматирование float, строковые/списковые операции, async-планировщик), PIC-строки, опциональный SIMD codegen с CPUID/XGETBV guard'ами.
- **x86-32**: устаревший 32-битный ELF-писатель для Linux.
- **ARM64**: писатели PE ARM64, ELF64 ARM64, EFI ARM64 и freestanding ARM64.
- **Прямые писатели**: без внешнего линкера/CRT/libc. Помощники встраиваются в сгенерированные программы; PE импортирует только `KERNEL32`; Linux ELF использует сырые syscall'ы. Отдельный объектный формат ("POB") остаётся дизайн-документом ADR, а не активным входом линкера.

## Стандартная библиотека и менеджер пакетов

- Стандартная библиотека — смесь `.upp` исходников (`std/`, `sys/`, `hw/`) и встроенных модулей/сигнатур компилятора. См. `docs/stdlib_RU.md`.
- Встроенный менеджер пакетов (`compiler/src/pkg/pkg.cpp`) реализует `init`, `install`, `update`, `uninstall`, `list`, `freeze`, `info`, `cache`, `search`, используя `git` и опционально `curl`. Он работает с манифестами `ulang.toml`, `ulang.lock` и пользовательскими каталогами кеша. См. `docs/cli_RU.md`.
- `ulang++ lib` делегирует внешнему инструменту `ulang-lib`/`ulib`.

## Тестирование и CI

- `compiler/tests` содержит unit/golden-тесты lexer/parser/codegen/линкеров (запуск `make -C compiler test`).
- `tests/` содержит программы языковых/регрессионных тестов (включая async, потоки, исключения, файловые/сетевые/OS примеры).
- `scripts/test_boot.sh` собирает и загружает x86-64 kernel smoke test в QEMU; `scripts/test_regression.sh` запускает регрессионные тесты; `scripts/build_std_so.sh` собирает standalone `.so` модули stdlib.
- CI (`.github/workflows/ci.yml`) собирает компилятор, загружает kernel smoke test, запускает регрессионные/unit-тесты и проверяет Linux ELF/.so и `ulang-lib`.
