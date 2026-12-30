# Standard Library Reference

[English](stdlib_EN.md) | [Русский](stdlib_RU.md)

The ULang++ standard library combines `.upp` source modules with compiler-implemented built-in modules and typechecker signatures.

## Inventory and Namespaces

Tracked `.upp` modules in the repository (87 files total):

- **`std/` — 60 modules:** `argparse`, `asyncio`, `base64`, `bytes`, `bz2`, `cache`, `colorsys`, `crypto`, `csv`, `ctype`, `curses`, `datetime`, `email`, `endian`, `files`, `fmt`, `fractions`, `functools`, `glob`, `grep`, `gzip`, `heap`, `hmac`, `html`, `http`, `ini`, `io`, `itertools`, `json`, `libpath`, `logging`, `lzma`, `marshal`, `net`, `netrc`, `numulang`, `queue`, `random`, `rbtree`, `regex`, `sched`, `secrets`, `socket`, `sqlite3`, `ssl`, `statistics`, `stdlib`, `string`, `system`, `tarfile`, `tempfile`, `testing`, `unicodedata`, `urllib2`, `uuid`, `wave`, `xml`, `zipfile`, `zlib`, `zstd`.
- **`hw/` — 16 modules:** `arp`, `bitmap`, `elf_loader`, `ethernet`, `fat32`, `icmp`, `idt`, `iso9660`, `keyboard`, `pci`, `pic`, `pit`, `ring3`, `ringbuf`, `serial`, `vga`.
- **`sys/` — 11 modules:** `environ`, `errno`, `fs`, `mmap`, `multiprocessing`, `os`, `signal`, `threading`, `time`, `udll`, `win32`.

Import hardware and OS modules with their real namespaces: `#include <hw.idt>`, `#include <hw.ring3>`, `#include <sys.fs>`, `#include <sys.time>`, etc. Only `std.threading` and `std.multiprocessing` are compatibility-remapped to the `sys.*` source files; there is no general `std.` → `sys.`/`hw.` remap.

### Compiler Built-in Modules and Signatures

The compiler's builtin signature table (`compiler/src/typecheck/builtins_table.cpp`) defines **46 module keys**:

`archive`, `asyncio`, `audio`, `cli`, `compress`, `cpu`, `crypto`, `csv`, `ctype`, `db`, `devices`, `embed`, `encoding`, `env`, `ffi`, `formats`, `gui`, `http`, `image`, `ini`, `io`, `itertools`, `json`, `libtorch`, `list`, `log`, `map`, `marshal`, `math`, `mem`, `metrics`, `mtproto`, `net`, `path`, `platform`, `power`, `process`, `random`, `re`, `string`, `stdlib`, `sys`, `time`, `udll`, `urllib2`, `win32`.

- **Pure built-in modules** (implemented directly by the compiler, no `.upp` file): `std.cpu`, `std.mem`, `std.math`, `std.list`, `std.env`, `std.process`, `std.cli`.
- **Built-in-only keys without a `std/*.upp` source:** `archive` (`zip` alias), `audio`, `cli`, `compress`, `cpu`, `db`, `devices`, `embed`, `encoding`, `env`, `ffi`, `formats`, `gui`, `image`, `libtorch`, `list`, `log`, `map`, `math`, `mem`, `metrics`, `mtproto`, `path`, `platform`, `power`, `process`, `re` (`regex` alias), `sys`, `time`, `udll`, `win32`.
- **Overlapping built-in keys + `.upp` sources:** `asyncio`, `crypto`, `csv`, `ctype`, `http`, `ini`, `io`, `itertools`, `json`, `marshal`, `net`, `random`, `string`, `stdlib`, `urllib2`. The built-in signatures extend the source API; some entries are signature-only and may not be natively lowered.
- **Typechecker module aliases:** `regex → re`, `str → string`, `zip → archive`.
- Most intrinsic lowering is provided for `cpu`, `mem`, `math`, `io`, `string`, `cli`, `list`, `env`, `process`, `path` (subsets of their signatures).

---

## Built-in Modules (no `.upp` file)

### `std.cpu` — CPU Intrinsics

