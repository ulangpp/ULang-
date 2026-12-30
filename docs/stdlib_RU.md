# Справочник стандартной библиотеки

[English](stdlib_EN.md) | [Русский](stdlib_RU.md)

Стандартная библиотека ULang++ объединяет исходные `.upp` модули, встроенные в компилятор модули и сигнатуры typechecker'а.

## Состав и пространства имён

Отслеживаемые `.upp` модули в репозитории (всего 87 файлов):

- **`std/` — 60 модулей:** `argparse`, `asyncio`, `base64`, `bytes`, `bz2`, `cache`, `colorsys`, `crypto`, `csv`, `ctype`, `curses`, `datetime`, `email`, `endian`, `files`, `fmt`, `fractions`, `functools`, `glob`, `grep`, `gzip`, `heap`, `hmac`, `html`, `http`, `ini`, `io`, `itertools`, `json`, `libpath`, `logging`, `lzma`, `marshal`, `net`, `netrc`, `numulang`, `queue`, `random`, `rbtree`, `regex`, `sched`, `secrets`, `socket`, `sqlite3`, `ssl`, `statistics`, `stdlib`, `string`, `system`, `tarfile`, `tempfile`, `testing`, `unicodedata`, `urllib2`, `uuid`, `wave`, `xml`, `zipfile`, `zlib`, `zstd`.
- **`hw/` — 16 модулей:** `arp`, `bitmap`, `elf_loader`, `ethernet`, `fat32`, `icmp`, `idt`, `iso9660`, `keyboard`, `pci`, `pic`, `pit`, `ring3`, `ringbuf`, `serial`, `vga`.
- **`sys/` — 11 модулей:** `environ`, `errno`, `fs`, `mmap`, `multiprocessing`, `os`, `signal`, `threading`, `time`, `udll`, `win32`.

Импортируйте аппаратные и системные модули в их реальных пространствах имён: `#include <hw.idt>`, `#include <hw.ring3>`, `#include <sys.fs>`, `#include <sys.time>` и т.д. Только `std.threading` и `std.multiprocessing` перенаправляются в исходники `sys.*`; общего перенаправления `std.` → `sys.`/`hw.` нет.

### Встроенные модули и сигнатуры компилятора

Таблица сигнатур (`compiler/src/typecheck/builtins_table.cpp`) определяет **46 ключей модулей**:

`archive`, `asyncio`, `audio`, `cli`, `compress`, `cpu`, `crypto`, `csv`, `ctype`, `db`, `devices`, `embed`, `encoding`, `env`, `ffi`, `formats`, `gui`, `http`, `image`, `ini`, `io`, `itertools`, `json`, `libtorch`, `list`, `log`, `map`, `marshal`, `math`, `mem`, `metrics`, `mtproto`, `net`, `path`, `platform`, `power`, `process`, `random`, `re`, `string`, `stdlib`, `sys`, `time`, `udll`, `urllib2`, `win32`.

- **Чистые встроенные модули** (реализованы прямо в компиляторе, без `.upp`): `std.cpu`, `std.mem`, `std.math`, `std.list`, `std.env`, `std.process`, `std.cli`.
- **Встроенные ключи без исходника `std/*.upp`:** `archive` (псевдоним `zip`), `audio`, `cli`, `compress`, `cpu`, `db`, `devices`, `embed`, `encoding`, `env`, `ffi`, `formats`, `gui`, `image`, `libtorch`, `list`, `log`, `map`, `math`, `mem`, `metrics`, `mtproto`, `path`, `platform`, `power`, `process`, `re` (псевдоним `regex`), `sys`, `time`, `udll`, `win32`.
- **Пересекающиеся встроенные ключи + `.upp` исходники:** `asyncio`, `crypto`, `csv`, `ctype`, `http`, `ini`, `io`, `itertools`, `json`, `marshal`, `net`, `random`, `string`, `stdlib`, `urllib2`. Встроенные сигнатуры дополняют API исходников; часть записей существует только как сигнатуры и может не иметь нативного понижения.
- **Псевдонимы модулей в typechecker:** `regex → re`, `str → string`, `zip → archive`.
- Нативные интринсики в основном реализованы для `cpu`, `mem`, `math`, `io`, `string`, `cli`, `list`, `env`, `process`, `path` (подмножества сигнатур).

---

