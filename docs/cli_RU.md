# Интерфейс командной строки (CLI)

[English](cli_EN.md) | [Русский](cli_RU.md)

ULang++ предоставляет AOT-компилятор, превращающий `.upp` файлы в нативные бинарники, а также встроенный менеджер пакетов.

---

## Команды

```bash
ulang++ build [options] <file>
ulang++ run [--time-passes] <file>
ulang++ lex [--dump] <file>
ulang++ parse <file>
ulang++ check <file>
ulang++ ir [--no-opt] <file>
ulang++ lib <cmd> [options]             # делегируется внешнему 'ulang-lib'
ulang++ init [<name>]                   # команды менеджера пакетов
ulang++ install [<pkg>[@ver]... | -r <file>]
ulang++ update [<pkg>...] [--dry-run]
ulang++ uninstall <pkg>... [--purge]
ulang++ list [--tree | --outdated]
ulang++ freeze [-o <file>]
ulang++ info <pkg>[@ver] [-c <repo>]
ulang++ cache (clean | path | verify)
ulang++ search <query> [-o <off>] [-l <lim>]
ulang++ version
ulang++ --help-all
```

Также принимаются `--version`, `-h`/`--help`, `help`. Пустой вызов печатает баннер и завершается с кодом 1. Неизвестная команда печатает справку и завершается с кодом 2.

---

## 1. build — Компиляция

Компилирует `.upp` исходник в нативный исполняемый файл или разделяемую библиотеку.

### Синтаксис

```bash
ulang++ build [options] <file.upp>
```

### Опции

- `-o <output>` — имя выходного файла. По умолчанию: `<file>.exe` для Windows, `<file>` для остальных, либо `<file>.dll`/`<file>.so` для DLL-сборки.
- `--target <target>` — целевая платформа (см. ниже). По умолчанию: `windows/amd64` на Windows, `linux/amd64` на других ОС.
- `--arch <arch>` — архитектура: `x86_64`, `x86_32`/`i386`, `arm64`/`aarch64`.
- `--gui` / `--no-console` — GUI-приложение Windows без консольного окна.
- `--dll` / `--shared` — собрать разделяемую библиотеку. Имя выхода с `.dll`/`.so` или target, содержащий `dll`/`so`, также включает DLL-режим; `dll` соответствует `windows/amd64`, `so` — `linux/amd64`.
- `--static-std` — принудительно собирать стандартную библиотеку из исходников/встроенных модулей (отключить DLL-путь stdlib).
- `--shared-std` — на Linux включить `.so`-версии модулей stdlib. По умолчанию Linux компилирует stdlib из исходников.
- `-OH` / `--opt-high` — высокий уровень оптимизации (больше встраивания, развёртка константных циклов, 4x развёртка крупных скалярных циклов).
- `-OM` / `--opt-max` — максимальный уровень (включает High-проходы, встраивание малых функций, самовстраивание рекурсивных функций и SIMD-векторизацию при включённом расширении ISA).
- `-e <isa>` — включить расширения ISA: `sse2`, `sse3`, `sse4`, `sse4.1`, `sse4.2`, `avx2`, `avx512`. Включение расширения включает все младшие. Неизвестное имя отклоняется с кодом 2. Векторизация/SIMD включается автоматически при использовании `-e`, даже на стандартном уровне оптимизации.
- `--dump-ir` — после оптимизации напечатать оптимизированный IR в stdout.
- `--time-passes` — печатать тайминги проходов (чтение/парсинг/модули/typecheck/lowering/оптимизация/codegen/линковка) в stderr.
- `-h` / `--help` — справка.

Флагов `--efi`, `--multiboot`, `--freestanding` **не существует**; используйте `--target`.

### Целевые платформы (`--target`)

Выбор target использует поиск подстроки:

**Hosted:**
- `windows/amd64` — PE32+ exe (по умолчанию на Windows)
- `windows/arm64` — PE32+ exe для Windows ARM64
- `linux/amd64` — ELF64 (по умолчанию на Linux)
- `linux/arm64` — ELF64 для Linux ARM64

**Bare-metal / разработка ОС:**
- target, содержащий `freestanding`, `baremetal` или `kernel`, выбирает freestanding-ветку
  - x86-64 freestanding вызывает Multiboot ELF писатель (`linux/amd64/freestanding`, `windows/amd64/freestanding` и т.п.)
  - ARM64 freestanding пишет freestanding ARM64 ELF
  - если target также содержит `raw` или `bin`, вместо этого создаётся сырой бинарник
- `linux/amd64/multiboot` / `windows/amd64/multiboot` принимаются CLI, но в текущем коде не содержат `freestanding`, поэтому попадают в обычный hosted ELF/PE путь. Для загрузочного Multiboot образа используйте target со `freestanding`/`kernel`; наличие `multiboot` в строке само по себе пока не включает Multiboot-писатель.

**UEFI:**
- target с `efi` или `uefi` (например `windows/amd64/efi`, `linux/amd64/efi`) — UEFI-приложение (x86_64)
- ARM64 target с `efi`/`uefi` — UEFI ARM64