Ring-0 / low-level operations (x86-64 and ARM64): `cli`, `sti`, `hlt`, `pause`, `in8/16/32`, `out8/16/32`, `read_cr0/2/3/4`, `write_cr0/3/4`, `invlpg`, `rdmsr`, `wrmsr`, `cpuid`, `cpuid_eax/ebx/ecx/edx`, `lidt`, `lgdt`, `ltr`, `iret`, `eret`, `wfi`, `swapgs`, `sysretq`, `rdtsc`, `ud2`, `syscall`, `isr_stub`, `syscall_stub`, `enter_userspace`, `atomic_load/store/add/cas`.

ARM64: `dsb`, `dmb`, `isb`, `mfence`, `wfe`, `sev`; system registers `vbar_el1`, `ttbr0_el1`, `ttbr1_el1`, `sctlr_el1`, `tcr_el1`, `mair_el1`, `elr_el1`, `spsr_el1`, `esr_el1`, `far_el1`, `sp` (read/write pairs where applicable).

### `std.mem` — Memory Management

`alloc`, `free`, `realloc`, `read_u8/u16/u32/u64`, `write_u8/u16/u32/u64`, `read_i8/i16/i32/i64`, `write_i8/i16/i32/i64`, `read_f64`, `write_f64`, `zero`, `fill`, `copy`, `size`, `size_of`, `str_data`, `add`, `is_null`.

### `std.math` — Mathematical Constants & Functions

