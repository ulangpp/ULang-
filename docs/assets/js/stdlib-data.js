// ULang++ 2.4.4 Standard Library & Builtins Catalog
// Extracted directly from std/*.upp and compiler/src/typecheck/builtins_table.cpp

window.ULANG_STDLIB = [
  // === 1. СИСТЕМНЫЕ И ОС ===
  {
    name: "std.mem",
    category: "system",
    source: "builtin + std/mem",
    desc: "Ручное управление кучей (first-fit free-list аллокатор с автоматическим ростом арен через VirtualAlloc/mmap), прямое чтение и запись физической/виртуальной памяти и MMIO.",
    funcs: [
      "mem.alloc(size: int) -> int",
      "mem.free(ptr: int) -> void",
      "mem.zero(addr: int, size: int) -> void",
      "mem.read_u8(addr: int, offset: int) -> int",
      "mem.read_u16(addr: int, offset: int) -> int",
      "mem.read_u32(addr: int, offset: int) -> int",
      "mem.read_u64(addr: int, offset: int) -> int",
      "mem.read_i8(addr: int, offset: int) -> int",
      "mem.read_i16(addr: int, offset: int) -> int",
      "mem.write_u8(addr: int, offset: int, val: int) -> void",
      "mem.write_u16(addr: int, offset: int, val: int) -> void",
      "mem.write_u32(addr: int, offset: int, val: int) -> void",
      "mem.write_u64(addr: int, offset: int, val: int) -> void"
    ],
    example: `use std.mem
use std.string

func main() {
    buf := mem.alloc(64)
    defer mem.free(buf)
    mem.write_u64(buf, 123456789, 0)
    println(mem.read_u64(buf, 0))
}`
  },
  {
    name: "std.os",
    category: "system",
    source: "std/os.upp",
    desc: "Кроссплатформенные операции с операционной системой: переменные окружения, рабочая директория, файлы, директории, PID и завершение процесса.",
    funcs: [
      "pub func getenv(k: string) -> string",
      "pub func putenv(k: string, v: string) -> bool",
      "pub func getcwd() -> string",
      "pub func chdir(path: string) -> int",
      "pub func remove(path: string) -> bool",
      "pub func mkdir(path: string) -> bool",
      "pub func listdir(path: string) -> list[string]",
      "pub func isfile(path: string) -> bool",
      "pub func isdir(path: string) -> bool",
      "pub func exists(path: string) -> bool",
      "pub func getpid() -> int",
      "pub func exit_process(code: int)"
    ],
    example: `use std.os

func main() {
    println("CWD: " + os.getcwd())
    println("PID: " + string(os.getpid()))
    home := os.getenv("HOME")
    if len(home) == 0 { home = os.getenv("USERPROFILE") }
    println("Home: " + home)
}`
  },
  {
    name: "std.environ",
    category: "system",
    source: "std/environ.upp",
    desc: "Чтение и изменение переменных окружения текущего процесса с поддержкой значения по умолчанию.",
    funcs: [
      "pub func get(name: string) -> string",
      "pub func get_default(name: string, default_val: string) -> string",
      "pub func set(name: string, value: string) -> bool"
    ]
  },
  {
    name: "std.env",
    category: "system",
    source: "builtin",
    desc: "Встроенный модуль окружения: PATH, домашняя директория, имя хоста, определение ОС (Windows/Linux).",
    funcs: [
      "env.get_env(name: string) -> string",
      "env.all_env() -> map[string, json]",
      "env.expand_env(s: string) -> string",
      "env.get_path() -> list[string]",
      "env.add_path(p: string) -> bool",
      "env.add_user_path(p: string) -> bool",
      "env.add_system_path(p: string) -> bool",
      "env.has_path(p: string) -> bool",
      "env.home_dir() -> string",
      "env.hostname() -> string",
      "env.is_windows() -> bool",
      "env.is_linux() -> bool"
    ]
  },
  {
    name: "std.system",
    category: "system",
    source: "std/system.upp",
    desc: "Высокоуровневые файловые операции и утилиты ОС: рекурсивное копирование, перемещение, удаление деревьев каталогов, обход и поиск исполняемых файлов (`which`).",
    funcs: [
      "pub func copy_file(src: string, dst: string) -> bool",
      "pub func move_file(src: string, dst: string) -> bool",
      "pub func remove_file(path: string) -> bool",
      "pub func make_tree(dir: string) -> bool",
      "pub func remove_tree(dir: string) -> bool",
      "pub func list_dir(dir: string) -> list[string]",
      "pub func walk(dir: string) -> list[string]",
      "pub func which(cmd: string) -> string"
    ]
  },
  {
    name: "std.sys",
    category: "system",
    source: "builtin",
    desc: "Мониторинг системных ресурсов: загрузка CPU, RAM, диски, сетевые интерфейсы, процессы, аптайм и информация о пользователе.",
    funcs: [
      "sys.arch() -> string",
      "sys.platform() -> string",
      "sys.cpu_count() -> int",
      "sys.uptime() -> float",
      "sys.boot_time() -> float",
      "sys.ram_usage() -> map[string, json]",
      "sys.virtual_memory() -> map[string, json]",
      "sys.disk_usage(path?: string) -> map[string, json]",
      "sys.disk_partitions() -> list[map[string, json]]",
      "sys.load_avg() -> map[string, json]",
      "sys.network_interfaces() -> list[map[string, json]]",
      "sys.pids() -> list[int]",
      "sys.process_info(pid: int) -> map[string, json]",
      "sys.process_list() -> list[map[string, json]]",
      "sys.whoami() -> map[string, json]"
    ]
  },
  {
    name: "std.platform",
    category: "system",
    source: "builtin",
    desc: "Сведения о платформе, архитектуре, версии ОС, дистрибутиве Linux, возможностях среды исполнения.",
    funcs: [
      "platform.system() -> string",
      "platform.machine() -> string",
      "platform.processor() -> string",
      "platform.node() -> string",
      "platform.release() -> string",
      "platform.version() -> string",
      "platform.uname() -> list[string]",
      "platform.architecture() -> map[string, json]",
      "platform.info() -> map[string, json]",
      "platform.capabilities() -> map[string, json]",
      "platform.has_feature(name: string) -> bool"
    ]
  },
  {
    name: "std.process",
    category: "system",
    source: "builtin",
    desc: "Управление процессами и выполнение внешних команд.",
    funcs: [
      "process.cpu_count() -> int",
      "process.get_pid() -> int",
      "process.get_ppid() -> int",
      "process.exec_cmd(cmd: string) -> map[string, json]",
      "process.exec_bg(cmd: string) -> int",
      "process.process_exists(pid: int) -> bool",
      "process.kill_process(pid: int) -> bool",
      "process.signal_process(pid: int, sig: string) -> bool",
      "process.memory_usage() -> map[string, json]",
      "process.uptime() -> int"
    ]
  },
  {
    name: "std.udll",
    category: "system",
    source: "std/udll.upp",
    desc: "Динамическая загрузка разделяемых библиотек (.dll на Windows, .so на Linux) и разрешение адресов символов через LoadLibrary/dlopen и GetProcAddress/dlsym.",
    funcs: [
      "pub func open(name: string) -> Library",
      "pub func is_open(lib: Library) -> bool",
      "pub func close(lib: Library) -> bool",
      "pub func get_symbol(lib: Library, symbol_name: string) -> Symbol",
      "pub func is_valid(sym: Symbol) -> bool"
    ],
    example: `use std.udll

func main() {
    lib := udll.open("kernel32.dll")
    if udll.is_open(lib) {
        sym := udll.get_symbol(lib, "GetCurrentProcessId")
        println("Symbol valid: " + string(udll.is_valid(sym)))
        udll.close(lib)
    }
}`
  },
  {
    name: "std.mmap",
    category: "system",
    source: "std/mmap.upp",
    desc: "Анонимное отображение страниц памяти (VirtualAlloc / mmap) и прямое чтение/запись байтов и 64-битных слов в регионе.",
    funcs: [
      "pub func map_anonymous(length: int, prot: int) -> MMapRegion",
      "pub func unmap(region: MMapRegion) -> bool",
      "pub func read_u8(region: MMapRegion, offset: int) -> int",
      "pub func write_u8(region: MMapRegion, offset: int, val: int)",
      "pub func read_u64(region: MMapRegion, offset: int) -> int",
      "pub func write_u64(region: MMapRegion, offset: int, val: int)"
    ]
  },
  {
    name: "std.libpath",
    category: "system",
    source: "std/libpath.upp",
    desc: "Объектно-ориентированная работа с путями (по образцу pathlib): объединение, родитель, имя, расширение, создание каталогов, чтение и запись текста.",
    funcs: [
      "pub func new_path(p: string) -> Path",
      "pub func to_string(p: Path) -> string",
      "pub func exists(p: Path) -> bool",
      "pub func is_file(p: Path) -> bool",
      "pub func is_dir(p: Path) -> bool",
      "pub func absolute(p: Path) -> Path",
      "pub func parent(p: Path) -> Path",
      "pub func filename(p: Path) -> string",
      "pub func extension(p: Path) -> string",
      "pub func stem(p: Path) -> string",
      "pub func join(p: Path, segment: string) -> Path",
      "pub func read_text(p: Path) -> string",
      "pub func write_text(p: Path, data: string) -> bool",
      "pub func list_dir(p: Path) -> list[string]",
      "pub func mkdir_p(p: Path) -> bool"
    ]
  },
  {
    name: "std.path",
    category: "system",
    source: "builtin",
    desc: "Функциональная работа с путями в стиле path/filepath: нормализация, join, split, относительные пути, расширения, поиск в PATH.",
    funcs: [
      "path.abs(p: string) -> string",
      "path.base(p: string) -> string",
      "path.clean(p: string) -> string",
      "path.dir(p: string) -> string",
      "path.ext(p: string) -> string",
      "path.stem(p: string) -> string",
      "path.is_abs(p: string) -> bool",
      "path.join(base: string, ...parts: string) -> string",
      "path.rel(base: string, target: string) -> string",
      "path.sep() -> string",
      "path.list_sep() -> string",
      "path.split(p: string) -> list[string]",
      "path.which(cmd: string) -> string | null"
    ]
  },
  {
    name: "std.errno",
    category: "system",
    source: "std/errno.upp",
    desc: "Текстовая расшифровка системных кодов ошибок POSIX/Win32.",
    funcs: [
      "pub func strerror(err: int) -> string"
    ]
  },
  {
    name: "std.signal",
    category: "system",
    source: "std/signal.upp",
    desc: "Константы сигналов POSIX (SIGHUP, SIGINT, SIGTERM и др.), регистрация обработчиков и отправка сигналов.",
    funcs: [
      "pub func sighup() -> int",
      "pub func sigint() -> int",
      "pub func sigquit() -> int",
      "pub func sigill() -> int",
      "pub func sigabrt() -> int",
      "pub func sigfpe() -> int",
      "pub func sigkill() -> int",
      "pub func sigsegv() -> int",
      "pub func sigterm() -> int",
      "pub func register_handler(sig: int) -> int",
      "pub func raise_signal(sig: int) -> int"
    ]
  },
  {
    name: "std.stdlib",
    category: "system",
    source: "std/stdlib.upp",
    desc: "Базовые C-совместимые функции: модуль числа, преобразование C-строки по адресу в целое, ГПСЧ rand/srand.",
    funcs: [
      "pub func abs(n: int) -> int",
      "pub func atoi(addr: int) -> int",
      "pub func rand() -> int",
      "pub func srand(seed: int)"
    ]
  },
  {
    name: "std.power",
    category: "system",
    source: "builtin",
    desc: "Управление питанием, датчики температуры CPU и информация о батарее.",
    funcs: [
      "power.battery_info() -> map[string, json]",
      "power.battery_status() -> map[string, json]",
      "power.cpu_temp() -> list[float]",
      "power.power_plugged() -> bool",
      "power.power_source() -> string",
      "power.sensors() -> list[map[string, json]]",
      "power.suspend() -> bool",
      "power.hibernate() -> bool",
      "power.reboot() -> bool",
      "power.shutdown() -> bool"
    ]
  },
  {
    name: "std.win32",
    category: "system",
    source: "builtin",
    desc: "Специфичные API Windows: реестр, службы Windows, WMI-запросы, редакция и версия системы.",
    funcs: [
      "win32.edition() -> string",
      "win32.version_info() -> map[string, json]",
      "win32.reg_open_key(root: string, path: string, mode?: string) -> int",
      "win32.reg_read_value(key: int, name: string) -> json",
      "win32.reg_write_value(key: int, name: string, val: string | int, kind?: string) -> bool",
      "win32.reg_enum_keys(key: int) -> list[string]",
      "win32.reg_close_key(key: int) -> bool",
      "win32.service_list() -> list[map[string, json]]",
      "win32.service_info(name: string) -> map[string, json]",
      "win32.wmi_query(wql: string) -> list[json]"
    ]
  },

  // === 2. BARE-METAL И ДРАЙВЕРЫ ===
  {
    name: "std.cpu",
    category: "baremetal",
    source: "builtin",
    desc: "Прямые Ring-0 процессорные инструкции для x86-64 и ARM64: управление прерываниями, портами ввода-вывода, управляющими регистрами, таблицами дескрипторов, системными вызовами и атомарными операциями.",
    funcs: [
      "cpu.cli() / cpu.sti() / cpu.hlt() / cpu.pause()",
      "cpu.in8(port: int) -> int / in16 / in32",
      "cpu.out8(port: int, val: int) / out16 / out32",
      "cpu.read_cr0() / read_cr2() / read_cr3() / read_cr4() -> int",
      "cpu.write_cr0(val: int) / write_cr3 / write_cr4",
      "cpu.invlpg(addr: int)",
      "cpu.rdmsr(msr: int) -> int / wrmsr(msr: int, val: int)",
      "cpu.cpuid(leaf: int, sub: int) -> int / cpuid_eax / ebx / ecx / edx",
      "cpu.lgdt(addr: int) / lidt(addr: int) / ltr(sel: int)",
      "cpu.iret() / eret() / swapgs() / sysretq() / rdtsc() -> int",
      "cpu.enter_userspace(rip: int, rsp: int, rflags: int, cs: int, ss: int)",
      "cpu.atomic_load(addr: int) -> int / atomic_store / atomic_add / atomic_cas",
      "cpu.syscall(num: int, ...args) -> int",
      "ARM64: cpu.dsb() / dmb() / isb() / wfi() / wfe() / sev() / read_vbar_el1() / write_vbar_el1()"
    ],
    example: `use std.cpu

func kernel_main() {
    cpu.cli()
    vendor := cpu.cpuid_ebx(0, 0)
    println("CPUID EBX received")
    loop {
        cpu.hlt()
    }
}`
  },
  {
    name: "std.io",
    category: "baremetal",
    source: "std/io.upp",
    desc: "Низкоуровневый ввод-вывод для bare-metal ядер: запись в последовательный порт COM1 (0x3F8) и текстовый видеобуфер VGA (0xB8000).",
    funcs: [
      "pub func serial_putc(c: int)",
      "pub func serial_puts(strAddr: int)",
      "pub func serial_put_int(n: int)",
      "pub func vga_clear()",
      "pub func vga_putc(c: int)",
      "pub func vga_puts(strAddr: int)"
    ]
  },
  {
    name: "std.idt",
    category: "baremetal",
    source: "std/idt.upp",
    desc: "Построение и загрузка таблицы дескрипторов прерываний (IDT) в режиме x86-64 long mode.",
    funcs: [
      "pub func make_descriptor(handlerAddr: int, selector: int, typeAttr: int) -> IDTGateDescriptor",
      "pub func write_entry(tableAddr: int, index: int, desc: IDTGateDescriptor)",
      "pub func write_gate(tableAddr: int, index: int, handlerAddr: int, selector: int, typeAttr: int)",
      "pub func write_pointer(tableAddr: int, entries: int, idtrAddr: int)",
      "pub func load(idtrAddr: int)",
      "pub func return_from_interrupt()"
    ]
  },
  {
    name: "std.pic",
    category: "baremetal",
    source: "std/pic.upp",
    desc: "Программирование классического контроллера прерываний 8259 PIC: переназначение векторов IRQ, отправка EOI и маскирование линий.",
    funcs: [
      "pub func remap(offset1: int, offset2: int)",
      "pub func send_eoi(irq: int)",
      "pub func mask_irq(irq: int)",
      "pub func unmask_irq(irq: int)"
    ]
  },
  {
    name: "std.pit",
    category: "baremetal",
    source: "std/pit.upp",
    desc: "Инициализация программируемого интервального таймера 8253/8254 PIT с заданной частотой в герцах.",
    funcs: [
      "pub func init(freqHz: int)"
    ]
  },
  {
    name: "std.vga",
    category: "baremetal",
    source: "std/vga.upp",
    desc: "Драйвер текстового режима VGA (80x25, 0xB8000): формирование цветовых атрибутов, позиционирование аппаратного курсора, вывод и очистка экрана.",
    funcs: [
      "pub func make_color(fg: int, bg: int) -> int",
      "pub func set_cursor(row: int, col: int)",
      "pub func put_entry_at(c: int, colorAttr: int, row: int, col: int)",
      "pub func clear_screen(colorAttr: int)"
    ]
  },
  {
    name: "std.serial",
    category: "baremetal",
    source: "std/serial.upp",
    desc: "Драйвер UART (COM1-COM4): настройка скорости (baud rate) и побайтовый обмен через порты.",
    funcs: [
      "pub func open(port: int, baud: int) -> SerialPort",
      "pub func write_byte(sp: SerialPort, b: int)",
      "pub func read_byte(sp: SerialPort) -> int"
    ]
  },
  {
    name: "std.keyboard",
    category: "baremetal",
    source: "std/keyboard.upp",
    desc: "Чтение скан-кодов контроллера PS/2 (порт 0x60/0x64) и преобразование Set-1 скан-кодов в ASCII.",
    funcs: [
      "pub func has_key() -> bool",
      "pub func read_scancode() -> int",
      "pub func scancode_to_ascii(sc: int) -> int"
    ]
  },
  {
    name: "std.pci",
    category: "baremetal",
    source: "std/pci.upp",
    desc: "Конфигурационное пространство шины PCI (порты 0xCF8 / 0xCFC): чтение регистров, Vendor ID и Device ID устройств.",
    funcs: [
      "pub func read_config_u32(bus: int, slot: int, funcNum: int, offset: int) -> int",
      "pub func get_vendor_id(bus: int, slot: int, funcNum: int) -> int",
      "pub func get_device_id(bus: int, slot: int, funcNum: int) -> int"
    ]
  },
  {
    name: "std.bitmap",
    category: "baremetal",
    source: "std/bitmap.upp",
    desc: "Битовые карты для физических аллокаторов страниц (PMM): проверка, установка, сброс и поиск первого свободного бита.",
    funcs: [
      "pub func test_bit(bitmapAddr: int, bitIndex: int) -> bool",
      "pub func set_bit(bitmapAddr: int, bitIndex: int)",
      "pub func clear_bit(bitmapAddr: int, bitIndex: int)",
      "pub func find_first_free(bitmapAddr: int, totalBits: int) -> int"
    ]
  },
  {
    name: "std.fat32",
    category: "baremetal",
    source: "std/fat32.upp",
    desc: "Разбор BIOS Parameter Block (BPB) файловой системы FAT32 и перевод номера кластера в LBA-адрес сектора.",
    funcs: [
      "pub func parse_bpb(sectorAddr: int) -> BPB",
      "pub func cluster_to_lba(bpb: BPB, cluster: int) -> int"
    ]
  },
  {
    name: "std.iso9660",
    category: "baremetal",
    source: "std/iso9660.upp",
    desc: "Парсинг Primary Volume Descriptor (PVD) образов ISO 9660 для загрузчиков CD/DVD.",
    funcs: [
      "pub func parse_pvd(sectorAddr: int) -> VolumeDescriptor"
    ]
  },
  {
    name: "std.elf_loader",
    category: "baremetal",
    source: "std/elf_loader.upp",
    desc: "Разбор заголовков 64-битных ELF-исполняемых файлов (Elf64_Ehdr) в памяти ядра.",
    funcs: [
      "pub func parse_header(fileAddr: int) -> Elf64Header"
    ]
  },

  // === 3. СТРОКИ, ТЕКСТ И ФОРМАТЫ ===
  {
    name: "std.string",
    category: "text",
    source: "builtin + std/string.upp",
    desc: "Полный набор строковых операций компилятора (split, join, replace, trim, slice, format, from_bytes) и низкоуровневые C-функции работы с памятью строк.",
    funcs: [
      "string.length(s: string) -> int / is_empty / is_blank",
      "string.char_at(s: string, i: int) -> string / code_point_at / from_code_point",
      "string.from_bytes(ptr: int, len: int) -> string",
      "string.substring(s: string, start: int, len?: int) -> string / slice",
      "string.split(s: string, sep: string) -> list[string] / lines / words / runes",
      "string.join(parts: list[string], sep: string) -> string",
      "string.contains / starts_with / ends_with / index_of / last_index_of / count",
      "string.replace / replace_n / reverse / repeat / format",
      "string.upper / lower / title / capitalize / trim / trim_left / trim_right / pad",
      "string.is_alpha / is_alphanumeric / is_digit / is_numeric / is_lower / is_upper",
      "C-level (std/string.upp): strlen(addr) / memcmp / memcpy / memset / strcmp / strcpy"
    ],
    example: `use std.string

func main() {
    parts := string.split("alpha,beta,gamma", ",")
    joined := string.join(parts, " | ")
    println(string.upper(joined))
    println(string.trim("  ULang++ 2.4.4  "))
}`
  },
  {
    name: "std.ctype",
    category: "text",
    source: "std/ctype.upp",
    desc: "Классификация ASCII-символов по коду (цифра, буква, пробел, регистр) и смена регистра.",
    funcs: [
      "pub func is_digit(c: int) -> bool",
      "pub func is_alpha(c: int) -> bool",
      "pub func is_alnum(c: int) -> bool",
      "pub func is_space(c: int) -> bool",
      "pub func is_upper(c: int) -> bool",
      "pub func is_lower(c: int) -> bool",
      "pub func to_upper(c: int) -> int",
      "pub func to_lower(c: int) -> int"
    ]
  },
  {
    name: "std.fmt",
    category: "text",
    source: "std/fmt.upp",
    desc: "Низкоуровневое форматирование 64-битных чисел в шестнадцатеричном виде непосредственно в буфер памяти.",
    funcs: [
      "pub func write_hex_digit(bufAddr: int, offset: int, d: int)",
      "pub func format_hex64(bufAddr: int, offset: int, val: int)"
    ]
  },
  {
    name: "std.unicodedata",
    category: "text",
    source: "std/unicodedata.upp",
    desc: "Определение категории символа Unicode, числового значения и признака печатности по code point.",
    funcs: [
      "pub func category(cp: int) -> string",
      "pub func digit(cp: int, default_val: int) -> int",
      "pub func is_printable(cp: int) -> bool",
      "pub func name(cp: int) -> string"
    ]
  },
  {
    name: "std.regex",
    category: "text",
    source: "std/regex.upp + builtin std.re",
    desc: "Регулярные выражения на чистом ULang++ (`std.regex`) и встроенный движок `std.re` (поддержка групп захвата и замены).",
    funcs: [
      "pub func is_match(pattern: string, text: string) -> bool",
      "pub func search(pattern: string, text: string) -> int",
      "pub func findall(pattern: string, text: string) -> list[string]",
      "pub func sub(pattern: string, repl: string, text: string) -> string",
      "builtin std.re: re.match / re.find / re.find_all / re.find_groups / re.replace / re.split"
    ],
    example: `use std.regex

func main() {
    text := "Order #4021 total=1999 status=PAID"
    println(regex.is_match("[0-9]+", text))
    nums := regex.findall("[0-9]+", text)
    println("Matches: " + string(len(nums)))
}`
  },
  {
    name: "std.json",
    category: "text",
    source: "std/json.upp",
    desc: "Сериализация примитивов, списков и объектов в JSON, экранирование строк, извлечение полей и валидация JSON.",
    funcs: [
      "pub func escape_string(s: string) -> string",
      "pub func dumps_string(s: string) -> string",
      "pub func dumps_int(n: int) -> string",
      "pub func dumps_bool(b: bool) -> string",
      "pub func dumps_list(items: list[string]) -> string",
      "pub func dumps_object(keys: list[string], raw_values: list[string]) -> string",
      "pub func get_field(raw_json: string, key: string) -> string",
      "pub func validate(raw_json: string) -> bool"
    ],
    example: `use std.json

func main() {
    keys := ["lang", "version", "native"]
    vals := [json.dumps_string("ULang++"), json.dumps_string("2.4.4"), json.dumps_bool(true)]
    payload := json.dumps_object(keys, vals)
    println(payload)
    println("Valid: " + string(json.validate(payload)))
}`
  },
  {
    name: "std.csv",
    category: "text",
    source: "std/csv.upp",
    desc: "Потоковое и пакетное чтение/запись CSV с поддержкой кавычек и преобразованием строк в карты ключей.",
    funcs: [
      "pub func reader(data: string) -> Reader",
      "pub func has_next(r: Reader) -> bool",
      "pub func read_row(r: Reader) -> list[string]",
      "pub func read_all(r: Reader) -> list[list[string]]",
      "pub func new_writer() -> Writer",
      "pub func writerow(w: Writer, row: list[string])",
      "pub func dump(w: Writer) -> string",
      "pub func parse(content: string) -> list[map[string, string]]"
    ]
  },
  {
    name: "std.ini",
    category: "text",
    source: "std/ini.upp",
    desc: "Парсер, редактор и генератор конфигурационных файлов INI с секциями и ключами.",
    funcs: [
      "pub func parse_config(content: string) -> Config",
      "pub func get(conf: Config, section: string, key: string) -> string",
      "pub func has_key(conf: Config, section: string, key: string) -> bool",
      "pub func set(conf: Config, section: string, key: string, value: string)",
      "pub func dump(conf: Config) -> string",
      "pub func parse(content: string) -> map[string, map[string, string]]"
    ]
  },
  {
    name: "std.xml",
    category: "text",
    source: "std/xml.upp",
    desc: "Древовидный XML-парсер: разбор тегов, атрибутов, дочерних элементов и обратная сериализация.",
    funcs: [
      "pub func parse(content: string) -> XMLElement",
      "pub func get_attr(elem: XMLElement, key: string) -> string",
      "pub func find_child(elem: XMLElement, tag_name: string) -> XMLElement",
      "pub func to_string(elem: XMLElement) -> string"
    ]
  },
  {
    name: "std.html",
    category: "text",
    source: "std/html.upp",
    desc: "Безопасное экранирование и разэкранирование HTML-сущностей (`<`, `>`, `&`, `\"`, `'`).",
    funcs: [
      "pub func escape(s: string) -> string",
      "pub func unescape(s: string) -> string"
    ]
  },
  {
    name: "std.marshal",
    category: "text",
    source: "std/marshal.upp",
    desc: "Быстрая бинарная сериализация 32- и 64-битных целых чисел в память и чтение обратно.",
    funcs: [
      "pub func dump_int64(val: int, dstAddr: int)",
      "pub func load_int64(srcAddr: int) -> int",
      "pub func dump_int32(val: int, dstAddr: int)",
      "pub func load_int32(srcAddr: int) -> int"
    ]
  },
  {
    name: "std.base64",
    category: "text",
    source: "std/base64.upp",
    desc: "Кодирование и декодирование Base64 (стандартный алфавит и URL-safe вариант).",
    funcs: [
      "pub func encode(src: string) -> string",
      "pub func encode_urlsafe(src: string) -> string",
      "pub func decode(src: string) -> string",
      "pub func decode_urlsafe(src: string) -> string"
    ]
  },
  {
    name: "std.bytes",
    category: "text",
    source: "std/bytes.upp",
    desc: "Динамический бинарный буфер `ByteBuffer` с поддержкой записи в Little-Endian и Big-Endian, строк и экспорта в hex/string.",
    funcs: [
      "pub func new_buffer(initial_cap: int) -> ByteBuffer",
      "pub func free_buffer(b: ByteBuffer)",
      "pub func push_byte(b: ByteBuffer, val: int)",
      "pub func push_str(b: ByteBuffer, s: string)",
      "pub func push_u16_le(b: ByteBuffer, val: int)",
      "pub func push_u32_le(b: ByteBuffer, val: int)",
      "pub func push_u64_le(b: ByteBuffer, val: int)",
      "pub func push_u16_be(b: ByteBuffer, val: int)",
      "pub func push_u32_be(b: ByteBuffer, val: int)",
      "pub func get_byte(b: ByteBuffer, idx: int) -> int",
      "pub func clear_buffer(b: ByteBuffer)",
      "pub func to_string(b: ByteBuffer) -> string",
      "pub func to_hex(b: ByteBuffer) -> string"
    ]
  },
  {
    name: "std.endian",
    category: "text",
    source: "std/endian.upp",
    desc: "Преобразование порядка байтов (bswap16/32, htons, ntohs, htonl, ntohl) для сетевых протоколов и бинарных форматов.",
    funcs: [
      "pub func bswap16(val: int) -> int",
      "pub func bswap32(val: int) -> int",
      "pub func htons(v: int) -> int",
      "pub func ntohs(v: int) -> int",
      "pub func htonl(v: int) -> int",
      "pub func ntohl(v: int) -> int"
    ]
  },

  // === 4. КРИПТОГРАФИЯ И БЕЗОПАСНОСТЬ ===
  {
    name: "std.crypto",
    category: "crypto",
    source: "std/crypto.upp",
    desc: "Полный криптографический пакет на чистом ULang++ с опорой на системный CSPRNG (BCryptGenRandom / /dev/urandom, fail-closed при недоступности): SHA-256, HMAC, PBKDF2, ChaCha20, AEAD, CRC32, Adler-32, FNV-1a, constant-time сравнение.",
    funcs: [
      "pub func sha256(msg: string) -> string",
      "pub func hmac_sha256(key: string, msg: string) -> string",
      "pub func pbkdf2_hmac_sha256(password: string, salt: string, iterations: int, dkLen: int) -> string",
      "pub func chacha20_xor(key32: string, nonce12: string, counter: int, data: string) -> string",
      "pub func encrypt_aead(password_or_key: string, plaintext: string) -> string",
      "pub func decrypt_aead(password_or_key: string, token_b64: string) -> string",
      "pub func csprng_fill(dstAddr: int, length: int) -> bool",
      "pub func csprng_u64() -> int",
      "pub func random_bytes(nbytes: int) -> string",
      "pub func random_string(length: int) -> string",
      "pub func constant_time_equal(a: string, b: string) -> bool",
      "pub func constant_time_eq(a: string, b: string) -> bool",
      "pub func hex_encode(s: string) -> string / hex_decode",
      "pub func base64_encode(s: string) -> string / base64_decode",
      "pub func crc32(dataAddr: int, length: int) -> int / crc32_str",
      "pub func adler32(dataAddr: int, length: int) -> int / fnv1a64",
      "pub func rc4(keyAddr: int, keyLen: int, dataAddr: int, dataLen: int, outAddr: int)",
      "pub func band32 / bor32 / bxor32 / bnot32 / bxor8 / rotl32 / rotr32"
    ],
    example: `use std.crypto

func main() {
    digest := crypto.sha256("ULang++")
    println("SHA-256: " + digest)
    token := crypto.encrypt_aead("master-secret", "confidental payload")
    plain := crypto.decrypt_aead("master-secret", token)
    println("Decrypted: " + plain)
}`
  },
  {
    name: "std.hmac",
    category: "crypto",
    source: "std/hmac.upp",
    desc: "Вычисление и проверка кодов аутентичности сообщений HMAC-SHA256 с защитой от timing-атак.",
    funcs: [
      "pub func new_hmac_sha256(key: string, msg: string) -> string",
      "pub func digest(key: string, msg: string) -> string",
      "pub func verify(key: string, msg: string, expected_hex: string) -> bool"
    ]
  },
  {
    name: "std.secrets",
    category: "crypto",
    source: "std/secrets.upp",
    desc: "Криптографически стойкая генерация токенов, случайных чисел без смещения и безопасное сравнение строк.",
    funcs: [
      "pub func randbelow(upper: int) -> int",
      "pub func token_bytes(nbytes: int) -> string",
      "pub func token_hex(nbytes: int) -> string",
      "pub func token_urlsafe(nbytes: int) -> string",
      "pub func compare_digest(a: string, b: string) -> bool",
      "pub func choice(seq: list[any]) -> any"
    ]
  },
  {
    name: "std.uuid",
    category: "crypto",
    source: "std/uuid.upp",
    desc: "Генерация UUID v4 на базе системного CSPRNG и форматирование в стандартный строковый вид.",
    funcs: [
      "pub func v4() -> UUID",
      "pub func to_string(u: UUID) -> string",
      "pub func v4_string() -> string"
    ]
  },

  // === 5. СЕТЬ И ВЕБ ===
  {
    name: "std.net",
    category: "network",
    source: "std/net.upp",
    desc: "Кроссплатформенный стек TCP/UDP сокетов (WinSock2 / POSIX sockets), разрешение DNS, тайм-ауты и высокоуровневая отправка/приём строк.",
    funcs: [
      "pub func ip(a: int, b: int, c: int, d: int) -> IPv4Address",
      "pub func ip_to_string(addr: IPv4Address) -> string",
      "pub func resolve_host(hostname: string) -> string",
      "pub func tcp_socket() -> Socket / udp_socket() -> Socket",
      "pub func is_valid(sock: Socket) -> bool / last_error() -> int",
      "pub func set_reuse_addr(sock: Socket, enable: bool) -> bool",
      "pub func set_timeout(sock: Socket, ms: int) -> bool",
      "pub func bind(sock: Socket, port: int) -> bool / bind_addr(sock, host, port)",
      "pub func local_port(sock: Socket) -> int",
      "pub func listen(sock: Socket, backlog: int) -> bool",
      "pub func accept(sock: Socket) -> Socket",
      "pub func connect(sock: Socket, remote_host: string, port: int) -> bool",
      "pub func send(sock: Socket, bufAddr: int, length: int) -> int / send_str",
      "pub func recv(sock: Socket, bufAddr: int, maxLen: int) -> int / recv_str / recv_all",
      "pub func sendto_str(sock, data, host, port) -> int / recvfrom_str",
      "pub func close(sock: Socket) -> bool"
    ]
  },
  {
    name: "std.socket",
    category: "network",
    source: "std/socket.upp",
    desc: "Упрощённый сокет-API в стиле Python socket.",
    funcs: [
      "pub func socket(family: int, sock_type: int) -> Socket",
      "pub func resolve(host: string) -> string",
      "pub func bind_port(sock: Socket, host: string, port: int) -> bool",
      "pub func listen(sock: Socket, backlog: int) -> bool",
      "pub func accept(sock: Socket) -> Socket",
      "pub func connect(sock: Socket, host: string, port: int) -> bool",
      "pub func send_text(sock: Socket, data: string) -> int",
      "pub func recv_text(sock: Socket, maxLen: int) -> string",
      "pub func close(sock: Socket) -> bool",
      "pub func last_error() -> int"
    ]
  },
  {
    name: "std.http",
    category: "network",
    source: "std/http.upp",
    desc: "HTTP/HTTPS-клиент (WinHTTP на Windows, OpenSSL + сокеты с обязательной проверкой сертификата и hostname на Linux) с поддержкой chunked-ответов, тайм-аутов и конструктором HTTP-ответов.",
    funcs: [
      "pub func request_with_timeout(method: string, url: string, headers: string, body: string, timeoutMs: int) -> HttpResponse",
      "pub func request(method: string, url: string, headers: string, body: string) -> HttpResponse",
      "pub func get(url: string) -> HttpResponse",
      "pub func post(url: string, body: string, content_type: string) -> HttpResponse",
      "pub func put(url: string, body: string, content_type: string) -> HttpResponse",
      "pub func delete_req(url: string) -> HttpResponse",
      "pub func parse_request(raw: string) -> HttpRequest",
      "pub func build_response(status: int, reason: string, content_type: string, body: string) -> string"
    ]
  },
  {
    name: "std.ssl",
    category: "network",
    source: "std/ssl.upp",
    desc: "TLS-обёртки над OpenSSL с верификацией пиров (`SSL_VERIFY_PEER`), HTTPS-запросами и проверкой системного хранилища сертификатов.",
    funcs: [
      "pub func create_default_context() -> SSLContext",
      "pub func wrap_socket(ctx: SSLContext, sockFd: int) -> int",
      "pub func tls_write(sslHandle: int, data: string) -> int",
      "pub func tls_read(sslHandle: int, maxBytes: int) -> string",
      "pub func tls_close(sslHandle: int)",
      "pub func https_get(url: string) -> string",
      "pub func https_post(url: string, body: string, content_type: string) -> string",
      "pub func system_cert_count(store_name: string) -> int"
    ]
  },
  {
    name: "std.urllib2",
    category: "network",
    source: "std/urllib2.upp + builtin",
    desc: "Парсинг и кодирование URL (`quote`, `unquote`, `parse_url`), а также встроенные HTTP/WebSocket-методы.",
    funcs: [
      "pub func quote(s: string) -> string",
      "pub func unquote(s: string) -> string",
      "pub func parse_url(url: string) -> URLParts",
      "builtin: urllib2.get / post / put / delete / head / urlopen / parse_qs / websocket_connect"
    ]
  },
  {
    name: "std.email",
    category: "network",
    source: "std/email.upp",
    desc: "Формирование, разбор MIME-писем и отправка по SMTP поверх `std.net`.",
    funcs: [
      "pub func new_message(from_a: string, to_a: string, subj: string, b: string) -> EmailMessage",
      "pub func as_string(msg: EmailMessage) -> string",
      "pub func parse_message(raw: string) -> EmailMessage",
      "pub func send_smtp(host: string, port: int, msg: EmailMessage) -> bool"
    ]
  },
  {
    name: "std.netrc",
    category: "network",
    source: "std/netrc.upp",
    desc: "Парсинг файлов учётных данных `.netrc` (machine, login, password).",
    funcs: [
      "pub func parse(content: string) -> list[NetrcEntry]"
    ]
  },
  {
    name: "std.ethernet / std.arp / std.icmp",
    category: "network",
    source: "std/ethernet.upp, std/arp.upp, std/icmp.upp",
    desc: "Низкоуровневый разбор сетевых фреймов Ethernet II, пакетов ARP и ICMP (для сетевых утилит и драйверов ОС).",
    funcs: [
      "ethernet.ethertype_ipv4() / ethertype_arp() / ethertype_ipv6()",
      "ethernet.parse_header(packet: list[int]) -> EthernetHeader / format_mac(mac)",
      "arp.arp_request() / arp_reply() / parse(packet: list[int], offset: int) -> ArpPacket",
      "icmp.echo_reply() / echo_request() / parse(packet: list[int], offset: int) -> IcmpHeader"
    ]
  },

  // === 6. ФАЙЛЫ И АРХИВЫ ===
  {
    name: "std.fs",
    category: "files",
    source: "std/fs.upp",
    desc: "Основной модуль файловой системы: работа с путями, создание/удаление файлов и деревьев папок, построчное чтение и запись, чтение строки из stdin.",
    funcs: [
      "pub func path_sep() -> string / join_path(a, b) / parent_dir(p) / abspath(p)",
      "pub func exists(path: string) -> bool / is_dir / is_file / file_size",
      "pub func list_dir(dir_path: string) -> list[string] / walk(root_dir)",
      "pub func mkdir(dir_path: string) -> bool / mkdir_p",
      "pub func remove_file(path: string) -> bool / remove_dir / remove_all",
      "pub func copy_file(src: string, dst: string) -> bool / move_file",
      "pub func read_text(path: string) -> string / write_text / append_text",
      "pub func read_lines(path: string) -> list[string] / write_lines",
      "pub func read_stdin_line() -> string"
    ],
    example: `use std.fs

func main() {
    fs.write_text("demo.txt", "Line 1\nLine 2\n")
    lines := fs.read_lines("demo.txt")
    println("Lines count: " + string(len(lines)))
    fs.remove_file("demo.txt")
}`
  },
  {
    name: "std.files",
    category: "files",
    source: "std/files.upp",
    desc: "Упрощённая обёртка над `std.fs` для быстрого чтения/записи текста, строк и копирования файлов.",
    funcs: [
      "pub func exists(path: string) -> bool / is_file / is_dir / size",
      "pub func read_text / write_text / append_text / read_lines / write_lines",
      "pub func list_dir / walk / copy / move / remove"
    ]
  },
  {
    name: "std.tempfile",
    category: "files",
    source: "std/tempfile.upp",
    desc: "Получение системного временного каталога, генерация уникальных имён временных файлов и директорий.",
    funcs: [
      "pub func gettempdir() -> string",
      "pub func mktemp(suffix: string) -> string",
      "pub func named_temp_file(suffix: string) -> string",
      "pub func mkdtemp(prefix: string) -> string"
    ]
  },
  {
    name: "std.glob",
    category: "files",
    source: "std/glob.upp",
    desc: "Сопоставление имён файлов с wildcard-масками (`*`, `?`, `[...]`) и фильтрация списков путей.",
    funcs: [
      "pub func has_magic(path: string) -> bool",
      "pub func match_pattern(pattern: string, text: string) -> bool",
      "pub func filter(paths: list[string], pattern: string) -> list[string]"
    ]
  },
  {
    name: "std.grep",
    category: "files",
    source: "std/grep.upp",
    desc: "Поиск подстрок и регулярных паттернов в строках, фильтрация и подсчёт совпадений.",
    funcs: [
      "pub func find_match(pattern: string, text: string) -> bool",
      "pub func filter_lines(lines: list[string], pattern: string) -> list[string]",
      "pub func count_matches(lines: list[string], pattern: string) -> int"
    ]
  },
  {
    name: "std.zlib",
    category: "files",
    source: "std/zlib.upp",
    desc: "Сжатие и распаковка DEFLATE и zlib (RFC 1950/1951) как для буферов памяти, так и напрямую для строк.",
    funcs: [
      "pub func deflate_compress(srcAddr: int, length: int, dstAddr: int) -> int",
      "pub func deflate_decompress(srcAddr: int, srcLen: int, dstAddr: int, dstMax: int) -> int",
      "pub func compress(srcAddr: int, length: int, dstAddr: int) -> int",
      "pub func decompress(srcAddr: int, length: int, dstAddr: int) -> int",
      "pub func compress_str(data: string) -> string",
      "pub func decompress_str(zdata: string, max_out: int) -> string"
    ]
  },
  {
    name: "std.gzip",
    category: "files",
    source: "std/gzip.upp",
    desc: "Сжатие и распаковка в формате GZIP (RFC 1952) с заголовком и CRC32.",
    funcs: [
      "pub func compress(srcAddr: int, length: int, dstAddr: int) -> int",
      "pub func decompress(srcAddr: int, length: int, dstAddr: int) -> int",
      "pub func compress_str(data: string) -> string",
      "pub func decompress_str(gz: string, max_out: int) -> string"
    ]
  },
  {
    name: "std.zipfile",
    category: "files",
    source: "std/zipfile.upp",
    desc: "Создание, чтение, добавление файлов и распаковка ZIP-архивов.",
    funcs: [
      "pub func open(path: string) -> ZipArchive",
      "pub func write_entries(path: string, entries: list[ZipEntry]) -> bool",
      "pub func add_file(path: string, entry_name: string, content: string) -> bool",
      "pub func extract_all(zip: ZipArchive, targetDir: string) -> bool"
    ]
  },
  {
    name: "std.tarfile",
    category: "files",
    source: "std/tarfile.upp",
    desc: "Работа с USTAR TAR-архивами: чтение из памяти/файла, добавление записей и извлечение в директорию.",
    funcs: [
      "pub func parse_bytes(raw: string) -> list[TarEntry]",
      "pub func open(path: string) -> TarArchive",
      "pub func add_file(tar_path: string, entry_name: string, content: string) -> bool",
      "pub func extract_all(path: string, outDir: string) -> bool"
    ]
  },
  {
    name: "std.bz2 / std.lzma / std.zstd",
    category: "files",
    source: "std/bz2.upp, std/lzma.upp, std/zstd.upp",
    desc: "Интерфейсы сжатия/распаковки потоков данных в форматах BZip2, LZMA и Zstandard.",
    funcs: [
      "bz2.compress(data: string) -> string / bz2.decompress(data: string) -> string",
      "lzma.compress(data: string) -> string / lzma.decompress(data: string) -> string",
      "zstd.compress(data: string) -> string / zstd.decompress(data: string) -> string"
    ]
  },

  // === 7. МНОГОПОТОЧНОСТЬ И ASYNC ===
  {
    name: "std.threading",
    category: "async",
    source: "std/threading.upp",
    desc: "Нативные потоки ОС (Win32 CreateThread / POSIX pthread), мьютексы (Lock) и события синхронизации (Event).",
    funcs: [
      "pub func current_thread_id() -> int / yield_thread()",
      "pub func spawn(entry_fn: any, arg: int) -> Thread / new_thread(id: int)",
      "pub func join_thread(t: Thread) -> int / is_finished(t: Thread) -> bool",
      "pub func new_lock() -> Lock / try_acquire / acquire_lock / release_lock / destroy_lock",
      "pub func new_event(manual_reset: bool, initial_state: bool) -> Event",
      "pub func set_event / reset_event / wait_event(ev, timeout_ms) / close_event"
    ],
    example: `use std.threading

func worker(x: int) -> int {
    return x * 2
}

func main() {
    fn_ptr := worker
    t := threading.spawn(fn_ptr, 21)
    res := threading.join_thread(t)
    println("Result: " + string(res))
}`
  },
  {
    name: "std.asyncio",
    category: "async",
    source: "std/asyncio.upp",
    desc: "Нативные кооперативные задачи (Future[int]), планировщик event loop, каналы передачи сообщений (AsyncChannel), AsyncMutex и вынос задач в потоки.",
    funcs: [
      "pub func spawn(entry_fn: any, arg: int) -> Future[int]",
      "pub func await_task(t: any) -> int / wait_all() / gather(tasks: list[any])",
      "pub func is_done(t: any) -> bool / cancel(t: any) -> bool / current_task_id() -> int",
      "pub func yield_now() / sleep_ms(ms: int) / sleep(ms: int) / to_thread(fn, arg)",
      "pub func new_channel(cap: int) -> AsyncChannel / send / recv / try_recv / close_channel",
      "pub func new_mutex() -> AsyncMutex / lock / unlock",
      "pub func new_event_loop() / create_task / spawn_async / complete_task / run_until_complete"
    ]
  },
  {
    name: "std.multiprocessing",
    category: "async",
    source: "std/multiprocessing.upp",
    desc: "Запуск дочерних процессов, захват вывода команд, ожидание завершения и принудительное завершение процессов.",
    funcs: [
      "pub func cpu_count() -> int",
      "pub func exec_capture(cmd: string) -> ProcessResult",
      "pub func spawn_process(cmd: string) -> Process / new_process(pid: int)",
      "pub func start(p: Process) -> int / is_alive / join_process / terminate"
    ]
  },
  {
    name: "std.sched",
    category: "async",
    source: "std/sched.upp",
    desc: "Приоритетный планировщик отложенных событий (в стиле Python sched).",
    funcs: [
      "pub func new_scheduler() -> Scheduler",
      "pub func enter(delay: int, priority: int, id: int) -> ScheduledEvent",
      "pub func schedule(s: Scheduler, delay: int, priority: int, id: int) -> ScheduledEvent",
      "pub func cancel(event: ScheduledEvent) -> bool",
      "pub func next_event(s: Scheduler) -> int",
      "pub func pending_count(s: Scheduler) -> int"
    ]
  },

  // === 8. БАЗЫ ДАННЫХ И СТРУКТУРЫ ДАННЫХ ===
  {
    name: "std.sqlite3",
    category: "data",
    source: "std/sqlite3.upp",
    desc: "Работа с базами данных SQLite3 через нативный драйвер (`sqlite3.dll` / `libsqlite3.so`): подключения, курсоры, запросы, rowid и транзакции.",
    funcs: [
      "pub func open_db(filename: string) -> Connection / close_db(conn)",
      "pub func exec_sql(conn: Connection, sql: string) -> bool",
      "pub func query_rows(conn: Connection, sql: string) -> list[list[string]]",
      "pub func cursor(conn: Connection) -> Cursor / execute(cur, sql) / fetchall / fetchone",
      "pub func last_insert_rowid(conn: Connection) -> int / changes(conn) -> int",
      "pub func commit(conn: Connection) -> bool / last_error() -> string"
    ]
  },
  {
    name: "std.heap",
    category: "data",
    source: "std/heap.upp",
    desc: "Двоичная куча (min-heap) фиксированной вместимости для приоритетных очередей и алгоритмов на графах.",
    funcs: [
      "pub func new_heap(capacity: int) -> Heap",
      "pub func parent(i: int) / left_child(i: int) / right_child(i: int) -> int",
      "pub func is_empty(h: Heap) -> bool / peek(h: Heap) -> int",
      "pub func push_val(h: Heap, val: int) -> bool / pop_val(h: Heap) -> int"
    ]
  },
  {
    name: "std.queue",
    category: "data",
    source: "std/queue.upp",
    desc: "FIFO-очередь произвольных значений.",
    funcs: [
      "pub func new_queue() -> Queue",
      "pub func push_item(q: Queue, item: any)",
      "pub func pop_item(q: Queue) -> any",
      "pub func peek(q: Queue) -> any",
      "pub func is_empty(q: Queue) -> bool",
      "pub func length(q: Queue) -> int"
    ]
  },
  {
    name: "std.rbtree",
    category: "data",
    source: "std/rbtree.upp",
    desc: "Самобалансирующееся красно-чёрное дерево поиска (ключ-значение `int -> int`) с O(log n) вставкой и поиском.",
    funcs: [
      "pub func new_tree() -> RBTree / make_node(key: int, val: int) -> RBNode",
      "pub func insert(t: RBTree, key: int, val: int)",
      "pub func contains(t: RBTree, key: int) -> bool",
      "pub func find(t: RBTree, key: int, default_val: int) -> int",
      "pub func size(t: RBTree) -> int"
    ]
  },
  {
    name: "std.ringbuf",
    category: "data",
    source: "std/ringbuf.upp",
    desc: "Кольцевой буфер (ring buffer) без аллокаций в критическом пути — удобен для потокового аудио, сетей и драйверов.",
    funcs: [
      "pub func new_ringbuf(capacity: int) -> RingBuffer",
      "pub func is_full(rb: RingBuffer) -> bool",
      "pub func is_empty(rb: RingBuffer) -> bool",
      "pub func push_head(rb: RingBuffer) -> int",
      "pub func pop_tail(rb: RingBuffer) -> int"
    ]
  },
  {
    name: "std.cache",
    category: "data",
    source: "std/cache.upp",
    desc: "Ограниченный по размеру key-value кэш в памяти.",
    funcs: [
      "pub func new_cache(max_size: int) -> Cache",
      "pub func has(c: Cache, key: string) -> bool",
      "pub func get(c: Cache, key: string, default_val: any) -> any",
      "pub func put(c: Cache, key: string, val: any)",
      "pub func delete(c: Cache, key: string) -> bool",
      "pub func size(c: Cache) -> int / clear(c: Cache)"
    ]
  },
  {
    name: "std.itertools / std.functools",
    category: "data",
    source: "std/itertools.upp, std/functools.upp",
    desc: "Функциональные примитивы (reduce_sum, reduce_mul, identity) и генераторы последовательностей (range_step, zip, product, accumulate, take, cycle).",
    funcs: [
      "itertools: range_step / count / cycle / repeat / take / zip / product / accumulate / reversed / filter_gt",
      "functools: reduce_sum(items, initial) / reduce_mul(items, initial) / identity(x) / cmp_to_key(a, b)"
    ]
  },

  // === 9. МАТЕМАТИКА, ВРЕМЯ, CLI, ТЕСТЫ ===
  {
    name: "std.math",
    category: "utils",
    source: "builtin",
    desc: "Математические константы (PI, E, TAU) и функции (тригонометрия, степени, логарифмы, округление).",
    funcs: [
      "math.PI / math.E / math.TAU",
      "math.sin / cos / tan / asin / acos / atan / atan2",
      "math.sqrt / pow / exp / log / log10 / log2",
      "math.floor / ceil / round / fabs / fmod / hypot"
    ]
  },
  {
    name: "std.fractions / std.statistics / std.numulang",
    category: "utils",
    source: "std/fractions.upp, std/statistics.upp, std/numulang.upp",
    desc: "Рациональные дроби (GCD, арифметика), описательная статистика (среднее, дисперсия, стандартное отклонение, медиана) и векторные вычисления в стиле NumPy.",
    funcs: [
      "fractions: gcd / new / add / sub / mul / div / to_float / to_string",
      "statistics: mean / variance / pvariance / stdev / pstdev / median / min_val / max_val",
      "numulang: zeros / ones / arange / linspace / dot / add / sub / mul / sum / mean / norm"
    ]
  },
  {
    name: "std.random",
    category: "utils",
    source: "std/random.upp",
    desc: "Быстрый PRNG для симуляций, игр и тестов: целые числа, вещественные диапазоны, случайный выбор и перемешивание.",
    funcs: [
      "pub func seed(s: int)",
      "pub func randint(min_val: int, max_val: int) -> int",
      "pub func random() -> float",
      "pub func uniform(a: float, b: float) -> float",
      "pub func choice(items: list[any]) -> any",
      "pub func shuffle(items: list[int]) -> list[int]"
    ]
  },
  {
    name: "std.time / std.datetime",
    category: "utils",
    source: "std/time.upp, std/datetime.upp",
    desc: "Монотонные таймеры высокой точности (мс/мкс/нс), задержки и работа с календарной датой/временем в ISO 8601.",
    funcs: [
      "time: time_ms / time_sec / monotonic_us / monotonic_ns / monotonic_ms / sleep_ms / sleep_sec / format_duration",
      "datetime: unix_timestamp / from_unix / now_utc / now_local / to_iso8601 / to_date_string / to_time_string / is_leap_year / days_in_month / parse_iso"
    ]
  },
  {
    name: "std.argparse",
    category: "utils",
    source: "std/argparse.upp",
    desc: "Разбор аргументов командной строки (`__argv__`): флаги, опции со значением и позиционные аргументы.",
    funcs: [
      "pub func parse_args(argv: list[string]) -> ParsedArgs",
      "pub func has_flag(p: ParsedArgs, name: string) -> bool",
      "pub func get_option(p: ParsedArgs, name: string, fallback: string) -> string",
      "pub func positional_count(p: ParsedArgs) -> int",
      "pub func positional_at(p: ParsedArgs, idx: int) -> string"
    ]
  },
  {
    name: "std.logging",
    category: "utils",
    source: "std/logging.upp",
    desc: "Уровневое логирование (DEBUG, INFO, WARNING, ERROR, CRITICAL) с возможностью записи в файл.",
    funcs: [
      "pub func set_level(lvl: int) / get_level() -> int / set_log_file(path: string)",
      "pub func log(level: int, msg: string)",
      "pub func debug(msg) / info(msg) / warning(msg) / error(msg) / critical(msg)"
    ]
  },
  {
    name: "std.testing",
    category: "utils",
    source: "std/testing.upp",
    desc: "Встроенный фреймворк модульного тестирования программ на ULang++ с отчётом и кодом возврата.",
    funcs: [
      "pub func reset() / passed_count() -> int / failed_count() -> int / summary() -> int",
      "pub func assert_true(name: string, cond: bool) -> bool",
      "pub func assert_false(name: string, cond: bool) -> bool",
      "pub func assert_eq(name: string, actual: int, expected: int) -> bool",
      "pub func assert_eq_str(name: string, actual: string, expected: string) -> bool",
      "pub func assert_contains(name: string, haystack: string, needle: string) -> bool"
    ],
    example: `use std.testing

func main() -> int {
    testing.reset()
    testing.assert_eq("2+2", 2 + 2, 4)
    testing.assert_eq_str("greeting", "hi" + "!", "hi!")
    return testing.summary()
}`
  },
  {
    name: "std.curses / std.colorsys / std.wave",
    category: "utils",
    source: "std/curses.upp, std/colorsys.upp, std/wave.upp",
    desc: "Текстовый терминальный UI (VGA и Serial), конвертация цветовых моделей RGB/HSV и работа с заголовками WAV-аудиофайлов.",
    funcs: [
      "curses: initscr / move / addch / addstr / serial_move / serial_addstr / endwin",
      "colorsys: rgb_to_hsv(r, g, b) -> HSV / hsv_to_rgb(h, s, v) -> RGB",
      "wave: open(path: string) -> WaveFile / write_header(dstAddr, sampleRate, channels, bitsPerSample, dataSize)"
    ]
  }
];