**Сырой бинарник:**
- `raw`/`bin` в target выбирает сырой вывод только внутри freestanding-ветки.

### Архитектуры (`--arch`)

- `x86_64` (по умолчанию)
- `x86_32` / `i386` (32-битный x86, только Linux/ELF; игнорируется для Windows/EFI)
- `arm64` / `aarch64`

### Примеры

```bash
# Нативный исполняемый файл
ulang++ build main.upp

# Своё имя выхода
ulang++ build -o app.exe main.upp

# Кросс-компиляция Windows -> Linux
ulang++ build --target linux/amd64 main.upp

# ARM64 Linux
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Оптимизация + IR + тайминги
ulang++ build -OM -e avx2 --dump-ir --time-passes main.upp

# UEFI приложение
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Разделяемые библиотеки
ulang++ build --dll -o mylib.dll mylib.upp
ulang++ build --dll -o mylib.so mylib.upp

# GUI приложение Windows
ulang++ build --gui -o app.exe main.upp

# Freestanding boot image путь (x86_64)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
```

---

## 2. run — Компиляция и запуск

Компилирует исходник во временный файл (`temp_ulang_run.exe` на Windows, `temp_ulang_run` в остальных ОС), запускает его и удаляет временный файл. Принимает `--time-passes` и передаёт его сборке. На Windows/Linux добавляет найденные каталоги runtime-библиотек в `PATH`/`LD_LIBRARY_PATH` дочернего процесса.

```bash
ulang++ run main.upp
ulang++ run --time-passes main.upp
```

---

## 3. lex — Лексический анализ

Токенизирует исходник.

```bash
ulang++ lex <file.upp>
ulang++ lex --dump <file.upp>
```

- Без `--dump`: человекочитаемые токены (`Token::toString()`).
- С `--dump`: колонки через табуляцию `kind<TAB>line<TAB>column<TAB>hex-байты` (четыре колонки, литералы в hex).

---

## 4. parse — Синтаксический анализ

Разбирает файл и печатает AST. При ошибках выводит синтаксические диагностики.

```bash
ulang++ parse main.upp
```

---

## 5. check — Проверка типов

Загружает импортированные модули, парсит и проверяет типы без компиляции. При успехе печатает `OK: <path> passed typecheck`.

```bash
ulang++ check main.upp
```

---

## 6. ir — Промежуточное представление

Загружает модули, проверяет типы, понижает в IR, оптимизирует (если не указан `--no-opt`) и печатает IR в stdout.

```bash
ulang++ ir main.upp
ulang++ ir --no-opt main.upp
```

---

## 7. lib — Локальный менеджер библиотек

Делегирует внешнему `ulang-lib`/`ulib`, найденному рядом с компилятором или в `PATH`. Защищается от рекурсии через `ULANG_IN_LIB=1`.

```bash
ulang++ lib <cmd> [options]
```

Типичные команды (реализуются внешним инструментом): `install`, `list`, `uninstall`, `init`, `build`.

```bash
ulang++ lib list
ulang++ lib install mylib
ulang++ lib uninstall mylib
```

Пути поиска библиотек включают `ULANG_LIB_PATH`, текущий каталог, `.ulang_packages`, `<exeDir>/std`, `<exeDir>`, installation/source каталоги, `libs`, local app data (`%LOCALAPPDATA%/ULangLibs/libs` на Windows), XDG data dirs, `~/.ulang/libs`, `ProgramData/ULangLibs/libs`, `/usr/local/lib/ULangLibs` и `/var/lib/ULangLibs/libs`. Пути `result/std/` не существует.

---

## 8. Менеджер пакетов (`ulang.toml`)

Компилятор включает встроенный менеджер пакетов. Требуется `git` в `PATH`; для удалённых запросов GitHub используется `curl`, где доступен, с fallback на `git clone`. User-Agent: `ULang++-Pkg/2.5`.

### Манифест: `ulang.toml`

Парсер принимает TOML-подобное подмножество:

```toml
[package]
name = "my_pkg"
version = "0.1.0"
description = "Example package"
author = "Author"
repository = "https://github.com/user/repo"

[dependencies]
other_pkg = "1.2.3"
another_pkg = "*"
```

- Поля `[package]`: `name`, `version` (по умолчанию `0.1.0`), `description`, `author`, `repository` (или `repo`).
- `[dependencies]`: `name = "version"` превращается в `name@version`; пустое значение или `*` — в голое `name` (последний тег). Диапазоны SemVer не поддерживаются; последний тег — последняя запись из `git ls-remote --tags --refs`.
- `#` начинает комментарий; парные кавычки вокруг значений снимаются.

### Команды

- `ulang++ init [-n <name> | <name>]`
  - Создаёт `ulang.toml` с `[package]` и `[dependencies]`.
  - Не перезаписывает существующий `ulang.toml`.
  - Создаёт заглушку `<name>.upp` с hello-программой, если нет ни `<name>.upp`, ни `main.upp`.
  - Имя берётся из `-n/--name`, затем позиционного аргумента, затем basename текущего каталога, затем `my_package`.
