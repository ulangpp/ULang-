# Справочник стандартной библиотеки (Stdlib)

[English](stdlib_EN.md) | [Русский](stdlib_RU.md)

Стандартная библиотека ULang++ содержит 85+ модулей для системного программирования, криптографии, работы с файлами, сетью и bare-metal разработки.

---

## Импорт модулей

```ulang
#include <std.io>
#include <std.crypto>
#include <std.json>
#include <std.time>
```

---

## Категории модулей

### 1. Bare-metal / Низкоуровневые

#### `std.io` — VGA и Serial I/O
Вывод в VGA текстовый буфер и COM1 serial порт (для bare-metal).

**Функции:**
- `serial_putc(c: int)` — вывести символ в COM1
- `serial_puts(strAddr: int)` — вывести строку в COM1
- `serial_put_int(n: int)` — вывести целое число в COM1
- `vga_clear()` — очистить VGA экран
- `vga_putc(c: int)` — вывести символ в VGA
- `vga_puts(strAddr: int)` — вывести строку в VGA

**Константы:**
- `COM1 := 1016` (0x3F8)
- `VGA_BUFFER := 753664` (0xB8000)

#### `std.cpu` — Процессорные интринсики
Встроенные функции для Ring-0 операций (x86/ARM).

**Функции:**
- `cpu.cli()` — отключить прерывания
- `cpu.sti()` — включить прерывания
- `cpu.hlt()` — остановить процессор
- `cpu.pause()` — подсказка CPU
- `cpu.in8(port: int) -> int` — чтение из порта
- `cpu.out8(port: int, val: int)` — запись в порт
- `cpu.read_cr0() -> int` — чтение CR0
- `cpu.write_cr0(val: int)` — запись CR0
- `cpu.lidt(addr: int)` — загрузить IDT
- `cpu.iret()` — возврат из прерывания

#### `std.mem` — Управление памятью
Аллокатор памяти и доступ к памяти.

**Функции:**
- `mem.alloc(size: int) -> int` — выделить память
- `mem.free(ptr: int)` — освободить память
- `mem.read_u8(addr: int, offset: int) -> int` — чтение байта
- `mem.read_u16(addr: int, offset: int) -> int` — чтение 2 байт
- `mem.read_u32(addr: int, offset: int) -> int` — чтение 4 байт
- `mem.read_u64(addr: int, offset: int) -> int` — чтение 8 байт
- `mem.write_u8(addr: int, offset: int, val: int)` — запись байта
- `mem.write_u16(addr: int, offset: int, val: int)` — запись 2 байт
- `mem.write_u32(addr: int, offset: int, val: int)` — запись 4 байт
- `mem.write_u64(addr: int, offset: int, val: int)` — запись 8 байт
- `mem.zero(addr: int, size: int)` — заполнить нулями

#### `std.idt` — Interrupt Descriptor Table
Управление IDT для bare-metal.

**Функции:**
- `idt.write_gate(offset: int, selector: int, type_attr: int, ist: int, reserved: int)`
- `idt.write_pointer(base: int, limit: int, addr: int)`
- `idt.load(addr: int)`
- `idt.return_from_interrupt()`

#### `std.pic` — Programmable Interrupt Controller
Управление PIC (8259).

**Функции:**
- `pic.remap(offset1: int, offset2: int)`
- `pic.send_eoi(irq: int)`
- `pic.mask_irq(irq: int)`
- `pic.unmask_irq(irq: int)`

#### `std.pit` — Programmable Interval Timer
Управление PIT.

**Функции:**
- `pit.init(freqHz: int)`

#### Аппаратные драйверы (примитивы)
- `std.vga` — VGA текстовый режим
- `std.serial` — Serial порт
- `std.keyboard` — Клавиатура
- `std.pci` — PCI шина
- `std.fat32` — FAT32 (заголовки)
- `std.iso9660` — ISO9660 (заголовки)
- `std.elf_loader` — ELF загрузчик (заголовки)

---

### 2. Кроссплатформенные модули

#### `std.time` — Время и задержки
Работа с временем (Windows/Linux через native DLL/so).

**Функции:**
- `time.time_ms() -> int` — текущее время в миллисекундах
- `time.time_sec() -> int` — текущее время в секундах
- `time.monotonic_us() -> int` — монотонное время в микросекундах
- `time.monotonic_ns() -> int` — монотонное время в наносекундах
- `time.monotonic_ms() -> int` — монотонное время в миллисекундах
- `time.sleep_ms(ms: int)` — задержка в миллисекундах
- `time.sleep_sec(seconds: int)` — задержка в секундах
- `time.format_duration(seconds: int) -> string` — форматирование длительности

#### `std.crypto` — Криптография
Реализация криптографических примитивов на ULang++.