## Встроенные модули (без `.upp` файла)

### `std.cpu` — Процессорные интринсики

Ring-0 / низкоуровневые операции (x86-64 и ARM64): `cli`, `sti`, `hlt`, `pause`, `in8/16/32`, `out8/16/32`, `read_cr0/2/3/4`, `write_cr0/3/4`, `invlpg`, `rdmsr`, `wrmsr`, `cpuid`, `cpuid_eax/ebx/ecx/edx`, `lidt`, `lgdt`, `ltr`, `iret`, `eret`, `wfi`, `swapgs`, `sysretq`, `rdtsc`, `ud2`, `syscall`, `isr_stub`, `syscall_stub`, `enter_userspace`, `atomic_load/store/add/cas`.

ARM64: `dsb`, `dmb`, `isb`, `mfence`, `wfe`, `sev`; системные регистры `vbar_el1`, `ttbr0_el1`, `ttbr1_el1`, `sctlr_el1`, `tcr_el1`, `mair_el1`, `elr_el1`, `spsr_el1`, `esr_el1`, `far_el1`, `sp` (пары read/write, где применимо).

### `std.mem` — Управление памятью

`alloc`, `free`, `realloc`, `read_u8/u16/u32/u64`, `write_u8/u16/u32/u64`, `read_i8/i16/i32/i64`, `write_i8/i16/i32/i64`, `read_f64`, `write_f64`, `zero`, `fill`, `copy`, `size`, `size_of`, `str_data`, `add`, `is_null`.

### `std.math` — Математические константы и функции

