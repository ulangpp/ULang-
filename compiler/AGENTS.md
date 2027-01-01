# AGENTS.md — разработка компилятора ULang++

## Область

Этот файл применяется ко всему содержимому `compiler/`. Для языка, стандартной библиотеки и общих правил репозитория сначала руководствуйтесь корневым `AGENTS.md`.

Компилятор — native C++17 AOT pipeline. У него нет JIT/VM/bytecode execution-tier. Используйте каноническую архитектуру из `docs/architecture_RU.md` и `docs/architecture_EN.md`.

## Pipeline

Любое языковое изменение должно сохранять границы проходов:

```text
source .upp
  -> token/lexer
  -> parser / AST
  -> module resolution
  -> typecheck
  -> AST -> IR lowering
  -> IR optimization
  -> architecture codegen
  -> PE32+ / PE ARM64 / ELF32 / ELF64 / EFI / raw or freestanding writer
```

Ключевые файлы:

- `src/token/`, `src/lexer/` — лексема и source location;
- `src/ast/`, `src/parser/` — синтаксис;
- `src/attr/`, `src/typecheck/`, `src/dunder/` — attributes, types, builtins, FFI, dunder;
- `src/mod/` — resolution `.upp`, `.dll`, `.so` и embedded metadata;
- `src/pkg/` — package manager;
- `src/ir/` — lowering, IR и optimizer;
- `src/codegen/{x64,x86,arm64}/` — machine code;
- `src/link/{pe,elf}/` — direct binary writers;
- `src/cli/main.cpp` — CLI и build pipeline;
- `src/runtime/` — host/runtime helper support, не отдельный execution tier.

## Сборка и тесты

Предпочитаемые команды:

```bash
make -C compiler all lib
make -C compiler test
ctest --test-dir build --output-on-failure
```

Точечные unit suites запускаются собранным `build/ulang_tests`; конкретная CLI-фильтрация определяется microtest-библиотекой. Для быстрых smoke-проверок:

```bash
./build/ulang++ lex --dump path.upp
./build/ulang++ parse path.upp
./build/ulang++ check path.upp
./build/ulang++ ir [--no-opt] path.upp
./build/ulang++ build --target linux/amd64 -o /tmp/test path.upp
/tmp/test
```

Комплексные проверки из корня:

```bash
bash scripts/test_regression.sh
bash scripts/test_boot.sh
bash scripts/build_std_so.sh
```

CMake и Makefile имеют немного разные списки source/test targets. При добавлении нового `.cpp` проверьте и обновите оба сценария сборки, если файл должен входить в core и тестируемые бинарники.

## Правила внесения изменений

### Lexer / parser

- Сохраняйте точные line/column positions для diagnostics.
- Не добавляйте indentation-based блоки; допускаются только `{}`.
- Trailing `;` допустима после инструкций/includes, пустая `;` запрещена.
- При появлении нового token/syntax обновляйте lexer, parser, AST/printer и unit tests вместе.
- Для feature syntax сначала проверьте каноническую спецификацию; не угадывайте reserved words и operators.

### AST / typechecker

- Ошибки семантики принадлежат typechecker, а не codegen.
- Явно обрабатывайте generics, overload resolution, unions/null narrowing, const/constexpr и reference/lvalue правила.
- Builtin signatures должны согласоваться с `builtins_table.cpp`; не дублируйте неочевидные правила в разных местах без общей helper-функции.
- Не делайте auto-extern реализацией интерфейса без проверки return/argument ABI и lifetime data.

### IR / optimizer

- IR lowering должен оставлять символы и типы однозначно разрешёнными; не полагайтесь на поздние строковые сравнения в codegen.
- Добавляя opcode или IR field, обновите printer, lowering, optimizer passes, все codegen backends и IR tests.
- Не объединяйте несвязанные pass-проверки в один проход без необходимости. После pass ставьте корректные CFG/SSA-like/basic-block инварианты.
- Оптимизатор не должен изменять observable behavior: exceptions, defer/destructors, bounds checks, side effects и strict narrowing сохраняются.
- Differential behavior предпочтительно проверять через малые `.upp` регрессионные и unit tests.

### Codegen

- Backends x64/x86/arm64 имеют разные ABI и binary targets. Не переносите Win64/System V assumptions без проверки целевой ветки.
- Относитесь к signed/unsigned, 32/64-битным widths, float-register ABI и stack alignment как к отдельным contract details.
- Все исполняемые relocations и runtime helpers должны согласовываться с соответствующим writer.
- Для x64 поддерживайте SysV Linux, Win64 PE, EFI/freestanding и direct ELF; не добавляйте внешний линкер как обязательную зависимость.
- Для ARM64 проверяйте PE, ELF64, EFI и freestanding branches; не ограничивайте тест только hosted Linux.
- Не генерируйте непроверенный host instruction для ISA-extension: SIMD guards и target ISA должны быть согласованы.

### Modules / linkers

- Module resolver должен сохранять поиск через project/current dir, `ULANG_LIB_PATH`, std/sys/hw, package dirs и shared-library metadata без скрытых изменений precedence.
- Direct writer не должен полагаться на внешнюю libc/CRT/linker. Runtime helpers и imports должны быть явными.
- Изменение binary format требует теста реального ELF/PE/EFI/DLL/SO артефакта, а не только успешной сборки кода.
- Не меняйте ABI и бинарный layout молча: это должно отражаться в ADR или документации migration/architecture.

## Тестирование компиляторных изменений

Минимальный набор:

1. `make -C compiler test` — unit/golden/differential;
2. `bash scripts/test_regression.sh` — исполняемые regression программы;
3. Точечный `ulang++ run/build/check/ir` для изменённого feature;
4. Дополнительный target smoke test:
   - x64 Linux или DLL/SO;
   - Win64/EFI только при затронутом writer/ABI;
   - ARM64/x86-32 при затронутой архитектуре;
   - `scripts/test_boot.sh` для freestanding, intrinsics или boot/link changes.

В `compiler/tests/` добавляйте unit test рядом с затронутым pass/file. В `tests/regression/` добавляйте `.upp`, `.out` и `.rc` для observable language behavior.

## CI и артефакты

CI проверяет native build, boot kernel, language regressions, compiler unit tests, Linux ELF/SO runtime и package/ulang-lib flows. Не считайте локальный success достаточным при изменении одного из этих путей.

Не коммитьте:
- `compiler/build/` бинарники и object files;
- `build/` CMake/ninja артефакты;
- временные `.out/.err/.elf/.exe/.dll/.so` вне репозитория;
- локальные package cache/lockfiles;
- сгенерированные golden outputs без воспроизводимой причины.

## Контроль перед ответом

Для компиляторного изменения сообщите:
- затронутые pipeline/pass файлы;
- добавленные/изменённые tests;
- точные команды и итоговые коды;
- любые не выполненные платформенные проверки или отсутствующие dependencies (QEMU, g++, target SDK не нужен для native writers).