**Хеши:**
- `crypto.sha256(msg: string) -> string` — SHA-256
- `crypto.md5(msg: string) -> string` — MD5
- `crypto.crc32(dataAddr: int, length: int) -> int` — CRC-32
- `crypto.crc32_str(s: string) -> int` — CRC-32 для строки
- `crypto.adler32(dataAddr: int, length: int) -> int` — Adler-32
- `crypto.fnv1a64(dataAddr: int, length: int) -> int` — FNV-1a 64-bit

**Шифрование:**
- `crypto.rc4(keyAddr: int, keyLen: int, dataAddr: int, dataLen: int, outAddr: int)` — RC4
- `crypto.chacha20_xor(key32: string, nonce12: string, counter: int, data: string) -> string` — ChaCha20
- `crypto.encrypt_aead(password_or_key: string, plaintext: string) -> string` — AEAD шифрование
- `crypto.decrypt_aead(password_or_key: string, token_b64: string) -> string` — AEAD расшифрование

**MAC и KDF:**
- `crypto.hmac_sha256(key: string, msg: string) -> string` — HMAC-SHA256
- `crypto.pbkdf2_hmac_sha256(password: string, salt: string, iterations: int, dkLen: int) -> string` — PBKDF2

**Кодирование:**
- `crypto.hex_encode(s: string) -> string` — hex кодирование
- `crypto.hex_decode(s: string) -> string` — hex декодирование
- `crypto.base64_encode(s: string) -> string` — base64 кодирование
- `crypto.base64_decode(s: string) -> string` — base64 декодирование

**CSPRNG:**
- `crypto.csprng_fill(dstAddr: int, length: int) -> bool` — заполнить случайными байтами
- `crypto.csprng_u64() -> int` — случайное 64-битное число
- `crypto.random_bytes(nbytes: int) -> string` — случайные байты
- `crypto.random_string(length: int) -> string` — случайная строка

**Сравнение:**
- `crypto.constant_time_equal(a: string, b: string) -> bool` — constant-time сравнение
- `crypto.constant_time_eq(a: string, b: string) -> bool` — constant-time сравнение

#### `std.json` — JSON
Базовая работа с JSON.

**Функции:**
- `json.escape_string(s: string) -> string` — экранирование строки
- `json.dumps_string(s: string) -> string` — сериализация строки
- `json.dumps_int(n: int) -> string` — сериализация int
- `json.dumps_bool(b: bool) -> string` — сериализация bool
- `json.dumps_list(items: list[string]) -> string` — сериализация списка
- `json.dumps_object(keys: list[string], raw_values: list[string]) -> string` — сериализация объекта
- `json.get_field(raw_json: string, key: string) -> string` — извлечение поля
- `json.validate(raw_json: string) -> bool` — валидация JSON

#### `std.string` — Строки
C-style строковые функции.

**Функции:**
- `string.length(s: string) -> int` — длина строки
- `string.char_at(s: string, index: int) -> int` — символ по индексу
- `string.substring(s: string, start: int, length: int) -> string` — подстрока
- `string.from_code_point(code: int) -> string` — символ из кода

#### `std.fmt` — Форматирование
Форматирование данных.

**Функции:**
- `fmt.hex(val: int) -> string` — hex представление

#### `std.stdlib` — Стандартные функции
Математика и случайные числа.

**Функции:**
- `stdlib.abs(x: int) -> int` — абсолютное значение
- `stdlib.atoi(s: string) -> int` — строка в int
- `stdlib.rand() -> int` — случайное число
- `stdlib.srand(seed: int)` — инициализация генератора

#### `std.ctype` — Символьная классификация
Проверка типов символов.

**Функции:**
- `ctype.is_digit(c: int) -> bool`
- `ctype.is_alpha(c: int) -> bool`
- `ctype.is_alnum(c: int) -> bool`
- `ctype.is_space(c: int) -> bool`
- `ctype.is_lower(c: int) -> bool`
- `ctype.is_upper(c: int) -> bool`

---

### 3. Работа с файлами и файловая система

#### `std.fs` — Файловая система
Операции с файлами (через Win32/POSIX).

#### `std.files` — Файлы
Дополнительные файловые операции.

#### `std.path` — Пути
Операции с путями (заглушка, используйте свои функции).

#### `std.tempfile` — Временные файлы
Создание временных файлов.

---

### 4. Сжатие и архивы

#### `std.zipfile` — ZIP
Работа с ZIP архивами.

#### `std.tarfile` — TAR
Работа с TAR архивами.

#### `std.gzip` — GZIP
Сжатие GZIP.

#### `std.zlib` — ZLIB
Сжатие ZLIB.

#### `std.bz2` — BZ2
Сжатие BZ2.

#### `std.lzma` — LZMA
Сжатие LZMA.

#### `std.zstd` — ZSTD
Сжатие Zstandard.

---

### 5. Сеть

#### `std.net` — Сеть
Сетевые операции.

#### `std.socket` — Сокеты
Работа с сокетами.

#### `std.http` — HTTP
HTTP клиент.

#### `std.ssl` — SSL/TLS
SSL/TLS поддержка.

#### `std.arp` — ARP
ARP протокол.

#### `std.ethernet` — Ethernet
Ethernet фреймы.

