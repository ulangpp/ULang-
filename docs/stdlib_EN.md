# Standard Library Reference

[English](stdlib_EN.md) | [Русский](stdlib_RU.md)

The ULang++ standard library contains **87+ modules** (87 `.upp` files in `std/` + 7 built-in modules) for systems programming, cryptography, file operations, networking, and bare-metal development.

---

## Module Types

### Built-in Modules (implemented in C++, no `.upp` files)
These modules are compiled into the compiler binary and provide core functionality:

#### `std.cpu` — CPU Intrinsics
Ring-0 operations (x86/ARM64): `cli`, `sti`, `hlt`, `pause`, `in8/16/32`, `out8/16/32`, `read_cr0/2/3/4`, `write_cr0/3/4`, `invlpg`, `rdmsr`, `wrmsr`, `cpuid`, `lidt`, `lgdt`, `ltr`, `iret`, `eret`, `wfi`, `swapgs`, `sysretq`, `rdtsc`, `atomic_load/store/add/cas`, ARM64: `dsb`, `dmb`, `isb`, `mfence`, `wfe`, `sev`, system registers (`vbar_el1`, `ttbr0_el1`, `ttbr1_el1`, `sctlr_el1`, `tcr_el1`, `mair_el1`, `elr_el1`, `spsr_el1`, `esr_el1`, `far_el1`, `sp`), `enter_userspace`.

#### `std.mem` — Memory Management
`alloc`, `free`, `realloc`, `read_u8/u16/u32/u64`, `write_u8/u16/u32/u64`, `read_i8/i16/i32/i64`, `write_i8/i16/i32/i64`, `read_f64`, `write_f64`, `zero`, `fill`, `copy`, `size`, `size_of`, `str_data`, `add`, `is_null`.