- `ulang++ install [<pkg>[@ver]...] [-r <requirements-file>] [-c <repo>] [-p <install-path>] [--no-cache-clean]`
  - Без спецификаций пакетов (и без `-r`) устанавливает зависимости из `./ulang.toml` и принудительно задаёт каталог установки `./.ulang_packages`.
  - `-r/--requirements` читает построчный список пакетов (комментарии `#` допустимы).
  - `-c/--custom-repository` задаёт префикс/URL GitHub-репозитория.
  - `-p/--install-path` переопределяет каталог установки (кроме случая чтения `./ulang.toml`).
  - Клонирует через `git clone --depth 1` (опционально `--branch <tag>`), кеширует, запоминает commit, копирует в `<installDir>/<pkg>` без `.git`, рекурсивно разрешает зависимости и пишет/обновляет lock-файл. Кеш удаляется после копирования, если не указан `--no-cache-clean`.
- `ulang++ update [<pkg>...] [-c <repo>] [--dry-run]`
  - По lock-файлу проверяет удалённые последние теги/коммиты и обновляет изменившиеся пакеты. `--dry-run` только сообщает без применения.
- `ulang++ uninstall <pkg>... [--purge] [-p <install-path>]`
  - Удаляет `<installDir>/<pkg>`. `--purge` также удаляет кеш-записи `<pkg>` и `<pkg>-*`. Переписывает lock-файл.
- `ulang++ list [--tree | --outdated] [-p <install-path>]`
  - Печатает установленные пакеты в формате `name@version (source)`. `--tree` сейчас выводит плоский список зависимостей; `--outdated` проверяет обновления.
- `ulang++ freeze [-o/--output <file>]`
  - Выводит установленные пакеты строками `name@version` (или пишет в файл).
- `ulang++ info <pkg>[@ver] [-c <repo>]`
  - Показывает удалённые метаданные/теги без постоянного клона.
- `ulang++ cache (clean | path | verify)`
  - `clean` — очистить кеш; `path` — напечатать корень кеша; `verify` — проверить кешированные каталоги.
- `ulang++ search <query> [-o/--offset <n>] [-l/--limit <n>]`
  - Ищет GitHub-репозитории по теме `ulang-package`; limit ограничен 1..100.

### Пути и переменные окружения

- Корень кеша: `$ULANG_CACHE_DIR`, если задан; иначе `%USERPROFILE%/.ulang/cache` на Windows или `$HOME/.ulang/cache` на Unix; fallback — временный `/ulang_cache`. Каталог пакета: `<cacheRoot>/<name>-<requested-tag-or-manifest-version>`.
- Каталог установки по умолчанию: `./.ulang_packages`, если в текущем каталоге уже есть `ulang.toml`, `ulang.lock` или `.ulang_packages`; иначе `%LOCALAPPDATA%/ULangLibs/libs` (fallback `%USERPROFILE%/.ulang/libs`) на Windows или `$HOME/.ulang/libs` на Unix; финальный fallback `./.ulang_packages`.
- Lock-файл: `<installDir>/ulang.lock`, либо `ulang.lock` рядом с проектом, если `installDir` называется `.ulang_packages`. Формат:

```toml
[[package]]
name = "..."
version = "..."
source = "..."
commit = "..."
deps = "a, b"
```

- Разрешение репозитория: полный URL используется как есть; голое `owner/repo` проверяется по GitHub-теме `ulang-package`; голое имя ищется поиском GitHub по теме; значения `-c` дополняются префиксом `https://github.com/`, если это не URL. Удалённые манифесты загружаются с raw.githubusercontent/raw GitLab/Codeberg с fallback на git clone.

---

## 9. version — Версия компилятора

```bash
ulang++ version
# Вывод: ULang++ 2.4.4
```

Также принимается `--version` (и `-v` в библиотечной точке входа `ulang_main`).

---

## Разрешение модулей и встроенные модули

Разрешение `#include <name>` / `use name`:
- Угловые include без слэша и без префикса `std.` пробуются как `std.<name>`, если модуль разрешается или встроен (`<io>` → `std.io`).
- Исходные `.upp` модули загружаются рекурсивно; разделяемые библиотеки (`.dll`/`.so`) могут загружаться напрямую или через метаданные модуля.
- `std.threading` и `std.multiprocessing` перенаправляются в исходники `sys.*`; остальные системные модули используют `sys.*`, аппаратные — `hw.*`.
- Чистые встроенные модули (реализованы прямо в компиляторе, без `.upp`): `std.cpu`, `std.mem`, `std.math`, `std.list`, `std.env`, `std.process`, `std.cli`.
- Таблица сигнатур typechecker'а определяет 46 ключей модулей (включая чистые встроенные и модули, у которых есть `.upp` исходники) и псевдонимы `regex → re`, `str → string`, `zip → archive`.
- В отслеживаемом дереве всего 87 `.upp` модулей: 60 в `std/`, 16 в `hw/`, 11 в `sys/`. Точный перечень и оговорки см. в `docs/stdlib_RU.md`.

---

## Коды выхода

- `0` — успех
- `1` — ошибка компиляции, проверки типов, выполнения или файла
- `2` — ошибка аргументов/использования (неизвестная команда/опция, нет входа, неверное имя ISA)