#### `std.icmp` — ICMP
ICMP протокол.

---

### 6. Форматы данных

#### `std.csv` — CSV
Парсинг CSV.

#### `std.ini` — INI
Парсинг INI файлов.

#### `std.xml` — XML
Парсинг XML.

#### `std.html` — HTML
Работа с HTML.

#### `std.marshal` — Сериализация
Сериализация данных.

---

### 7. Кодирование

#### `std.base64` — Base64
Base64 кодирование/декодирование.

#### `std.bytes` — Байты
Операции с байтами.

#### `std.endian` — Endianness
Преобразование endianness.

---

### 8. Утилиты

#### `std.random` — Случайные числа
Генерация случайных чисел.

#### `std.uuid` — UUID
Генерация UUID.

#### `std.glob` — Glob patterns
Поиск файлов по шаблону.

#### `std.grep` — Grep
Поиск в файлах.

#### `std.regex` — Регулярные выражения
Регулярные выражения.

#### `std.argparse` — Парсинг аргументов
Обработка аргументов командной строки.

#### `std.logging` — Логирование
Структурированное логирование.

#### `std.testing` — Тестирование
Фреймворк для тестов.

---

### 9. Дата и время

#### `std.datetime` — Дата и время
Работа с датой и временем.

---

### 10. Операционная система

#### `std.os` — ОС
Операции ОС.

#### `std.environ` — Переменные окружения
Переменные окружения.

#### `std.system` — Система
Системные операции.

#### `std.libpath` — Пути к библиотекам
Поиск библиотек.

#### `std.errno` — Коды ошибок
Коды ошибок ОС.

#### `std.signal` — Сигналы
Обработка сигналов.

#### `std.ring3` — Пользовательский режим Ring 3
Фасад юзерспейса над модулями окружения, файловой системы, процессов, потоков и времени (`getpid`, `getenv`, `listdir`, `thread_spawn`, `process_spawn` и другие).

---

### 11. Многопоточность

#### `std.threading` — Потоки
Работа с потоками.

#### `std.multiprocessing` — Многопроцессность
Многопроцессные операции.

#### `std.asyncio` — Async I/O
Асинхронный I/O.

#### `std.sched` — Планировщик
Планировщик задач.

---

### 12. Структуры данных

#### `std.heap` — Куча
Куча (heap data structure).

#### `std.queue` — Очередь
Очередь.

#### `std.rbtree` — Красно-чёрное дерево
Red-black tree.

#### `std.ringbuf` — Кольцевой буфер
Ring buffer.

#### `std.cache` — Кэш
Кэширование.

#### `std.itertools` — Итераторы
Утилиты для итераторов.

---

### 13. Другие модули

#### `std.sqlite3` — SQLite3
База данных SQLite3.

#### `std.urllib2` — URL
Работа с URL.

#### `std.netrc` — Netrc
Файл netrc.

#### `std.email` — Email
Отправка email.

#### `std.colorsys` — Цветовые системы
Преобразования цветов.

#### `std.unicodedata` — Unicode
Данные Unicode.

#### `std.functools` — Функциональное программирование
Функциональные утилиты.

#### `std.fractions` — Дроби
Арифметика дробей.

#### `std.statistics` — Статистика
Статистические функции.

#### `std.bitmap` — Битмап
Операции с битмапами.

#### `std.wave` — Wave audio
Wave аудио.

#### `std.curses` — Curses
Текстовый UI.

#### `std.udll` — User DLL
Пользовательские DLL.

#### `std.hmac` — HMAC
HMAC функции.

#### `std.secrets` — Secrets
Безопасные секреты.

#### `std.numulang` — Numulang
Numulang модуль.

---

## Встроенные функции (без модулей)

Эти функции доступны без импорта:

### Ввод/вывод
- `print(...)` — вывод без новой строки
- `println(...)` — вывод с новой строкой
- `input(prompt?)` — ввод с консоли

### Строки и типы
- `len(x)` — длина
- `string(x)` — конвертация в строку
- `int(x)` — конвертация в int
- `float(x)` — конвертация в float
- `bool(x)` — конвертация в bool

### Коллекции
- `append(list, elem)` — добавить элемент
- `push(list, elem)` — добавить в конец
- `pop(list)` — удалить последний элемент
- `keys(map)` — ключи карты
- `values(map)` — значения карты

### Математика
- `abs(x)` — абсолютное значение
- `min(a, b)` — минимум
- `max(a, b)` — максимум

### Система
- `sleep(ms)` — задержка
- `exit(code)` — выход

---

## Замечания

- Модули с .upp файлами имеют полную реализацию
- Некоторые модули (`std.math`, `std.path`, и др.) могут быть заглушками (stubs)
- Для bare-metal разработки используйте `std.io`, `std.cpu`, `std.mem`, `std.idt`, `std.pic`, `std.pit`
- Для кроссплатформенных задач используйте `std.time`, `std.crypto`, `std.json`, `std.fs`