#### `std.math` — Mathematical Constants & Functions
Constants: `PI`, `E`, `LN2`, `LN10`, `SQRT2`.
Functions: `abs`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sqrt`, `pow`, `log`, `log2`, `log10`, `exp`, `floor`, `ceil`, `round`, `min`, `max`, `clamp`, `hypot`, `deg2rad`, `rad2deg`.

#### `std.list` — List Operations
`push`, `pop`, `length`, `map`, `filter`, `reduce`, `find`, `find_index`, `contains`, `index_of`, `slice`, `concat`, `reverse`, `sort`, `unique`, `all`, `any`, `keys`, `values`, `join`, `flatten`, `zip`, `cycle`, `repeat`, `take`, `accumulate`, `product`.

#### `std.env` — Environment & OS Info
`get_env`, `set_env`, `unset_env`, `all_env`, `expand_env`, `home_dir`, `username`, `hostname`, `os_name`, `is_linux`, `is_windows`, `working_dir`, `path_separator`, `get_path`, `set_path`, `add_path`, `prepend_path`, `remove_path`, `has_path`, `get_system_path`, `get_user_path`, `persist_user_path`, `add_system_path`, `add_user_path`, `broadcast_env_change`, `which`.

#### `std.process` — Process Management
`get_pid`, `get_ppid`, `cpu_count`, `exec_cmd`, `exec_bg`, `kill_process`, `signal_process`, `process_exists`, `memory_usage`, `uptime`.

#### `std.cli` — CLI Helpers
`args`, `prompt`, `prompt_password`, `confirm`, `color`, `progress_bar`, `parse`.

---

### File-based Modules (87+ modules in `std/` folder)
These are loaded as `.upp` source files from the `std/` directory.

---

## Module Categories (File-based)

### 1. Bare-metal / Low-level

#### `std.io` — VGA and Serial I/O
Output to VGA text buffer and COM1 serial port (for bare-metal).

**Functions:**
- `serial_putc(c: int)` — output character to COM1
- `serial_puts(strAddr: int)` — output string to COM1
- `serial_put_int(n: int)` — output integer to COM1
- `vga_clear()` — clear VGA screen
- `vga_putc(c: int)` — output character to VGA
- `vga_puts(strAddr: int)` — output string to VGA

**Constants:**
- `COM1 := 1016` (0x3F8)
- `VGA_BUFFER := 753664` (0xB8000)

#### `std.idt` — Interrupt Descriptor Table
IDT management for bare-metal.

**Functions:**
- `idt.write_gate(offset: int, selector: int, type_attr: int, ist: int, reserved: int)`
- `idt.write_pointer(base: int, limit: int, addr: int)`
- `idt.load(addr: int)`
- `idt.return_from_interrupt()`

#### `std.pic` — Programmable Interrupt Controller
PIC (8259) management.

**Functions:**
- `pic.remap(offset1: int, offset2: int)`
- `pic.send_eoi(irq: int)`
- `pic.mask_irq(irq: int)`
- `pic.unmask_irq(irq: int)`

#### `std.pit` — Programmable Interval Timer
PIT management.

**Functions:**
- `pit.init(freqHz: int)`

#### Hardware Drivers (primitives)
- `std.vga` — VGA text mode
- `std.serial` — Serial port
- `std.keyboard` — Keyboard
- `std.pci` — PCI bus
- `std.fat32` — FAT32 (headers only)
- `std.iso9660` — ISO9660 (headers only)
- `std.elf_loader` — ELF loader (headers only)

---

### 2. Cross-platform Modules

#### `std.time` — Time and Sleep
Time operations (Windows/Linux via native DLL/so).

**Functions:**
- `time.time_ms() -> int` — current time in milliseconds
- `time.time_sec() -> int` — current time in seconds
- `time.monotonic_us() -> int` — monotonic time in microseconds
- `time.monotonic_ns() -> int` — monotonic time in nanoseconds
- `time.monotonic_ms() -> int` — monotonic time in milliseconds
- `time.sleep_ms(ms: int)` — sleep in milliseconds
- `time.sleep_sec(seconds: int)` — sleep in seconds
- `time.format_duration(seconds: int) -> string` — format duration

#### `std.crypto` — Cryptography
Cryptographic primitives implemented in ULang++.

**Hashes:**
- `crypto.sha256(msg: string) -> string` — SHA-256
- `crypto.md5(msg: string) -> string` — MD5
- `crypto.crc32(dataAddr: int, length: int) -> int` — CRC-32
- `crypto.crc32_str(s: string) -> int` — CRC-32 for string
- `crypto.adler32(dataAddr: int, length: int) -> int` — Adler-32
- `crypto.fnv1a64(dataAddr: int, length: int) -> int` — FNV-1a 64-bit

**Encryption:**
- `crypto.rc4(keyAddr: int, keyLen: int, dataAddr: int, dataLen: int, outAddr: int)` — RC4
- `crypto.chacha20_xor(key32: string, nonce12: string, counter: int, data: string) -> string` — ChaCha20
- `crypto.encrypt_aead(password_or_key: string, plaintext: string) -> string` — AEAD encryption
- `crypto.decrypt_aead(password_or_key: string, token_b64: string) -> string` — AEAD decryption

**MAC and KDF:**
- `crypto.hmac_sha256(key: string, msg: string) -> string` — HMAC-SHA256
- `crypto.pbkdf2_hmac_sha256(password: string, salt: string, iterations: int, dkLen: int) -> string` — PBKDF2

**Encoding:**
- `crypto.hex_encode(s: string) -> string` — hex encoding
- `crypto.hex_decode(s: string) -> string` — hex decoding
- `crypto.base64_encode(s: string) -> string` — base64 encoding
- `crypto.base64_decode(s: string) -> string` — base64 decoding

**CSPRNG:**
- `crypto.csprng_fill(dstAddr: int, length: int) -> bool` — fill with random bytes
- `crypto.csprng_u64() -> int` — random 64-bit number
- `crypto.random_bytes(nbytes: int) -> string` — random bytes
- `crypto.random_string(length: int) -> string` — random string

**Comparison:**
- `crypto.constant_time_equal(a: string, b: string) -> bool` — constant-time comparison
- `crypto.constant_time_eq(a: string, b: string) -> bool` — constant-time comparison

#### `std.json` — JSON
Basic JSON operations.

**Functions:**
- `json.escape_string(s: string) -> string` — escape string
- `json.dumps_string(s: string) -> string` — serialize string
- `json.dumps_int(n: int) -> string` — serialize int
- `json.dumps_bool(b: bool) -> string` — serialize bool
- `json.dumps_list(items: list[string]) -> string` — serialize list
- `json.dumps_object(keys: list[string], raw_values: list[string]) -> string` — serialize object
- `json.get_field(raw_json: string, key: string) -> string` — extract field
- `json.validate(raw_json: string) -> bool` — validate JSON

#### `std.string` — Strings
C-style string functions.

**Functions:**
- `string.length(s: string) -> int` — string length
- `string.char_at(s: string, index: int) -> int` — character at index
- `string.substring(s: string, start: int, length: int) -> string` — substring
- `string.from_code_point(code: int) -> string` — character from code point

#### `std.fmt` — Formatting
Data formatting.

**Functions:**
- `fmt.hex(val: int) -> string` — hex representation

#### `std.stdlib` — Standard Functions
Math and random numbers.

**Functions:**
- `stdlib.abs(x: int) -> int` — absolute value
- `stdlib.atoi(s: string) -> int` — string to int
- `stdlib.rand() -> int` — random number
- `stdlib.srand(seed: int)` — seed random generator

#### `std.ctype` — Character Classification
Character type checks.

**Functions:**
- `ctype.is_digit(c: int) -> bool`
- `ctype.is_alpha(c: int) -> bool`
- `ctype.is_alnum(c: int) -> bool`
- `ctype.is_space(c: int) -> bool`
- `ctype.is_lower(c: int) -> bool`
- `ctype.is_upper(c: int) -> bool`

---

### 3. File Operations and Filesystem

#### `std.fs` — Filesystem
File operations (via Win32/POSIX).

#### `std.files` — Files
Additional file operations.

#### `std.path` — Paths
Path operations (stub, implement your own).

#### `std.tempfile` — Temporary Files
Create temporary files.

---

### 4. Compression and Archives

#### `std.zipfile` — ZIP
ZIP archive operations.

#### `std.tarfile` — TAR
TAR archive operations.

#### `std.gzip` — GZIP
GZIP compression.

#### `std.zlib` — ZLIB
ZLIB compression.

#### `std.bz2` — BZ2
BZ2 compression.

#### `std.lzma` — LZMA
LZMA compression.

#### `std.zstd` — ZSTD
Zstandard compression.

---

### 5. Networking

#### `std.net` — Network
Network operations.

#### `std.socket` — Sockets
Socket operations.

#### `std.http` — HTTP
HTTP client.

#### `std.ssl` — SSL/TLS
SSL/TLS support.

#### `std.arp` — ARP
ARP protocol.

#### `std.ethernet` — Ethernet
Ethernet frames.

#### `std.icmp` — ICMP
ICMP protocol.

---

### 6. Data Formats

#### `std.csv` — CSV
CSV parsing.

#### `std.ini` — INI
INI file parsing.

#### `std.xml` — XML
XML parsing.

#### `std.html` — HTML
HTML operations.

#### `std.marshal` — Serialization
Data serialization.

---

### 7. Encoding

#### `std.base64` — Base64
Base64 encoding/decoding.

#### `std.bytes` — Bytes
Byte operations.

#### `std.endian` — Endianness
Endianness conversion.

---

### 8. Utilities

#### `std.random` — Random Numbers
Random number generation.

#### `std.uuid` — UUID
UUID generation.

#### `std.glob` — Glob Patterns
File pattern matching.

#### `std.grep` — Grep
File search.

#### `std.regex` — Regular Expressions
Regular expressions.

#### `std.argparse` — Argument Parsing
Command-line argument parsing.

#### `std.logging` — Logging
Structured logging.

#### `std.testing` — Testing
Testing framework.

---

### 9. Date and Time

#### `std.datetime` — Date and Time
Date and time operations.

---

### 10. Operating System

#### `std.os` — OS
OS operations.

#### `std.environ` — Environment Variables
Environment variables.

#### `std.system` — System
System operations.

#### `std.libpath` — Library Paths
Library path resolution.

#### `std.errno` — Error Codes
OS error codes.

#### `std.signal` — Signals
Signal handling.

#### `std.ring3` — Ring 3 User Mode
User-space facade over environment, filesystem, process, thread, and time modules (`getpid`, `getenv`, `listdir`, `thread_spawn`, `process_spawn`, and more).

---

### 11. Multithreading

#### `std.threading` — Threading
Thread operations.

#### `std.multiprocessing` — Multiprocessing
Multiprocess operations.

#### `std.asyncio` — Async I/O
Asynchronous I/O.

#### `std.sched` — Scheduler
Task scheduler.

---

### 12. Data Structures

#### `std.heap` — Heap
Heap data structure.

#### `std.queue` — Queue
Queue.

#### `std.rbtree` — Red-black Tree
Red-black tree.

#### `std.ringbuf` — Ring Buffer
Ring buffer.

#### `std.cache` — Cache
Caching.

#### `std.itertools` — Iterators
Iterator utilities.

---

### 13. Other Modules

#### `std.sqlite3` — SQLite3
SQLite3 database.

#### `std.urllib2` — URL
URL operations.

#### `std.netrc` — Netrc
Netrc file.

#### `std.email` — Email
Email sending.

#### `std.colorsys` — Color Systems
Color conversions.

#### `std.unicodedata` — Unicode
Unicode data.

#### `std.functools` — Functional Programming
Functional utilities.

#### `std.fractions` — Fractions
Fraction arithmetic.

#### `std.statistics` — Statistics
Statistical functions.

#### `std.bitmap` — Bitmap
Bitmap operations.

#### `std.wave` — Wave Audio
Wave audio.

#### `std.curses` — Curses
Text UI.

#### `std.udll` — User DLL
User DLLs.

#### `std.hmac` — HMAC
HMAC functions.

#### `std.secrets` — Secrets
Secure secrets.

#### `std.numulang` — Numulang
Numulang module.

---

## Built-in Functions (No Import Required)

These functions are available without importing any module:

### I/O
- `print(...)` — output without newline
- `println(...)` — output with newline
- `input(prompt?)` — console input

### Strings and Types
- `len(x)` — length
- `string(x)` — convert to string
- `int(x)` — convert to int
- `float(x)` — convert to float
- `bool(x)` — convert to bool

### Collections
- `append(list, elem)` — append element
- `push(list, elem)` — push to end
- `pop(list)` — pop last element
- `keys(map)` — map keys
- `values(map)` — map values

### Math
- `abs(x)` — absolute value
- `min(a, b)` — minimum
- `max(a, b)` — maximum

### System
- `sleep(ms)` — sleep
- `exit(code)` — exit

---

## Notes

- Modules with .upp files have full implementations
- Some modules (`std.math`, `std.path`, etc.) may be stubs
- For bare-metal development, use `std.io`, `std.cpu`, `std.mem`, `std.idt`, `std.pic`, `std.pit`
- For cross-platform tasks, use `std.time`, `std.crypto`, `std.json`, `std.fs`