Константы: `PI`, `E`, `LN2`, `LN10`, `SQRT2`.
Функции: `abs`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sqrt`, `pow`, `log`, `log2`, `log10`, `exp`, `floor`, `ceil`, `round`, `min`, `max`, `clamp`, `hypot`, `deg2rad`, `rad2deg`.

### `std.list` — Операции со списками

`push`, `pop`, `length`, `map`, `filter`, `reduce`, `find`, `find_index`, `contains`, `index_of`, `slice`, `concat`, `reverse`, `sort`, `unique`, `all`, `any`, `keys`, `values`, `join`, `flatten`, а также дополнительные помощники в таблице сигнатур (`zip`, `cycle`, `repeat`, `take`, `accumulate`, `product`).

### `std.env` — Окружение и информация об ОС

`get_env`, `set_env`, `unset_env`, `all_env`, `expand_env`, `home_dir`, `username`, `hostname`, `os_name`, `is_linux`, `is_windows`, `working_dir`, `path_separator`, `get_path`, `set_path`, `add_path`, `prepend_path`, `remove_path`, `has_path`, `get_system_path`, `get_user_path`, `persist_user_path`, `add_system_path`, `add_user_path`, `broadcast_env_change`, `which`.

### `std.process` — Управление процессами

`get_pid`, `get_ppid`, `cpu_count`, `exec_cmd`, `exec_bg`, `kill_process`, `signal_process`, `process_exists`, `memory_usage`, `uptime`.

### `std.cli` — Помощники CLI

`args`, `prompt`, `prompt_password`, `confirm`, `color`, `progress_bar`, `parse`.

### Прочие встроенные модули

- `std.path` — помощники путей (19 сигнатур; нативно понижается `path.join`, остальные в основном на уровне сигнатур).
- `std.time` — встроенный API даты/времени (`now`, `now_ms`, `now_ns`, `parse`, `format`, `sleep`, `date`, `diff`, `timer` и др.). Это **не то же самое**, что `sys.time` (`time_ms`, `monotonic_us`, `sleep_ms`, ...).
- `std.log` — помощники логирования (отдельно от `std.logging`).
- `std.archive` (псевдоним `zip`) — операции с архивами (`list`, `tar_create`, `tar_extract`, `zip_create`, `zip_extract`).
- `std.compress` — `gzip_compress/decompress`, `zlib_compress/decompress`.
- `std.re` (псевдоним `regex`) — API регулярных выражений.
- `std.map`, `std.sys`, `std.udll`, `std.win32` — дополнительные встроенные сигнатуры.
- `std.gui`, `std.image`, `std.audio`, `std.db`, `std.devices`, `std.embed`, `std.encoding`, `std.ffi`, `std.formats`, `std.libtorch`, `std.metrics`, `std.mtproto`, `std.platform`, `std.power` — встроенные домены сигнатур, доступные typechecker'у; в этой сборке часть из них неполная или только сигнатурная.

---

## Исходные модули (`std/`)

### Bare-metal / ввод-вывод

#### `std.io` — VGA и Serial I/O
Вывод в текстовый буфер VGA и COM1 (bare-metal; также есть встроенные сигнатуры).

- `serial_putc(c: int)`, `serial_puts(strAddr: int)`, `serial_put_int(n: int)`
- `vga_clear()`, `vga_putc(c: int)`, `vga_puts(strAddr: int)`
- Константы: `COM1 := 1016` (0x3F8), `VGA_BUFFER := 753664` (0xB8000)

### Кроссплатформенное ядро

#### `std.crypto` — Криптография
Исходники в `std/crypto.upp` плюс встроенные сигнатуры.

- В исходниках и сигнатурах есть SHA-256, ChaCha20, AEAD encrypt/decrypt (пароль/ключ), HMAC-SHA256, PBKDF2-HMAC-SHA256, CRC-32, Adler-32, FNV-1a 64, RC4, hex/base64, CSPRNG, random bytes/string, сравнение за постоянное время.
- Встроенная таблица также объявляет MD5, SHA-1, SHA-512, AES encrypt/decrypt (включая варианты с паролем), HMAC-MD5/SHA-512, HMAC-SHA512, random-помощники и UUID. Перед использованием на конкретной цели проверьте, что реализация доступна: не каждая встроенная сигнатура имеет нативное/исходное тело.

#### `std.json` — JSON
Исходные функции: `escape_string`, `dumps_string`, `dumps_int`, `dumps_bool`, `dumps_list`, `dumps_object`, `get_field`, `validate`. Встроенные сигнатуры также предоставляют `encode`, `parse`, `prettify`, `query`, `stringify`, `validate`.

#### `std.string` — Строки
Исходный API: `length`, `char_at`, `substring`, `from_code_point`; таблица сигнатур и тесты также используют `trim`, `lower`, `starts_with`, `ends_with`, `contains`, `split`, `join`, `replace`, `index_of` и др.

#### `std.fmt` — Форматирование
`write_hex_digit(bufAddr, offset, d)`, `format_hex64(bufAddr, offset, val)`. Функции `fmt.hex` не существует.

#### `std.stdlib` — Стандартные функции
`abs(x: int)`, `atoi(addr: int)` (принимает адрес памяти, а не `string`), `rand()`, `srand(seed)`.

#### `std.ctype` — Классификация символов
`is_digit`, `is_alpha`, `is_alnum`, `is_space`, `is_lower`, `is_upper`, `to_upper`, `to_lower`.

### Файловая система и ОС

- `std.files` — файловые помощники в `std/`.
- `std.tempfile` — временные файлы.
- `std.path` — встроенный модуль путей (без `std/path.upp`).
- `sys.fs` — файловые операции (`join_path`, `parent_dir`, `exists`, `is_dir`, `is_file`, `file_size`, `abspath`, `list_dir`, `walk`, `mkdir`, `mkdir_p`, `remove_file`, `remove_dir`, `remove_all`, `copy_file`, `move_file`, `read_text`, `write_text`, `append_text`, `read_lines`, `write_lines`, `read_stdin_line`, ...).
- `sys.os`, `sys.environ`, `sys.errno`, `sys.signal`, `sys.mmap`, `sys.time`, `sys.udll`, `sys.win32` — системные/окружения/времени/библиотек/Windows API. `sys.signal` сейчас — no-op заглушки. `sys.mmap.map_anonymous` возвращает фиксированный фиктивный адрес.
- `std.libpath`, `std.system` — помощники путей библиотек и системы.

`sys.time` предоставляет `time_ms`, `time_sec`, `monotonic_us`, `monotonic_ns`, `monotonic_ms`, `sleep_ms`, `sleep_sec`, `format_duration`. Встроенный `std.time` имеет другой API (см. выше).

### Сжатие и архивы

- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib` — архивы/сжатие.
- `std.bz2` — собственный формат `UBZ1` RLE (не настоящий bzip2).
- `std.lzma` — обёртка над `std.zstd` (не настоящий LZMA).
- `std.zstd` — собственный формат `UZS1` (не полноценный Zstandard).

### Сеть и протоколы