Constants: `PI`, `E`, `LN2`, `LN10`, `SQRT2`.
Functions: `abs`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sqrt`, `pow`, `log`, `log2`, `log10`, `exp`, `floor`, `ceil`, `round`, `min`, `max`, `clamp`, `hypot`, `deg2rad`, `rad2deg`.

### `std.list` — List Operations

`push`, `pop`, `length`, `map`, `filter`, `reduce`, `find`, `find_index`, `contains`, `index_of`, `slice`, `concat`, `reverse`, `sort`, `unique`, `all`, `any`, `keys`, `values`, `join`, `flatten`, and additional helpers in the builtin signature table (`zip`, `cycle`, `repeat`, `take`, `accumulate`, `product`).

### `std.env` — Environment & OS Info

`get_env`, `set_env`, `unset_env`, `all_env`, `expand_env`, `home_dir`, `username`, `hostname`, `os_name`, `is_linux`, `is_windows`, `working_dir`, `path_separator`, `get_path`, `set_path`, `add_path`, `prepend_path`, `remove_path`, `has_path`, `get_system_path`, `get_user_path`, `persist_user_path`, `add_system_path`, `add_user_path`, `broadcast_env_change`, `which`.

### `std.process` — Process Management

`get_pid`, `get_ppid`, `cpu_count`, `exec_cmd`, `exec_bg`, `kill_process`, `signal_process`, `process_exists`, `memory_usage`, `uptime`.

### `std.cli` — CLI Helpers

`args`, `prompt`, `prompt_password`, `confirm`, `color`, `progress_bar`, `parse`.

### Other Built-in-Only Modules

- `std.path` — path helpers (19 signatures; `path.join` is lowered natively, the rest are mostly signature-level).
- `std.time` — built-in date/time API (`now`, `now_ms`, `now_ns`, `parse`, `format`, `sleep`, `date`, `diff`, `timer`, etc.). This is **different** from `sys.time` (`time_ms`, `monotonic_us`, `sleep_ms`, ...).
- `std.log` — logging helpers (distinct from `std.logging`).
- `std.archive` (alias `zip`) — archive operations (`list`, `tar_create`, `tar_extract`, `zip_create`, `zip_extract`).
- `std.compress` — `gzip_compress/decompress`, `zlib_compress/decompress`.
- `std.re` (alias `regex`) — regular-expression API.
- `std.map`, `std.sys`, `std.udll`, `std.win32` — additional built-in signatures.
- `std.gui`, `std.image`, `std.audio`, `std.db`, `std.devices`, `std.embed`, `std.encoding`, `std.ffi`, `std.formats`, `std.libtorch`, `std.metrics`, `std.mtproto`, `std.platform`, `std.power` — built-in signature domains exposed by the typechecker; some are partial or signature-only in this build.

---

## Source Modules (`std/`)

### Bare-metal / I/O

#### `std.io` — VGA and Serial I/O
Output to VGA text buffer and COM1 serial port (bare-metal; also has built-in signatures).

- `serial_putc(c: int)`, `serial_puts(strAddr: int)`, `serial_put_int(n: int)`
- `vga_clear()`, `vga_putc(c: int)`, `vga_puts(strAddr: int)`
- Constants: `COM1 := 1016` (0x3F8), `VGA_BUFFER := 753664` (0xB8000)

### Cross-platform Core

#### `std.crypto` — Cryptography
Source implementations in `std/crypto.upp` plus built-in signatures.

- Hashing/MAC/KDF/encoding sources include SHA-256, ChaCha20, AEAD encrypt/decrypt (password/key), HMAC-SHA256, PBKDF2-HMAC-SHA256, CRC-32, Adler-32, FNV-1a 64, RC4, hex/base64, CSPRNG, random bytes/string, constant-time comparison.
- The built-in signature table also declares MD5, SHA-1, SHA-512, AES encrypt/decrypt (including password variants), HMAC-MD5/SHA-512, HMAC-SHA512, random helpers and UUID. Check the actual implementation path for your target before relying on those; not every built-in signature has a native/source body.

#### `std.json` — JSON
Source helper functions include `escape_string`, `dumps_string`, `dumps_int`, `dumps_bool`, `dumps_list`, `dumps_object`, `get_field`, `validate`. Built-in signatures also expose `encode`, `parse`, `prettify`, `query`, `stringify`, `validate`.

#### `std.string` — Strings
Source API includes `length`, `char_at`, `substring`, `from_code_point`; the built-in signature table and `tests/` also use higher-level helpers such as `trim`, `lower`, `starts_with`, `ends_with`, `contains`, `split`, `join`, `replace`, `index_of`.

#### `std.fmt` — Formatting
`write_hex_digit(bufAddr, offset, d)`, `format_hex64(bufAddr, offset, val)`. There is no `fmt.hex`.

#### `std.stdlib` — Standard Functions
`abs(x: int)`, `atoi(addr: int)` (takes a memory address, not a `string`), `rand()`, `srand(seed)`.

#### `std.ctype` — Character Classification
`is_digit`, `is_alpha`, `is_alnum`, `is_space`, `is_lower`, `is_upper`, `to_upper`, `to_lower`.

### Filesystem and OS-bound

- `std.files` — file helpers in `std/`.
- `std.tempfile` — temporary files.
- `std.path` — built-in path helper module (no `std/path.upp`).
- `sys.fs` — file operations (`join_path`, `parent_dir`, `exists`, `is_dir`, `is_file`, `file_size`, `abspath`, `list_dir`, `walk`, `mkdir`, `mkdir_p`, `remove_file`, `remove_dir`, `remove_all`, `copy_file`, `move_file`, `read_text`, `write_text`, `append_text`, `read_lines`, `write_lines`, `read_stdin_line`, ...).
- `sys.os`, `sys.environ`, `sys.errno`, `sys.signal`, `sys.mmap`, `sys.time`, `sys.udll`, `sys.win32` — OS/environment/time/library/Windows APIs. `sys.signal` is currently no-op stubs. `sys.mmap.map_anonymous` returns a fixed fake address.
- `std.libpath`, `std.system` — library path and system helpers.

`sys.time` provides `time_ms`, `time_sec`, `monotonic_us`, `monotonic_ns`, `monotonic_ms`, `sleep_ms`, `sleep_sec`, `format_duration`. The built-in `std.time` has a different API (see above).

### Compression and Archives

- `std.zipfile`, `std.tarfile`, `std.gzip`, `std.zlib` — archive/compression implementations.
- `std.bz2` — custom `UBZ1` RLE format (not real bzip2).
- `std.lzma` — wrapper over `std.zstd` (not real LZMA).
- `std.zstd` — custom `UZS1` format (not full Zstandard).

### Networking and Protocols

- `std.net`, `std.socket`, `std.http`, `std.ssl`.
- `std.email`, `std.netrc`, `std.urllib2`, `std.xml`, `std.html`.
- Hardware/protocol modules live under `hw/`: `hw.arp` (ARP), `hw.ethernet` (Ethernet frames), `hw.icmp` (ICMP).

### Data Formats and Encoding

- `std.csv`, `std.ini`, `std.json`, `std.marshal`, `std.xml`, `std.html`.
- `std.base64`, `std.bytes`, `std.endian`, `std.hex` helpers are in `crypto`/`base64`.

### Utilities

- `std.random`, `std.uuid`, `std.glob`, `std.grep`, `std.regex`, `std.argparse`, `std.logging`, `std.testing`.
- `std.datetime`, `std.fractions`, `std.statistics`, `std.colorsys`, `std.unicodedata`, `std.functools`, `std.numulang`.
- `std.hmac`, `std.secrets`.

### Concurrency

- `sys.threading` / `std.threading` — OS threads (`spawn`, `join_thread`, ...).
- `sys.multiprocessing` / `std.multiprocessing` — processes.
- `std.asyncio` — async I/O / tasks / channels / mutexes.
- `std.sched` — scheduler helpers.
- `std.queue`, `std.rbtree`, `std.heap`, `std.cache`, `std.itertools` — data structures and iterators.
- `hw.ringbuf`, `hw.bitmap` — ring buffer and bitmap.

### Databases, Audio, UI, and Other

- `std.sqlite3` — SQLite3 wrapper.
- `std.wave` — WAV audio; `std.curses` — text UI; `std.email` — email helpers.
- `std.udll` / `sys.udll` — dynamic library helpers.
- `hw.ring3` — Ring 3 user-mode facade (see `docs/language_EN.md`).

### Hardware Modules (`hw/`)

- `hw.idt` — Interrupt Descriptor Table (`write_gate`, `write_pointer`, `load`, `return_from_interrupt`; struct-returning helpers are limited in the backend).
- `hw.pic` — 8259 PIC (`remap`, `send_eoi`, `mask_irq`, `unmask_irq`).
- `hw.pit` — PIT (`init(freqHz)`).
- `hw.vga`, `hw.serial`, `hw.keyboard`, `hw.pci` — primitive hardware helpers.
- `hw.fat32`, `hw.iso9660`, `hw.elf_loader` — header decoders only (no full data reads).
- `hw.arp`, `hw.ethernet`, `hw.icmp` — network protocol helpers.
- `hw.ringbuf`, `hw.bitmap`, `hw.ring3` — data structures and Ring 3 facade.

---

## Built-in Functions (No Import Required)

### I/O
- `print(...)` — output without newline
- `println(...)` — output with newline
- `input(prompt?)` — console input
- `console(...)` — console helper

### Strings and Types
- `len(x)` — length
- `string(x)` — convert to string
- `int(x)` — convert to int
- `float(x)` — convert to float
- `bool(x)` — convert to bool

### Collections
- `append(list, elem)`, `push(list, elem)`, `pop(list)`, `keys(map)`, `values(map)`

### Math and System
- `abs(x)`, `min(a, b)`, `max(a, b)`
- `sleep(ms)`, `exit(code)`, `assert(cond)`

The compiler also exposes `__async_*` helpers and native helpers (`__native_*`) in the builtin signature table.

---

## Notes and Caveats

- Having a `.upp` file does not guarantee a complete implementation; several modules are partial (for example `std.bz2`/`std.lzma`/`std.zstd` use custom limited formats, `sys.signal` is stubbed).
- Built-in signature entries can exist without a native lowerer implementation; verify against the backend/tests for critical APIs.
- Bare-metal development: use `std.io`, `std.cpu`, `std.mem`, `hw.idt`, `hw.pic`, `hw.pit`, and other `hw.*` modules.
- Cross-platform/hosted tasks: use `sys.time` or the built-in `std.time`, `std.crypto`, `std.json`, `sys.fs`, `std.files`, etc.
- Untracked local files such as `std/jsonx.upp`, `std/gdt.upp`, `std/paging.upp`, `std/syscall.upp`, `std/telegram.upp` are not part of the tracked standard-library inventory documented here.