- `std.net`, `std.socket`, `std.http`, `std.ssl`.
- `std.email`, `std.netrc`, `std.urllib2`, `std.xml`, `std.html`.
- Аппаратные/сетевые протоколы находятся в `hw/`: `hw.arp`, `hw.ethernet`, `hw.icmp`.

### Форматы данных и кодирование

- `std.csv`, `std.ini`, `std.json`, `std.marshal`, `std.xml`, `std.html`.
- `std.base64`, `std.bytes`, `std.endian`; hex-помощники находятся в `crypto`/`base64`.

### Утилиты

- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`.
- `std.datetime`, `std.fractions`, `std.statistics`, `std.colorsys`, `std.unicodedata`, `std.functools`, `std.numulang`.
- `std.hmac`, `std.secrets`.

### Конкурентность

- `sys.threading` / `std.threading` — потоки ОС (`spawn`, `join_thread`, ...).
- `sys.multiprocessing` / `std.multiprocessing` — процессы.
- `std.asyncio` — async I/O / задачи / каналы / мьютексы.
- `std.sched` — помощники планировщика.
- `std.queue`, `std.rbtree`, `std.heap`, `std.cache`, `std.itertools` — структуры данных и итераторы.
- `hw.ringbuf`, `hw.bitmap` — кольцевой буфер и bitmap.

### Базы данных, аудио, UI и прочее

- `std.sqlite3` — обёртка SQLite3.
- `std.wave` — WAV-аудио; `std.curses` — текстовый UI; `std.email` — email-помощники.
- `std.udll` / `sys.udll` — помощники динамических библиотек.
- `hw.ring3` — фасад пользовательского режима Ring 3 (см. `docs/language_RU.md`).

### Аппаратные модули (`hw/`)

- `hw.idt` — таблица дескрипторов прерываний (`write_gate`, `write_pointer`, `load`, `return_from_interrupt`; возвращающие структуры помощники ограничены backend'ом).
- `hw.pic` — 8259 PIC (`remap`, `send_eoi`, `mask_irq`, `unmask_irq`).
- `hw.pit` — PIT (`init(freqHz)`).
- `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci` — примитивные аппаратные помощники.
- `hw.fat32`, `hw.iso9660`, `hw.elf_loader` — только декодеры заголовков (без полноценного чтения данных).
- `hw.arp`, `hw.ethernet`, `hw.icmp` — сетевые протокольные помощники.
- `hw.ringbuf`, `hw.bitmap`, `hw.ring3` — структуры данных и фасад Ring 3.

---

## Встроенные функции (без импорта)

### Ввод/вывод
- `print(...)` — вывод без новой строки
- `println(...)` — вывод с новой строкой
- `input(prompt?)` — консольный ввод
- `console(...)` — консольный помощник

### Строки и типы
- `len(x)` — длина
- `string(x)` — в строку
- `int(x)` — в int
- `float(x)` — во float
- `bool(x)` — в bool

### Коллекции
- `append(list, elem)`, `push(list, elem)`, `pop(list)`, `keys(map)`, `values(map)`

### Математика и система
- `abs(x)`, `min(a, b)`, `max(a, b)`
- `sleep(ms)`, `exit(code)`, `assert(cond)`

Компилятор также предоставляет `__async_*` помощники и нативные помощники (`__native_*`) в таблице сигнатур.

---

## Примечания и оговорки

- Наличие `.upp` файла не гарантирует полную реализацию; часть модулей неполная (например `std.bz2`/`std.lzma`/`std.zstd` используют собственные ограниченные форматы, `sys.signal` — заглушки).
- Встроенные сигнатуры могут существовать без нативной реализации в lowerer'е; для критичных API проверяйте backend/тесты.
- Bare-metal разработка: используйте `std.io`, `std.cpu`, `std.mem`, `hw.idt`, `hw.pic`, `hw.pit` и другие `hw.*`.
- Кроссплатформенные/hosted задачи: `sys.time` или встроенный `std.time`, `std.crypto`, `std.json`, `sys.fs`, `std.files` и т.д.
- Неотслеживаемые локальные файлы вроде `std/jsonx.upp`, `std/gdt.upp`, `std/paging.upp`, `std/syscall.upp`, `std/telegram.upp` не входят в описанный здесь отслеживаемый состав стандартной библиотеки.
