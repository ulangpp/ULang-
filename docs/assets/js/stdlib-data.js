// ULang++ 2.4.4 — Полный детальный справочник стандартной библиотеки
// Каждый модуль std/*.upp и встроенные модули компилятора описаны раздельно.

window.ULANG_STDLIB = [
  // ===================== 1. СИСТЕМНЫЕ И ОС =====================
  {
    name: "std.mem",
    category: "system",
    source: "builtin + runtime",
    desc: "Низкоуровневое управление памятью: потокобезопасный first-fit free-list аллокатор кучи с автоматическим слиянием/разделением блоков и ростом арен через ОС (VirtualAlloc / mmap), а также прямое чтение и запись по линейным и MMIO адресам.",
    notes: "В нативном рантайме размер выделяемых блоков выравнивается по 16 байтам; блоки >= 32 байт могут дробиться при переиспользовании. Всегда парно освобождайте память через mem.free() или defer mem.free(ptr).",
    funcs: [
      { sig: "mem.alloc(size: int) -> int", doc: "Выделяет size байт в куче и возвращает 64-битный адрес (или 0 при неверном размере / OOM)" },
      { sig: "mem.realloc(ptr: int, new_size: int) -> int", doc: "Изменяет размер ранее выделенного блока (builtin)" },
      { sig: "mem.free(ptr: int) -> bool", doc: "Возвращает блок в список свободных блоков кучи (ptr == 0 безопасно игнорируется)" },
      { sig: "mem.zero(addr: int, size: int) -> bool", doc: "Заполняет size байт по адресу addr нулями" },
      { sig: "mem.fill(addr: int, byteVal: int, size: int) -> bool", doc: "Заполняет область памяти значением byteVal" },
      { sig: "mem.copy(dst: int, src: int, size: int) -> bool", doc: "Копирует size байт из src в dst" },
      { sig: "mem.is_null(ptr: int) -> bool", doc: "Проверяет равенство указателя нулю" },
      { sig: "mem.str_data(s: string) -> int", doc: "Возвращает указатель на байтовые данные строки" },
      { sig: "mem.read_u8(addr: int, offset?: int) -> int", doc: "Читает беззнаковый 8-битный байт по адресу addr + offset" },
      { sig: "mem.read_u16(addr: int, offset?: int) -> int", doc: "Читает беззнаковое 16-битное слово (LE)" },
      { sig: "mem.read_u32(addr: int, offset?: int) -> int", doc: "Читает беззнаковое 32-битное двойное слово" },
      { sig: "mem.read_u64(addr: int, offset?: int) -> int", doc: "Читает 64-битное слово" },
      { sig: "mem.read_i8(addr: int, offset?: int) -> int", doc: "Читает 8-битное значение с расширением" },
      { sig: "mem.read_i16(addr: int, offset?: int) -> int", doc: "Читает 16-битное значение" },
      { sig: "mem.read_i32(addr: int, offset?: int) -> int", doc: "Читает 32-битное знаковое целое" },
      { sig: "mem.read_i64(addr: int, offset?: int) -> int", doc: "Читает 64-битное знаковое целое" },
      { sig: "mem.read_f64(addr: int, offset?: int) -> float", doc: "Читает 64-битное число IEEE 754 float" },
      { sig: "mem.write_u8(addr: int, val: int, offset?: int)", doc: "Записывает 8-битное значение (в std.mem builtin второй аргумент val, третий offset)" },
      { sig: "mem.write_u16(addr: int, val: int, offset?: int)", doc: "Записывает 16-битное значение" },
      { sig: "mem.write_u32(addr: int, val: int, offset?: int)", doc: "Записывает 32-битное значение" },
      { sig: "mem.write_u64(addr: int, val: int, offset?: int)", doc: "Записывает 64-битное значение" },
      { sig: "mem.write_f64(addr: int, val: float, offset?: int)", doc: "Записывает 64-битный float" }
    ],
    example: `#include <std.mem>

func main() -> int {
    buf := mem.alloc(64)
    defer mem.free(buf)
    mem.write_u64(buf, 123456789, 0)
    mem.write_u8(buf, 65, 8)
    println(mem.read_u64(buf, 0))
    println(mem.read_u8(buf, 8))
    return 0
}`
  },
  {
    name: "std.os",
    category: "system",
    source: "std/os.upp",
    desc: "Кроссплатформенный интерфейс операционной системы: переменные окружения, смена и получение текущей директории, базовые операции с файлами/каталогами, PID процесса и немедленный выход.",
    funcs: [
      { sig: "pub func getenv(k: string) -> string", doc: "Читает переменную окружения k (пустая строка, если не задана)" },
      { sig: "pub func putenv(k: string, v: string) -> bool", doc: "Устанавливает переменную окружения k = v" },
      { sig: "pub func getcwd() -> string", doc: "Возвращает текущий рабочий каталог процесса" },
      { sig: "pub func chdir(path: string) -> int", doc: "Меняет рабочий каталог (0 при успехе)" },
      { sig: "pub func remove(path: string) -> bool", doc: "Удаляет файл по пути path" },
      { sig: "pub func mkdir(path: string) -> bool", doc: "Создаёт директорию" },
      { sig: "pub func listdir(path: string) -> list[string]", doc: "Список имён записей в директории" },
      { sig: "pub func isfile(path: string) -> bool", doc: "Проверяет, что путь является обычным файлом" },
      { sig: "pub func isdir(path: string) -> bool", doc: "Проверяет, что путь является директорией" },
      { sig: "pub func exists(path: string) -> bool", doc: "Проверяет существование пути в ФС" },
      { sig: "pub func getpid() -> int", doc: "Возвращает идентификатор текущего процесса (PID)" },
      { sig: "pub func exit_process(code: int)", doc: "Завершает процесс с кодом возврата code" }
    ],
    example: `#include <std.os>

func main() -> int {
    println("CWD: " + os.getcwd())
    println("PID: " + string(os.getpid()))
    return 0
}`
  },
  {
    name: "std.environ",
    category: "system",
    source: "std/environ.upp",
    desc: "Минималистичная обёртка над переменными окружения с поддержкой значения по умолчанию.",
    funcs: [
      { sig: "pub func get(name: string) -> string", doc: "Читает переменную окружения name" },
      { sig: "pub func get_default(name: string, default_val: string) -> string", doc: "Читает переменную name или возвращает default_val, если она пуста" },
      { sig: "pub func set(name: string, value: string) -> bool", doc: "Устанавливает значение переменной окружения" }
    ]
  },
  {
    name: "std.env",
    category: "system",
    source: "builtin",
    desc: "Встроенный модуль окружения: чтение/запись всех переменных, управление системным и пользовательским PATH, определение платформы и домашней директории.",
    funcs: [
      { sig: "env.get_env(name: string) -> string", doc: "Получить значение переменной окружения" },
      { sig: "env.set_env(name: string, val: string) -> bool", doc: "Установить переменную окружения" },
      { sig: "env.unset_env(name: string) -> bool", doc: "Удалить переменную окружения" },
      { sig: "env.all_env() -> map[string, json]", doc: "Словарь всех переменных окружения" },
      { sig: "env.expand_env(s: string) -> string", doc: "Подставляет переменные вида $VAR / %VAR%" },
      { sig: "env.get_path() -> list[string]", doc: "Список директорий из PATH" },
      { sig: "env.get_user_path() / get_system_path() -> list[string]", doc: "Пользовательский и системный PATH" },
      { sig: "env.add_path / add_user_path / add_system_path(dir: string) -> bool", doc: "Добавление каталога в PATH" },
      { sig: "env.prepend_path / remove_path / has_path(dir: string) -> bool", doc: "Управление записями PATH" },
      { sig: "env.home_dir() -> string / working_dir() -> string", doc: "Домашний и рабочий каталоги" },
      { sig: "env.hostname() -> string / username() -> string", doc: "Имя хоста и текущего пользователя" },
      { sig: "env.is_windows() -> bool / is_linux() -> bool / os_name() -> string", doc: "Определение операционной системы" },
      { sig: "env.which(cmd: string) -> string | null", doc: "Поиск исполняемого файла в PATH" }
    ]
  },
  {
    name: "std.system",
    category: "system",
    source: "std/system.upp",
    desc: "Высокоуровневые файловые и системные утилиты на базе std.fs: рекурсивное создание/удаление деревьев директорий, обход walk и поиск бинарников в PATH.",
    funcs: [
      { sig: "pub func copy_file(src: string, dst: string) -> bool", doc: "Копирует файл src в dst" },
      { sig: "pub func move_file(src: string, dst: string) -> bool", doc: "Перемещает/переименовывает файл" },
      { sig: "pub func remove_file(path: string) -> bool", doc: "Удаляет файл" },
      { sig: "pub func make_tree(dir: string) -> bool", doc: "Рекурсивно создаёт дерево директорий (mkdir -p)" },
      { sig: "pub func remove_tree(dir: string) -> bool", doc: "Рекурсивно удаляет директорию и всё её содержимое" },
      { sig: "pub func list_dir(dir: string) -> list[string]", doc: "Список элементов директории" },
      { sig: "pub func walk(dir: string) -> list[string]", doc: "Рекурсивный список всех файлов в поддереве dir" },
      { sig: "pub func which(cmd: string) -> string", doc: "Ищет исполняемый файл cmd по PATH" }
    ]
  },
  {
    name: "std.sys",
    category: "system",
    source: "builtin",
    desc: "Системный мониторинг: информация о CPU, оперативной и виртуальной памяти, дисках, процессах, сетевых интерфейсах и текущем пользователе.",
    funcs: [
      { sig: "sys.arch() -> string / platform() -> string", doc: "Архитектура и ОС" },
      { sig: "sys.cpu_count() -> int", doc: "Число логических ядер процессора" },
      { sig: "sys.uptime() -> float / boot_time() -> float", doc: "Время работы системы в секундах и время загрузки" },
      { sig: "sys.ram_usage() -> map[string, json]", doc: "Использование RAM (total_mb, free_mb, percent_used)" },
      { sig: "sys.virtual_memory() -> map[string, json]", doc: "Подробная статистика виртуальной памяти" },
      { sig: "sys.disk_usage(path?: string) -> map[string, json]", doc: "Занятое и свободное место на диске" },
      { sig: "sys.disk_partitions() -> list[map[string, json]]", doc: "Список смонтированных разделов" },
      { sig: "sys.load_avg() -> map[string, json]", doc: "Средняя загрузка системы" },
      { sig: "sys.network_interfaces() -> list[map[string, json]]", doc: "Сетевые интерфейсы и адреса" },
      { sig: "sys.pids() -> list[int] / process_list() -> list[map[string, json]]", doc: "Список активных процессов" },
      { sig: "sys.process_info(pid: int) -> map[string, json]", doc: "Детали конкретного процесса" },
      { sig: "sys.whoami() -> map[string, json]", doc: "Текущий пользователь, хост и статус администратора" }
    ]
  },
  {
    name: "std.platform",
    category: "system",
    source: "builtin",
    desc: "Сведения о платформе, архитектуре, дистрибутиве и доступных функциях рантайма.",
    funcs: [
      { sig: "platform.system() -> string / release() -> string / version() -> string", doc: "Имя и версия ОС" },
      { sig: "platform.machine() -> string / processor() -> string / node() -> string", doc: "Аппаратная платформа и имя узла" },
      { sig: "platform.uname() -> list[string]", doc: "Кортеж системных сведений в стиле POSIX uname" },
      { sig: "platform.architecture() -> map[string, json]", doc: "Разрядность и формат исполняемых файлов" },
      { sig: "platform.linux_distro() -> map[string, string]", doc: "Сведения о дистрибутиве Linux" },
      { sig: "platform.win32_ver() -> list[json]", doc: "Сведения о версии Windows" },
      { sig: "platform.info() -> map[string, json] / capabilities() -> map[string, json]", doc: "Сводная информация и поддерживаемые возможности" },
      { sig: "platform.has_feature(name: string) -> bool / api_version() -> string", doc: "Проверка поддержки возможности name" }
    ]
  },
  {
    name: "std.process",
    category: "system",
    source: "builtin",
    desc: "Управление процессами и выполнение дочерних команд.",
    funcs: [
      { sig: "process.cpu_count() -> int", doc: "Количество доступных ядер CPU" },
      { sig: "process.get_pid() -> int / get_ppid() -> int", doc: "PID текущего и родительского процессов" },
      { sig: "process.exec_cmd(cmd: string) -> map[string, json]", doc: "Выполнить команду с захватом кода возврата и вывода" },
      { sig: "process.exec_bg(cmd: string) -> int", doc: "Запустить команду в фоне и вернуть PID" },
      { sig: "process.process_exists(pid: int) -> bool", doc: "Проверить существование процесса pid" },
      { sig: "process.kill_process(pid: int) -> bool", doc: "Принудительно завершить процесс" },
      { sig: "process.signal_process(pid: int, sig: string) -> bool", doc: "Отправить сигнал процессу" },
      { sig: "process.memory_usage() -> map[string, json] / uptime() -> int", doc: "Потребление памяти и время работы процесса" }
    ]
  },
  {
    name: "std.ring3",
    category: "system",
    source: "std/ring3.upp",
    structs: ["Process", "Thread"],
    desc: "Интерфейс пользовательского режима (Ring 3): единый фасад над std.env, std.fs, std.process, std.multiprocessing, std.threading и std.time для процессов, потоков, окружения и файловых операций.",
    funcs: [
      { sig: "pub func getpid() -> int", doc: "PID текущего процесса" },
      { sig: "pub func exit_process(code: int)", doc: "Завершает процесс с кодом code" },
      { sig: "pub func getenv(name: string) -> string / setenv(name: string, value: string) -> bool", doc: "Чтение и установка переменных окружения" },
      { sig: "pub func get_working_dir() -> string", doc: "Текущий рабочий каталог" },
      { sig: "pub func exists(path: string) -> bool / is_file(path: string) -> bool / is_dir(path: string) -> bool", doc: "Проверка существования и типа пути" },
      { sig: "pub func listdir(path: string) -> list[string]", doc: "Список имён записей в каталоге" },
      { sig: "pub func file_size(path: string) -> int", doc: "Размер файла в байтах" },
      { sig: "pub func join_path(a: string, b: string) -> string / parent_dir(p: string) -> string", doc: "Сборка и разбор путей" },
      { sig: "pub func read_file(path: string) -> string / write_file(path: string, content: string) -> bool", doc: "Чтение и запись текстового файла" },
      { sig: "pub func sleep_ms(ms: int) / uptime_ms() -> int", doc: "Сон и монотонное время работы" },
      { sig: "pub func thread_current_id() -> int / thread_yield() -> int", doc: "Идентификатор и уступка текущего потока" },
      { sig: "pub func thread_spawn(entry: any, arg: int) -> Thread / thread_join(t: Thread) -> int / thread_is_finished(t: Thread) -> bool", doc: "Запуск, ожидание и проверка потока" },
      { sig: "pub func process_spawn(cmd: string) -> Process / process_alive(p: Process) -> bool / process_join(p: Process) -> int / process_terminate(p: Process) -> bool", doc: "Запуск и управление дочерним процессом" },
      { sig: "pub func process_cpu_count() -> int", doc: "Число доступных ядер CPU" }
    ],
    example: `#include <std.ring3>

func main() {
    println("PID: " + string(ring3.getpid()))
    println("CPUs: " + string(ring3.process_cpu_count()))
    println("cwd: " + ring3.get_working_dir())
    path := ring3.join_path(ring3.get_working_dir(), "ring3_demo.txt")
    _ := ring3.write_file(path, "hello from ring 3")
    println("read: " + ring3.read_file(path))
    ring3.sleep_ms(1)
}`
  },
  {
    name: "std.udll",
    category: "system",
    source: "std/udll.upp",
    structs: ["Library", "Symbol"],
    desc: "Динамическая загрузка нативных разделяемых библиотек (.dll на Windows, .so на Linux) и разрешение адресов экспортированных символов во время выполнения.",
    funcs: [
      { sig: "pub func open(name: string) -> Library", doc: "Загружает динамическую библиотеку по имени или пути" },
      { sig: "pub func is_open(lib: Library) -> bool", doc: "Проверяет успешность загрузки библиотеки" },
      { sig: "pub func close(lib: Library) -> bool", doc: "Выгружает библиотеку (FreeLibrary / dlclose)" },
      { sig: "pub func get_symbol(lib: Library, symbol_name: string) -> Symbol", doc: "Получает адрес функции/символа по имени" },
      { sig: "pub func is_valid(sym: Symbol) -> bool", doc: "Проверяет, что адрес символа не равен 0" }
    ],
    example: `#include <std.udll>

func main() -> int {
    lib := udll.open("kernel32.dll")
    if udll.is_open(lib) {
        sym := udll.get_symbol(lib, "GetCurrentProcessId")
        println("Symbol valid: " + string(udll.is_valid(sym)))
        udll.close(lib)
    }
    return 0
}`
  },
  {
    name: "std.mmap",
    category: "system",
    source: "std/mmap.upp",
    structs: ["MMapRegion"],
    desc: "Анонимное отображение страниц виртуальной памяти ОС (VirtualAlloc / mmap) с заданными правами защиты (RW / RWX) и прямым чтением/записью байтов и 64-битных слов.",
    funcs: [
      { sig: "pub func map_anonymous(length: int, prot: int) -> MMapRegion", doc: "Выделяет анонимный регион размером length байт (prot: 3=RW, 7=RWX)" },
      { sig: "pub func unmap(region: MMapRegion) -> bool", doc: "Освобождает отображённый регион памяти" },
      { sig: "pub func read_u8(region: MMapRegion, offset: int) -> int", doc: "Читает байт по смещению offset" },
      { sig: "pub func write_u8(region: MMapRegion, offset: int, val: int)", doc: "Записывает байт по смещению offset" },
      { sig: "pub func read_u64(region: MMapRegion, offset: int) -> int", doc: "Читает 64-битное слово" },
      { sig: "pub func write_u64(region: MMapRegion, offset: int, val: int)", doc: "Записывает 64-битное слово" }
    ]
  },
  {
    name: "std.libpath",
    category: "system",
    source: "std/libpath.upp",
    structs: ["Path"],
    desc: "Объектно-ориентированная работа с путями файловой системы в стиле Python pathlib.",
    funcs: [
      { sig: "pub func new_path(p: string) -> Path", doc: "Создаёт объект Path из строки" },
      { sig: "pub func to_string(p: Path) -> string", doc: "Преобразует Path обратно в строку" },
      { sig: "pub func exists(p: Path) -> bool", doc: "Проверяет существование пути" },
      { sig: "pub func is_file(p: Path) -> bool", doc: "Проверяет, что объект является файлом" },
      { sig: "pub func is_dir(p: Path) -> bool", doc: "Проверяет, что объект является директорией" },
      { sig: "pub func absolute(p: Path) -> Path", doc: "Возвращает абсолютный путь" },
      { sig: "pub func parent(p: Path) -> Path", doc: "Возвращает родительский каталог" },
      { sig: "pub func filename(p: Path) -> string", doc: "Имя файла с расширением" },
      { sig: "pub func extension(p: Path) -> string", doc: "Расширение файла (с точкой)" },
      { sig: "pub func stem(p: Path) -> string", doc: "Имя файла без расширения" },
      { sig: "pub func join(p: Path, segment: string) -> Path", doc: "Присоединяет дочерний сегмент пути" },
      { sig: "pub func read_text(p: Path) -> string", doc: "Читает весь файл как UTF-8 текст" },
      { sig: "pub func write_text(p: Path, data: string) -> bool", doc: "Записывает текст в файл" },
      { sig: "pub func list_dir(p: Path) -> list[string]", doc: "Возвращает содержимое каталога" },
      { sig: "pub func mkdir_p(p: Path) -> bool", doc: "Создаёт каталог со всеми родителями" }
    ]
  },
  {
    name: "std.path",
    category: "system",
    source: "builtin",
    desc: "Функциональные операции с путями в стиле path/filepath.",
    funcs: [
      { sig: "path.abs(p: string) -> string / clean(p: string) -> string", doc: "Абсолютный и нормализованный путь" },
      { sig: "path.base(p: string) -> string / dir(p: string) -> string", doc: "Последний сегмент и каталог" },
      { sig: "path.ext(p: string) -> string / stem(p: string) -> string", doc: "Расширение и имя без расширения" },
      { sig: "path.is_abs(p: string) -> bool", doc: "Является ли путь абсолютным" },
      { sig: "path.join(a: string, ...parts: string) -> string / join_list(parts: list[string]) -> string", doc: "Объединение сегментов пути" },
      { sig: "path.rel(base: string, target: string) -> string", doc: "Относительный путь от base к target" },
      { sig: "path.sep() -> string / list_sep() -> string", doc: "Системные разделители путей и PATH" },
      { sig: "path.split(p: string) -> list[string] / split_list(p: string) -> list[string]", doc: "Разбиение пути" },
      { sig: "path.to_slash / from_slash / matches(pattern, path) / which(cmd)", doc: "Конвертация слешей, glob и поиск команд" }
    ]
  },
  {
    name: "std.errno",
    category: "system",
    source: "std/errno.upp",
    desc: "Расшифровка числовых кодов ошибок ОС (POSIX errno) в человекочитаемые сообщения.",
    funcs: [
      { sig: "pub func strerror(err: int) -> string", doc: "Возвращает описание ошибки по коду err" }
    ]
  },
  {
    name: "std.signal",
    category: "system",
    source: "std/signal.upp",
    desc: "Стандартные номера сигналов POSIX, регистрация обработчиков и отправка сигналов текущему процессу.",
    funcs: [
      { sig: "pub func sighup() -> int / sigint() -> int / sigquit() -> int", doc: "Коды SIGHUP (1), SIGINT (2), SIGQUIT (3)" },
      { sig: "pub func sigill() -> int / sigabrt() -> int / sigfpe() -> int", doc: "Коды SIGILL (4), SIGABRT (6), SIGFPE (8)" },
      { sig: "pub func sigkill() -> int / sigsegv() -> int / sigterm() -> int", doc: "Коды SIGKILL (9), SIGSEGV (11), SIGTERM (15)" },
      { sig: "pub func register_handler(sig: int) -> int", doc: "Регистрирует обработчик сигнала sig" },
      { sig: "pub func raise_signal(sig: int) -> int", doc: "Отправляет сигнал sig текущему процессу" }
    ]
  },
  {
    name: "std.stdlib",
    category: "system",
    source: "std/stdlib.upp",
    desc: "Базовые C-совместимые функции: модуль числа, разбор целого из C-строки и генератор случайных чисел rand/srand.",
    funcs: [
      { sig: "pub func abs(n: int) -> int", doc: "Абсолютное значение целого числа" },
      { sig: "pub func atoi(addr: int) -> int", doc: "Преобразует null-terminated ASCII строку по адресу addr в int" },
      { sig: "pub func rand() -> int", doc: "Следующее псевдослучайное число (LCG)" },
      { sig: "pub func srand(seed: int)", doc: "Инициализация seed для rand()" }
    ]
  },
  {
    name: "std.power",
    category: "system",
    source: "builtin",
    desc: "Управление состоянием питания системы, опрос батареи и датчиков температуры CPU.",
    funcs: [
      { sig: "power.battery_info() / battery_status() -> map[string, json]", doc: "Состояние и характеристики аккумулятора" },
      { sig: "power.power_plugged() -> bool / power_source() -> string", doc: "Подключено ли питание от сети" },
      { sig: "power.cpu_temp() -> list[float] / sensors() -> list[map[string, json]]", doc: "Показания термодатчиков" },
      { sig: "power.suspend() / hibernate() / reboot() / shutdown() -> bool", doc: "Управление питанием ОС" }
    ]
  },
  {
    name: "std.devices",
    category: "system",
    source: "builtin",
    desc: "Перечисление подключённых устройств ОС и отслеживание событий подключения.",
    funcs: [
      { sig: "devices.list(kind?: string) -> list[map[string, json]]", doc: "Список устройств (опционально с фильтром по классу)" },
      { sig: "devices.get(id: string) -> json", doc: "Подробная информация об устройстве" },
      { sig: "devices.watch_events(callback: any, timeout_ms?: int) -> bool", doc: "Отслеживание событий устройств" }
    ]
  },
  {
    name: "std.win32",
    category: "system",
    source: "std/win32.upp",
    desc: "Интеграция с Windows: системный реестр, службы Windows, WMI-запросы, редакция и версия Windows.",
    funcs: [
      { sig: "win32.edition() -> string / version_info() -> map[string, json] / license_status() -> map[string, json]", doc: "Сведения о Windows (версии — строки)" },
      { sig: "win32.reg_open_key(root: string, path: string, mode: string) -> int", doc: "Открыть ключ реестра; mode: \"\" — чтение, \"write\" — запись (создаёт ключ)" },
      { sig: "win32.reg_read_value(key: int, name: string) -> string", doc: "Прочитать значение (числа — в десятичном виде)" },
      { sig: "win32.reg_write_value(key: int, name: string, val: string, kind: string) -> bool / reg_write_int(key: int, name: string, val: int, kind: string) -> bool", doc: "Записать строку или число; kind: \"\", \"expand\", \"binary\", \"qword\"" },
      { sig: "win32.reg_enum_keys(key: int) -> list[string] / reg_close_key(key: int) -> bool", doc: "Перечисление подключей и закрытие" },
      { sig: "win32.service_list() -> list[map[string, json]] / service_info(name: string)", doc: "Список и статус служб Windows" },
      { sig: "win32.service_start(name: string) / service_stop(name: string) -> bool", doc: "Запуск и остановка служб (нужны права администратора)" },
      { sig: "win32.wmi_query(wql: string) -> list[json] / wmi_get_class(cls: string) -> list[json]", doc: "Запросы к WMI; каждая строка — компактный JSON" }
    ]
  },

  // ===================== 2. BARE-METAL И ДРАЙВЕРЫ =====================
  {
    name: "std.cpu",
    category: "baremetal",
    source: "builtin",
    desc: "Ring-0 процессорные интринсики для x86-64 и ARM64: управление прерываниями, портовый ввод-вывод, управляющие регистры CR0-CR4 и EL1, MSR, CPUID, таблицы GDT/IDT/TSS, системные вызовы, ловушка ud2 и атомарные операции.",
    funcs: [
      { sig: "cpu.cli() / cpu.sti() / cpu.hlt() / cpu.pause() / cpu.ud2()", doc: "Запретить/разрешить прерывания, остановить ядро, подсказка spinlock, инструкция ud2 (0x0F 0x0B #UD на x86-64, nop на ARM64)" },
      { sig: "cpu.in8(port) / in16(port) / in32(port) -> int", doc: "Чтение 8/16/32-битного порта ввода-вывода" },
      { sig: "cpu.out8(port, val) / out16(port, val) / out32(port, val)", doc: "Запись в порт ввода-вывода" },
      { sig: "cpu.read_cr0() / read_cr2() / read_cr3() / read_cr4() -> int", doc: "Чтение управляющих регистров x86-64" },
      { sig: "cpu.write_cr0(v) / write_cr3(v) / write_cr4(v)", doc: "Запись управляющих регистров x86-64" },
      { sig: "cpu.invlpg(addr: int)", doc: "Сброс записи TLB для виртуального адреса addr" },
      { sig: "cpu.rdmsr(msr: int) -> int / wrmsr(msr: int, val: int)", doc: "Чтение и запись модельно-специфичных регистров (MSR)" },
      { sig: "cpu.cpuid(leaf, sub) / cpuid_eax / ebx / ecx / edx -> int", doc: "Выполнение инструкции CPUID" },
      { sig: "cpu.lgdt(addr) / lidt(addr) / ltr(sel)", doc: "Загрузка регистров GDTR, IDTR и Task Register" },
      { sig: "cpu.iret() / eret() / swapgs() / sysretq() / rdtsc() -> int", doc: "Возврат из прерывания, переключение GS, счётчик тактов TSC" },
      { sig: "cpu.enter_userspace(rip, rsp, rflags, cs, ss)", doc: "Переход из Ring-0 в Ring-3 через iretq" },
      { sig: "cpu.atomic_load(addr) / atomic_store(addr, v) / atomic_add(addr, d) / atomic_cas(addr, exp, des)", doc: "Атомарные операции над 64-битными словами" },
      { sig: "cpu.syscall(num, a1?, a2?, a3?, a4?, a5?, a6?) -> int", doc: "Прямой системный вызов (x86-64 / ARM64)" },
      { sig: "ARM64: dsb() / dmb() / isb() / mfence() / wfi() / wfe() / sev()", doc: "Барьеры памяти и ожидание событий ARM64" },
      { sig: "ARM64 EL1: read/write_vbar_el1, ttbr0_el1, ttbr1_el1, sctlr_el1, tcr_el1, mair_el1, elr_el1, spsr_el1, read_esr_el1, read_far_el1, read/write_sp", doc: "Системные регистры уровня ядра AArch64" }
    ]
  },
  {
    name: "std.io",
    category: "baremetal",
    source: "std/io.upp + builtin",
    desc: "В bare-metal режиме предоставляет вывод в COM1 (порт 0x3F8) и текстовый видеобуфер VGA (0xB8000). В hosted-режиме builtin `io` предоставляет файловые потоки, блокировки и права доступа.",
    funcs: [
      { sig: "pub func serial_putc(c: int)", doc: "Отправляет один ASCII-байт в COM1 (0x3F8)" },
      { sig: "pub func serial_puts(strAddr: int)", doc: "Отправляет строку по адресу в COM1" },
      { sig: "pub func serial_put_int(n: int)", doc: "Выводит целое число в COM1" },
      { sig: "pub func vga_clear()", doc: "Очищает текстовый экран VGA (80x25)" },
      { sig: "pub func vga_putc(c: int)", doc: "Выводит символ в VGA буфер" },
      { sig: "pub func vga_puts(strAddr: int)", doc: "Выводит строку в VGA буфер" },
      { sig: "hosted io: open / read_file / write_file / append_file / read_lines / read_bytes / write_bytes / lock_file / unlock_file / chmod / permissions", doc: "Файловые операции в пользовательском режиме" }
    ]
  },
  {
    name: "std.idt",
    category: "baremetal",
    source: "std/idt.upp",
    structs: ["IDTGateDescriptor"],
    desc: "Формирование записей таблицы дескрипторов прерываний (IDT) x86-64 и загрузка указателя IDTR.",
    funcs: [
      { sig: "pub func make_descriptor(handlerAddr: int, selector: int, typeAttr: int) -> IDTGateDescriptor", doc: "Формирует 16-байтный шлюз прерывания" },
      { sig: "pub func write_entry(tableAddr: int, index: int, desc: IDTGateDescriptor)", doc: "Записывает дескриптор в таблицу по индексу" },
      { sig: "pub func write_gate(tableAddr: int, index: int, handlerAddr: int, selector: int, typeAttr: int)", doc: "Записывает шлюз прерывания напрямую по адресу (без копирования структуры)" },
      { sig: "pub func write_pointer(tableAddr: int, entries: int, idtrAddr: int)", doc: "Заполняет 10-байтную структуру IDTR (limit + base)" },
      { sig: "pub func load(idtrAddr: int)", doc: "Выполняет инструкцию lidt" },
      { sig: "pub func return_from_interrupt()", doc: "Выполняет инструкцию iret" }
    ]
  },
  {
    name: "std.pic",
    category: "baremetal",
    source: "std/pic.upp",
    desc: "Драйвер программируемого контроллера прерываний Intel 8259 PIC (ведущий и ведомый контроллеры).",
    funcs: [
      { sig: "pub func remap(offset1: int, offset2: int)", doc: "Переназначает аппаратные векторы IRQ (обычно 32 и 40, чтобы не пересекаться с исключениями CPU)" },
      { sig: "pub func send_eoi(irq: int)", doc: "Отправляет сигнал End-Of-Interrupt (0x20) для линии irq" },
      { sig: "pub func mask_irq(irq: int)", doc: "Маскирует (отключает) линию прерывания irq" },
      { sig: "pub func unmask_irq(irq: int)", doc: "Размаскирует (включает) линию прерывания irq" }
    ]
  },
  {
    name: "std.pit",
    category: "baremetal",
    source: "std/pit.upp",
    desc: "Инициализация системного программируемого интервального таймера 8253/8254 PIT (базовая частота 1 193 182 Гц).",
    funcs: [
      { sig: "pub func init(freqHz: int)", doc: "Программирует канал 0 PIT в режим генератора импульсов с частотой freqHz Гц" }
    ]
  },
  {
    name: "std.vga",
    category: "baremetal",
    source: "std/vga.upp",
    desc: "Драйвер текстового режима VGA 80x25 (линейный буфер по адресу 0xB8000 и CRTC-порты курсора 0x3D4/0x3D5).",
    funcs: [
      { sig: "pub func make_color(fg: int, bg: int) -> int", doc: "Собирает 8-битный атрибут цвета (foreground 0..15, background 0..15)" },
      { sig: "pub func set_cursor(row: int, col: int)", doc: "Перемещает аппаратный курсор в позицию (row, col)" },
      { sig: "pub func put_entry_at(c: int, colorAttr: int, row: int, col: int)", doc: "Записывает символ и цветовой атрибут в ячейку экрана" },
      { sig: "pub func clear_screen(colorAttr: int)", doc: "Очищает весь экран с заданным фоновым цветом" }
    ]
  },
  {
    name: "std.serial",
    category: "baremetal",
    source: "std/serial.upp",
    structs: ["SerialPort"],
    desc: "Драйвер последовательного порта UART (16550) для отладки ядра и обмена данными через COM1-COM4.",
    funcs: [
      { sig: "pub func open(port: int, baud: int) -> SerialPort", doc: "Инициализирует UART (например port=1016 / 0x3F8, baud=115200)" },
      { sig: "pub func write_byte(sp: SerialPort, b: int)", doc: "Ожидает готовности передатчика и отправляет байт b" },
      { sig: "pub func read_byte(sp: SerialPort) -> int", doc: "Ожидает прихода байта и читает его из порта" }
    ]
  },
  {
    name: "std.keyboard",
    category: "baremetal",
    source: "std/keyboard.upp",
    desc: "Работа с контроллером клавиатуры i8042 PS/2 (порты 0x60/0x64) и декодирование скан-кодов Set-1.",
    funcs: [
      { sig: "pub func has_key() -> bool", doc: "Проверяет бит готовности выходного буфера контроллера (порт 0x64)" },
      { sig: "pub func read_scancode() -> int", doc: "Читает скан-код из порта данных 0x60" },
      { sig: "pub func scancode_to_ascii(sc: int) -> int", doc: "Преобразует скан-код нажатия в ASCII-код (или 0)" }
    ]
  },
  {
    name: "std.pci",
    category: "baremetal",
    source: "std/pci.upp",
    desc: "Опрос конфигурационного пространства шины PCI Mechanism #1 через порты 0xCF8 и 0xCFC.",
    funcs: [
      { sig: "pub func read_config_u32(bus: int, slot: int, funcNum: int, offset: int) -> int", doc: "Читает 32-битный конфигурационный регистр PCI" },
      { sig: "pub func get_vendor_id(bus: int, slot: int, funcNum: int) -> int", doc: "Возвращает 16-битный Vendor ID (0xFFFF если устройства нет)" },
      { sig: "pub func get_device_id(bus: int, slot: int, funcNum: int) -> int", doc: "Возвращает 16-битный Device ID" }
    ]
  },
  {
    name: "std.bitmap",
    category: "baremetal",
    source: "std/bitmap.upp",
    desc: "Битовая карта для физических аллокаторов страниц (PMM) и учёта свободных блоков.",
    funcs: [
      { sig: "pub func test_bit(bitmapAddr: int, bitIndex: int) -> bool", doc: "Проверяет состояние бита bitIndex" },
      { sig: "pub func set_bit(bitmapAddr: int, bitIndex: int)", doc: "Устанавливает бит bitIndex в 1" },
      { sig: "pub func clear_bit(bitmapAddr: int, bitIndex: int)", doc: "Сбрасывает бит bitIndex в 0" },
      { sig: "pub func find_first_free(bitmapAddr: int, totalBits: int) -> int", doc: "Ищет индекс первого нулевого бита (или -1)" }
    ]
  },
  {
    name: "std.fat32",
    category: "baremetal",
    source: "std/fat32.upp",
    structs: ["BPB"],
    desc: "Разбор загрузочного сектора FAT32 (BIOS Parameter Block) и вычисление LBA-адресов кластеров.",
    funcs: [
      { sig: "pub func parse_bpb(sectorAddr: int) -> BPB", doc: "Разбирает 512-байтный сектор BPB в структуру" },
      { sig: "pub func cluster_to_lba(bpb: BPB, cluster: int) -> int", doc: "Вычисляет начальный LBA сектор для кластера cluster" }
    ]
  },
  {
    name: "std.iso9660",
    category: "baremetal",
    source: "std/iso9660.upp",
    structs: ["VolumeDescriptor"],
    desc: "Декодер заголовков образов ISO 9660 (CD-ROM) для загрузчиков ОС.",
    funcs: [
      { sig: "pub func parse_pvd(sectorAddr: int) -> VolumeDescriptor", doc: "Разбирает Primary Volume Descriptor (сектор 16)" }
    ]
  },
  {
    name: "std.elf_loader",
    category: "baremetal",
    source: "std/elf_loader.upp",
    structs: ["Elf64Header"],
    desc: "Чтение и проверка ELF64 заголовков исполняемых модулей в памяти ядра.",
    funcs: [
      { sig: "pub func parse_header(fileAddr: int) -> Elf64Header", doc: "Разбирает заголовок ELF64 (магическое число, тип, архитектура, entry point, phoff)" }
    ]
  },

  // ===================== 3. СТРОКИ, ТЕКСТ И ФОРМАТЫ =====================
  {
    name: "std.string",
    category: "text",
    source: "builtin + std/string.upp",
    desc: "Полный набор строковых операций компилятора (поиск, сплит, объединение, тримминг, регистр, преобразование из байтовых буферов) плюс C-уровневые функции работы с указателями из std/string.upp.",
    funcs: [
      { sig: "string.length(s: string) -> int", doc: "Длина строки в байтах" },
      { sig: "string.from_bytes(ptr: int, len: int) -> string", doc: "Копирует len байт по адресу ptr в новую строку (O(n), безопасно при null/0)" },
      { sig: "string.from_code_point(cp: int) -> string / code_point_at(s: string, i: int) -> int", doc: "Символ из кода Unicode и код по индексу" },
      { sig: "string.char_at(s: string, i: int) -> string / slice(s, a, b) / substring(s, start, len?)", doc: "Извлечение символа или подстроки" },
      { sig: "string.split(s: string, sep: string) -> list[string] / lines(s) / words(s) / runes(s)", doc: "Разбиение строки по разделителю, строкам, словам или рунам" },
      { sig: "string.join(parts: list[string], sep: string) -> string", doc: "Линейное объединение списка строк с разделителем sep" },
      { sig: "string.contains / starts_with / ends_with / index_of / last_index_of / count", doc: "Поиск и подсчёт вхождений подстрок" },
      { sig: "string.replace / replace_n / reverse / repeat / format", doc: "Замена подстрок, разворот, повтор, форматирование" },
      { sig: "string.upper / lower / title / capitalize", doc: "Смена регистра" },
      { sig: "string.trim / trim_left / trim_right / trim_prefix / trim_suffix / pad / pad_left / pad_right / center", doc: "Удаление пробелов/префиксов и выравнивание" },
      { sig: "string.is_empty / is_blank / is_alpha / is_alphanumeric / is_digit / is_numeric / is_lower / is_upper", doc: "Предикаты содержимого строки" },
      { sig: "std/string.upp: strlen(addr) / memcmp(s1, s2, n) / memcpy(dst, src, n) / memset(dst, val, n) / strcmp(s1, s2) / strcpy(dst, src)", doc: "Низкоуровневые операции по сырым адресам памяти" }
    ],
    example: `#include <std.string>

func main() -> int {
    raw := "  alpha, beta, gamma  "
    clean := string.trim(raw)
    parts := string.split(clean, ", ")
    println(string.upper(string.join(parts, " | ")))
    return 0
}`
  },
  {
    name: "std.ctype",
    category: "text",
    source: "std/ctype.upp",
    desc: "Классификация ASCII-символов по числовому коду и смена регистра.",
    funcs: [
      { sig: "pub func is_digit(c: int) -> bool", doc: "Является ли символ цифрой 0-9" },
      { sig: "pub func is_alpha(c: int) -> bool", doc: "Является ли латинской буквой A-Z / a-z" },
      { sig: "pub func is_alnum(c: int) -> bool", doc: "Буква или цифра" },
      { sig: "pub func is_space(c: int) -> bool", doc: "Пробельный символ (space, tab, \\r, \\n)" },
      { sig: "pub func is_upper(c: int) -> bool / is_lower(c: int) -> bool", doc: "Проверка регистра" },
      { sig: "pub func to_upper(c: int) -> int / to_lower(c: int) -> int", doc: "Преобразование регистра" }
    ]
  },
  {
    name: "std.fmt",
    category: "text",
    source: "std/fmt.upp",
    desc: "Запись 64-битных значений в шестнадцатеричном формате напрямую в буфер памяти (без аллокаций, подходит для ядра ОС).",
    funcs: [
      { sig: "pub func write_hex_digit(bufAddr: int, offset: int, d: int)", doc: "Записывает один hex-символ (0-15) по смещению offset" },
      { sig: "pub func format_hex64(bufAddr: int, offset: int, val: int)", doc: "Записывает 16 hex-символов числа val в буфер bufAddr + offset" }
    ]
  },
  {
    name: "std.unicodedata",
    category: "text",
    source: "std/unicodedata.upp",
    desc: "Базовые метаданные Unicode по коду символа (code point).",
    funcs: [
      { sig: "pub func category(cp: int) -> string", doc: "Общая категория Unicode (Lu, Ll, Nd, Zs и др.)" },
      { sig: "pub func digit(cp: int, default_val: int) -> int", doc: "Числовое значение десятичной цифры или default_val" },
      { sig: "pub func is_printable(cp: int) -> bool", doc: "Является ли символ печатным" },
      { sig: "pub func name(cp: int) -> string", doc: "Строковое имя символа" }
    ]
  },
  {
    name: "std.encoding",
    category: "text",
    source: "builtin",
    desc: "Кодирование, декодирование и автоопределение текстовых кодировок, включая UTF-16.",
    funcs: [
      { sig: "encoding.encode(text: string, codec: string) -> string", doc: "Кодирует строку в целевую кодировку" },
      { sig: "encoding.decode(data: string, codec: string) -> string", doc: "Декодирует строку из кодировки" },
      { sig: "encoding.detect(data: string) -> string", doc: "Определяет вероятную кодировку" },
      { sig: "encoding.to_utf16(s: string) -> list[int] / from_utf16(units: list[int]) -> string", doc: "Преобразование UTF-8 <-> UTF-16 code units" },
      { sig: "encoding.list_encodings() -> list[string]", doc: "Список поддерживаемых кодировок" }
    ]
  },
  {
    name: "std.regex",
    category: "text",
    source: "std/regex.upp",
    desc: "Регулярные выражения на чистом ULang++: проверка совпадения, поиск позиции, извлечение всех совпадений и замена.",
    funcs: [
      { sig: "pub func is_match(pattern: string, text: string) -> bool", doc: "Проверяет наличие совпадения pattern в text" },
      { sig: "pub func search(pattern: string, text: string) -> int", doc: "Индекс первого совпадения или -1" },
      { sig: "pub func findall(pattern: string, text: string) -> list[string]", doc: "Список всех непересекающихся совпадений" },
      { sig: "pub func sub(pattern: string, repl: string, text: string) -> string", doc: "Заменяет все совпадения pattern на repl" }
    ]
  },
  {
    name: "std.re",
    category: "text",
    source: "builtin",
    desc: "Встроенный модуль регулярных выражений компилятора (также доступен под псевдонимом std.regex в встроенных сигнатурах) с поддержкой групп захвата.",
    funcs: [
      { sig: "re.match(pattern: string, text: string) -> bool", doc: "Проверяет совпадение с паттерном" },
      { sig: "re.find(pattern: string, text: string) -> string | null", doc: "Первое совпадение или null" },
      { sig: "re.find_all(pattern: string, text: string, limit?: int) -> list[string]", doc: "Все совпадения" },
      { sig: "re.find_groups(pattern: string, text: string) -> list[string] | null", doc: "Группы захвата первого совпадения" },
      { sig: "re.find_all_groups(pattern: string, text: string, limit?: int) -> list[list[string]]", doc: "Группы захвата всех совпадений" },
      { sig: "re.replace(pattern: string, repl: string, text: string) -> string", doc: "Замена по регулярному выражению" },
      { sig: "re.split(pattern: string, text: string, limit?: int) -> list[string]", doc: "Разбиение строки по регулярному выражению" },
      { sig: "re.quote(s: string) -> string", doc: "Экранирование метасимволов регулярного выражения" }
    ]
  },
  {
    name: "std.json",
    category: "text",
    source: "std/json.upp + builtin",
    desc: "Сериализация и разбор JSON: экранирование строк, сборка JSON-объектов и массивов, извлечение полей, валидация и точечные JSON-запросы.",
    funcs: [
      { sig: "pub func escape_string(s: string) -> string", doc: "Экранирует спецсимволы строки для JSON" },
      { sig: "pub func dumps_string(s: string) -> string", doc: "Сериализует строку в кавычках" },
      { sig: "pub func dumps_int(n: int) -> string / dumps_bool(b: bool) -> string", doc: "Сериализация чисел и bool" },
      { sig: "pub func dumps_list(items: list[string]) -> string", doc: "Собирает JSON-массив из готовых элементов" },
      { sig: "pub func dumps_object(keys: list[string], raw_values: list[string]) -> string", doc: "Собирает JSON-объект из списков ключей и значений" },
      { sig: "pub func get_field(raw_json: string, key: string) -> string", doc: "Извлекает значение поля первого уровня по ключу" },
      { sig: "pub func validate(raw_json: string) -> bool", doc: "Проверяет синтаксическую корректность JSON" },
      { sig: "builtin: json.parse / json.encode / json.stringify / json.prettify / json.query", doc: "Высокоуровневые функции парсинга и query" }
    ]
  },
  {
    name: "std.csv",
    category: "text",
    source: "std/csv.upp",
    structs: ["Reader", "Writer"],
    desc: "RFC-совместимый парсер и генератор CSV (поддержка экранированных кавычек, итератор Reader, Writer и разбор заголовков в map).",
    funcs: [
      { sig: "pub func reader(data: string) -> Reader", doc: "Создаёт потоковый Reader по CSV-строке" },
      { sig: "pub func has_next(r: Reader) -> bool", doc: "Есть ли ещё непрочитанные строки" },
      { sig: "pub func read_row(r: Reader) -> list[string]", doc: "Читает следующую строку ячеек" },
      { sig: "pub func read_all(r: Reader) -> list[list[string]]", doc: "Читает все строки в матрицу" },
      { sig: "pub func new_writer() -> Writer", doc: "Создаёт буфер записи CSV" },
      { sig: "pub func writerow(w: Writer, row: list[string])", doc: "Добавляет строку ячеек с автоэкранированием" },
      { sig: "pub func dump(w: Writer) -> string", doc: "Возвращает итоговый CSV-текст" },
      { sig: "pub func parse(content: string) -> list[map[string, string]]", doc: "Разбирает CSV с первой строкой заголовков в список словарей" }
    ]
  },
  {
    name: "std.ini",
    category: "text",
    source: "std/ini.upp",
    structs: ["Section", "Config"],
    desc: "Парсинг, модификация и сериализация конфигурационных файлов INI с секциями.",
    funcs: [
      { sig: "pub func parse_config(content: string) -> Config", doc: "Разбирает INI-текст в изменяемый объект Config" },
      { sig: "pub func get(conf: Config, section: string, key: string) -> string", doc: "Читает значение ключа в секции" },
      { sig: "pub func has_key(conf: Config, section: string, key: string) -> bool", doc: "Проверяет наличие ключа" },
      { sig: "pub func set(conf: Config, section: string, key: string, value: string)", doc: "Устанавливает или обновляет ключ в секции" },
      { sig: "pub func dump(conf: Config) -> string", doc: "Сериализует Config обратно в INI-строку" },
      { sig: "pub func parse(content: string) -> map[string, map[string, string]]", doc: "Быстрый разбор в вложенный словарь" }
    ]
  },
  {
    name: "std.xml",
    category: "text",
    source: "std/xml.upp",
    structs: ["XMLElement", "XMLParseResult"],
    desc: "Древовидный XML-парсер с поддержкой атрибутов, вложенных тегов, поиска дочерних узлов и сериализации.",
    funcs: [
      { sig: "pub func parse(content: string) -> XMLElement", doc: "Парсит XML-строку и возвращает корневой элемент" },
      { sig: "pub func get_attr(elem: XMLElement, key: string) -> string", doc: "Возвращает значение атрибута key" },
      { sig: "pub func find_child(elem: XMLElement, tag_name: string) -> XMLElement", doc: "Находит первый дочерний элемент с тегом tag_name" },
      { sig: "pub func to_string(elem: XMLElement) -> string", doc: "Сериализует элемент и поддерево обратно в XML" }
    ]
  },
  {
    name: "std.html",
    category: "text",
    source: "std/html.upp",
    desc: "Экранирование и декодирование HTML-сущностей для защиты шаблонов и вывода.",
    funcs: [
      { sig: "pub func escape(s: string) -> string", doc: "Заменяет &, <, >, \", ' на HTML entities" },
      { sig: "pub func unescape(s: string) -> string", doc: "Восстанавливает символы из &lt;, &gt;, &amp;, &quot;, &#39;" }
    ]
  },
  {
    name: "std.marshal",
    category: "text",
    source: "std/marshal.upp",
    desc: "Бинарная сериализация 32- и 64-битных целых чисел в память.",
    funcs: [
      { sig: "pub func dump_int64(val: int, dstAddr: int)", doc: "Записывает 8-байтное целое по адресу dstAddr" },
      { sig: "pub func load_int64(srcAddr: int) -> int", doc: "Читает 8-байтное целое по адресу srcAddr" },
      { sig: "pub func dump_int32(val: int, dstAddr: int)", doc: "Записывает 4-байтное целое" },
      { sig: "pub func load_int32(srcAddr: int) -> int", doc: "Читает 4-байтное целое" }
    ]
  },
  {
    name: "std.base64",
    category: "text",
    source: "std/base64.upp",
    desc: "Кодирование и декодирование Base64 (RFC 4648) в стандартном и URL-safe форматах.",
    funcs: [
      { sig: "pub func encode(src: string) -> string", doc: "Кодирует строку в стандартный Base64" },
      { sig: "pub func encode_urlsafe(src: string) -> string", doc: "Кодирует с алфавитом '-' и '_' (безопасно для URL)" },
      { sig: "pub func decode(src: string) -> string", doc: "Декодирует стандартный Base64" },
      { sig: "pub func decode_urlsafe(src: string) -> string", doc: "Декодирует URL-safe Base64" }
    ]
  },
  {
    name: "std.bytes",
    category: "text",
    source: "std/bytes.upp",
    structs: ["ByteBuffer"],
    desc: "Растущий бинарный буфер с поддержкой записи в Little-Endian и Big-Endian, строк и экспорта в hex.",
    funcs: [
      { sig: "pub func new_buffer(initial_cap: int) -> ByteBuffer", doc: "Создаёт буфер с начальной ёмкостью" },
      { sig: "pub func free_buffer(b: ByteBuffer)", doc: "Освобождает внутреннюю память буфера" },
      { sig: "pub func push_byte(b: ByteBuffer, val: int)", doc: "Добавляет 1 байт" },
      { sig: "pub func push_str(b: ByteBuffer, s: string)", doc: "Добавляет все байты строки s" },
      { sig: "pub func push_u16_le / push_u32_le / push_u64_le(b: ByteBuffer, val: int)", doc: "Запись целых в формате Little-Endian" },
      { sig: "pub func push_u16_be / push_u32_be(b: ByteBuffer, val: int)", doc: "Запись целых в формате Big-Endian" },
      { sig: "pub func get_byte(b: ByteBuffer, idx: int) -> int", doc: "Читает байт по индексу" },
      { sig: "pub func clear_buffer(b: ByteBuffer)", doc: "Сбрасывает длину буфера в 0" },
      { sig: "pub func to_string(b: ByteBuffer) -> string / to_hex(b: ByteBuffer) -> string", doc: "Экспорт содержимого в строку или hex" }
    ]
  },
  {
    name: "std.endian",
    category: "text",
    source: "std/endian.upp",
    desc: "Перестановка порядка байтов для сетевых протоколов (Big-Endian) и x86/ARM64 (Little-Endian).",
    funcs: [
      { sig: "pub func bswap16(val: int) -> int", doc: "Меняет порядок 2 байтов" },
      { sig: "pub func bswap32(val: int) -> int", doc: "Меняет порядок 4 байтов" },
      { sig: "pub func htons(v: int) -> int / ntohs(v: int) -> int", doc: "16-битный порядок host <-> network" },
      { sig: "pub func htonl(v: int) -> int / ntohl(v: int) -> int", doc: "32-битный порядок host <-> network" }
    ]
  },

  // ===================== 4. КРИПТОГРАФИЯ И БЕЗОПАСНОСТЬ =====================
  {
    name: "std.crypto",
    category: "crypto",
    source: "std/crypto.upp",
    desc: "Полный криптографический стек на чистом ULang++: SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256, ChaCha20, AEAD-шифрование, CRC32/Adler32/FNV-1a, constant-time сравнение и системный CSPRNG.",
    notes: "Функции csprng_u64() и random_bytes() используют системный источник энтропии (BCryptGenRandom / /dev/urandom) и работают по принципу fail-closed: при недоступности CSPRNG выбрасывают исключение.",
    funcs: [
      { sig: "pub func sha256(msg: string) -> string", doc: "Вычисляет SHA-256 и возвращает 64-символьную hex-строку" },
      { sig: "pub func hmac_sha256(key: string, msg: string) -> string", doc: "Вычисляет HMAC-SHA256 в hex" },
      { sig: "pub func pbkdf2_hmac_sha256(password: string, salt: string, iterations: int, dkLen: int) -> string", doc: "KDF PBKDF2 на базе HMAC-SHA256" },
      { sig: "pub func chacha20_xor(key32: string, nonce12: string, counter: int, data: string) -> string", doc: "Потоковое шифрование/дешифрование ChaCha20 (RFC 8439)" },
      { sig: "pub func encrypt_aead(password_or_key: string, plaintext: string) -> string", doc: "Аутентифицированное шифрование в Base64-токен" },
      { sig: "pub func decrypt_aead(password_or_key: string, token_b64: string) -> string", doc: "Проверка тега и расшифрование AEAD-токена" },
      { sig: "pub func csprng_fill(dstAddr: int, length: int) -> bool", doc: "Заполняет буфер криптостойкими случайными байтами" },
      { sig: "pub func csprng_u64() -> int", doc: "Случайное 63-битное неотрицательное целое (throw при ошибке ОС)" },
      { sig: "pub func random_bytes(nbytes: int) -> string / random_string(length: int) -> string", doc: "Криптостойкие случайные байты и буквенно-цифровая строка" },
      { sig: "pub func constant_time_equal(a: string, b: string) -> bool / constant_time_eq(a, b)", doc: "Сравнение строк за постоянное время" },
      { sig: "pub func hex_encode(s: string) -> string / hex_decode(s: string) -> string", doc: "Кодирование/декодирование hex" },
      { sig: "pub func base64_encode(s: string) -> string / base64_decode(s: string) -> string", doc: "Кодирование/декодирование Base64" },
      { sig: "pub func crc32(dataAddr: int, length: int) -> int / crc32_str(s: string) -> int", doc: "Контрольная сумма CRC-32 (IEEE 802.3)" },
      { sig: "pub func adler32(dataAddr: int, length: int) -> int / fnv1a64(dataAddr: int, length: int) -> int", doc: "Контрольная сумма Adler-32 и 64-битный хеш FNV-1a" },
      { sig: "pub func rc4(keyAddr, keyLen, dataAddr, dataLen, outAddr)", doc: "Потоковый шифр RC4 над буферами памяти" },
      { sig: "pub func band32 / bor32 / bxor32 / bnot32 / bxor8 / rotl32 / rotr32", doc: "32-битные и 8-битные побитовые операции и циклические сдвиги" }
    ],
    example: `#include <std.crypto>

func main() -> int {
    h := crypto.sha256("ULang++")
    tok := crypto.encrypt_aead("secret-pass", "hello")
    println("SHA256: " + h)
    println("AEAD: " + crypto.decrypt_aead("secret-pass", tok))
    return 0
}`
  },
  {
    name: "std.hmac",
    category: "crypto",
    source: "std/hmac.upp",
    desc: "Вычисление и проверка кодов аутентичности сообщений HMAC-SHA256 с использованием constant-time сравнения.",
    funcs: [
      { sig: "pub func new_hmac_sha256(key: string, msg: string) -> string", doc: "Создаёт HMAC-SHA256 подпись в hex" },
      { sig: "pub func digest(key: string, msg: string) -> string", doc: "Псевдоним для вычисления hex-дайджеста" },
      { sig: "pub func verify(key: string, msg: string, expected_hex: string) -> bool", doc: "Безопасно проверяет соответствие подписи expected_hex" }
    ]
  },
  {
    name: "std.secrets",
    category: "crypto",
    source: "std/secrets.upp",
    desc: "Генерация криптографически стойких токенов, чисел в диапазоне без modulo bias и безопасное сравнение секретов.",
    funcs: [
      { sig: "pub func randbelow(upper: int) -> int", doc: "Случайное число в [0, upper) без смещения распределения" },
      { sig: "pub func token_bytes(nbytes: int) -> string", doc: "nbytes криптостойких случайных байт" },
      { sig: "pub func token_hex(nbytes: int) -> string", doc: "Hex-токен длиной 2 * nbytes символов" },
      { sig: "pub func token_urlsafe(nbytes: int) -> string", doc: "URL-safe Base64 токен" },
      { sig: "pub func compare_digest(a: string, b: string) -> bool", doc: "Constant-time сравнение двух секретов" },
      { sig: "pub func choice(seq: list[any]) -> any", doc: "Криптостойкий выбор элемента из списка" }
    ]
  },
  {
    name: "std.uuid",
    category: "crypto",
    source: "std/uuid.upp",
    structs: ["UUID"],
    desc: "Генерация случайных идентификаторов UUID версии 4 (RFC 4122) на базе системного CSPRNG.",
    funcs: [
      { sig: "pub func v4() -> UUID", doc: "Генерирует структуру UUID v4" },
      { sig: "pub func to_string(u: UUID) -> string", doc: "Форматирует UUID в вид xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx" },
      { sig: "pub func v4_string() -> string", doc: "Генерирует UUID v4 и сразу возвращает строку" }
    ]
  },

  // ===================== 5. СЕТЬ И ВЕБ =====================
  {
    name: "std.net",
    category: "network",
    source: "std/net.upp",
    structs: ["Socket", "IPv4Address"],
    desc: "Кроссплатформенный стек TCP/UDP сокетов (WinSock2 ws2_32.dll на Windows, POSIX sockets на Linux): DNS-резолв, bind/listen/accept/connect, тайм-ауты, потоковый и дейтаграммный обмен.",
    funcs: [
      { sig: "pub func ip(a: int, b: int, c: int, d: int) -> IPv4Address / ip_to_string(addr) -> string", doc: "Конструктор и форматирование IPv4-адреса" },
      { sig: "pub func resolve_host(hostname: string) -> string", doc: "DNS-разрешение имени хоста в IPv4-строку" },
      { sig: "pub func tcp_socket() -> Socket / udp_socket() -> Socket", doc: "Создание TCP или UDP сокета" },
      { sig: "pub func is_valid(sock: Socket) -> bool / last_error() -> int", doc: "Проверка дескриптора и код последней ошибки" },
      { sig: "pub func set_reuse_addr(sock: Socket, enable: bool) -> bool", doc: "Включает/отключает опцию SO_REUSEADDR" },
      { sig: "pub func set_timeout(sock: Socket, ms: int) -> bool", doc: "Устанавливает тайм-аут чтения/записи в мс" },
      { sig: "pub func bind(sock: Socket, port: int) -> bool / bind_addr(sock, host, port)", doc: "Привязка к порту / адресу" },
      { sig: "pub func local_port(sock: Socket) -> int", doc: "Возвращает фактически назначенный локальный порт" },
      { sig: "pub func listen(sock: Socket, backlog: int) -> bool / accept(sock: Socket) -> Socket", doc: "Перевод в режим ожидания и приём соединения" },
      { sig: "pub func connect(sock: Socket, remote_host: string, port: int) -> bool", doc: "Подключение к удалённому узлу" },
      { sig: "pub func send(sock, bufAddr, len) -> int / send_str(sock, data: string) -> int", doc: "Отправка байтов и строк" },
      { sig: "pub func recv(sock, bufAddr, maxLen) -> int / recv_str(sock, maxLen) -> string / recv_all(sock, maxTotal) -> string", doc: "Чтение из сокета (recv_all собирает чанки через string.join)" },
      { sig: "pub func sendto_str(sock, data, host, port) -> int / recvfrom_str(sock, maxLen) -> string", doc: "UDP обмен дейтаграммами" },
      { sig: "pub func close(sock: Socket) -> bool", doc: "Закрывает сокет" }
    ]
  },
  {
    name: "std.socket",
    category: "network",
    source: "std/socket.upp",
    structs: ["Socket"],
    desc: "Лаконичная обёртка сокетов в стиле Python socket.",
    funcs: [
      { sig: "pub func socket(family: int, sock_type: int) -> Socket", doc: "Создаёт сокет (AF_INET=2, SOCK_STREAM=1 / SOCK_DGRAM=2)" },
      { sig: "pub func resolve(host: string) -> string", doc: "DNS-разрешение адреса" },
      { sig: "pub func bind_port(sock: Socket, host: string, port: int) -> bool", doc: "Привязка к адресу и порту" },
      { sig: "pub func listen(sock: Socket, backlog: int) -> bool / accept(sock) -> Socket", doc: "Серверное ожидание и приём" },
      { sig: "pub func connect(sock: Socket, host: string, port: int) -> bool", doc: "Клиентское подключение" },
      { sig: "pub func send_text(sock: Socket, data: string) -> int / recv_text(sock, maxLen) -> string", doc: "Текстовый обмен" },
      { sig: "pub func close(sock: Socket) -> bool / last_error() -> int", doc: "Закрытие и код ошибки" }
    ]
  },
  {
    name: "std.http",
    category: "network",
    source: "std/http.upp",
    structs: ["HttpResponse", "HttpRequest"],
    desc: "HTTP/HTTPS-клиент и парсер/конструктор HTTP-сообщений. На Windows использует WinHTTP с проверкой сертификатов; на Linux — OpenSSL с обязательной верификацией цепочки (SSL_CTX_set_verify) и имени хоста (SSL_set1_host).",
    funcs: [
      { sig: "pub func request_with_timeout(method, url, headers, body, timeoutMs) -> HttpResponse", doc: "Выполняет HTTP/HTTPS запрос с заданным тайм-аутом" },
      { sig: "pub func request(method: string, url: string, headers: string, body: string) -> HttpResponse", doc: "Выполняет HTTP/HTTPS запрос со стандартным тайм-аутом" },
      { sig: "pub func get(url: string) -> HttpResponse", doc: "HTTP/HTTPS GET запрос" },
      { sig: "pub func post(url: string, body: string, content_type: string) -> HttpResponse", doc: "HTTP/HTTPS POST запрос" },
      { sig: "pub func put(url: string, body: string, content_type: string) -> HttpResponse", doc: "HTTP/HTTPS PUT запрос" },
      { sig: "pub func delete_req(url: string) -> HttpResponse", doc: "HTTP/HTTPS DELETE запрос" },
      { sig: "pub func parse_request(raw: string) -> HttpRequest", doc: "Разбирает сырой HTTP-запрос (метод, путь, заголовки, тело)" },
      { sig: "pub func build_response(status: int, reason: string, content_type: string, body: string) -> string", doc: "Собирает сырой HTTP/1.1 ответ с Content-Length" }
    ]
  },
  {
    name: "std.ssl",
    category: "network",
    source: "std/ssl.upp",
    structs: ["SSLContext"],
    desc: "TLS-транспорт поверх OpenSSL (libssl.so / libssl-3-x64.dll) с принудительным fail-closed при недоступности OpenSSL и верификацией сертификатов пира.",
    funcs: [
      { sig: "pub func create_default_context() -> SSLContext", doc: "Создаёт TLS-контекст с включённой проверкой сертификатов" },
      { sig: "pub func wrap_socket(ctx: SSLContext, sockFd: int) -> int", doc: "Выполняет TLS handshake на сокете sockFd (возвращает sslHandle или -1)" },
      { sig: "pub func tls_write(sslHandle: int, data: string) -> int", doc: "Шифрует и отправляет данные в TLS-канал" },
      { sig: "pub func tls_read(sslHandle: int, maxBytes: int) -> string", doc: "Читает и расшифровывает до maxBytes байт" },
      { sig: "pub func tls_close(sslHandle: int)", doc: "Корректно завершает TLS-сессию (SSL_shutdown + SSL_free)" },
      { sig: "pub func https_get(url: string) -> string / https_post(url, body, content_type) -> string", doc: "Упрощённые HTTPS запросы" },
      { sig: "pub func system_cert_count(store_name: string) -> int", doc: "Количество доверенных корневых сертификатов в хранилище" }
    ]
  },
  {
    name: "std.urllib2",
    category: "network",
    source: "std/urllib2.upp + builtin",
    structs: ["URLParts"],
    desc: "Кодирование и разбор URL (percent-encoding, схема, хост, порт, путь, query), а также встроенные методы HTTP и WebSocket.",
    funcs: [
      { sig: "pub func quote(s: string) -> string / unquote(s: string) -> string", doc: "URL-кодирование и декодирование строки" },
      { sig: "pub func parse_url(url: string) -> URLParts", doc: "Разбивает URL на scheme, host, port, path, query" },
      { sig: "builtin: get / post / put / delete / head / patch / options / urlopen / urlretrieve / join / split / parse_qs / urlencode", doc: "Клиентские HTTP-функции и разбор query-строк" },
      { sig: "builtin WebSocket: websocket_connect / websocket_send / websocket_receive / websocket_ping / websocket_pong / websocket_close", doc: "WebSocket клиент" }
    ]
  },
  {
    name: "std.email",
    category: "network",
    source: "std/email.upp",
    structs: ["EmailMessage"],
    desc: "Формирование, разбор и отправка электронных писем по SMTP поверх std.net.",
    funcs: [
      { sig: "pub func new_message(from_a: string, to_a: string, subj: string, b: string) -> EmailMessage", doc: "Создаёт письмо с заголовками From, To, Subject и телом" },
      { sig: "pub func as_string(msg: EmailMessage) -> string", doc: "Сериализует письмо в RFC 5322 формат" },
      { sig: "pub func parse_message(raw: string) -> EmailMessage", doc: "Разбирает сырой текст письма" },
      { sig: "pub func send_smtp(host: string, port: int, msg: EmailMessage) -> bool", doc: "Отправляет письмо на SMTP-сервер" }
    ]
  },
  {
    name: "std.netrc",
    category: "network",
    source: "std/netrc.upp",
    structs: ["NetrcEntry"],
    desc: "Парсер файлов аутентификации ~/.netrc.",
    funcs: [
      { sig: "pub func parse(content: string) -> list[NetrcEntry]", doc: "Извлекает записи machine / login / password" }
    ]
  },
  {
    name: "std.ethernet",
    category: "network",
    source: "std/ethernet.upp",
    structs: ["EthernetHeader"],
    desc: "Разбор заголовков кадров канального уровня Ethernet II и форматирование MAC-адресов.",
    funcs: [
      { sig: "pub func ethertype_ipv4() -> int / ethertype_arp() -> int / ethertype_ipv6() -> int", doc: "Константы EtherType (0x0800, 0x0806, 0x86DD)" },
      { sig: "pub func parse_header(packet: list[int]) -> EthernetHeader", doc: "Извлекает dst MAC, src MAC и EtherType из первых 14 байт" },
      { sig: "pub func format_mac(mac: list[int]) -> string", doc: "Форматирует 6 байт MAC в строку aa:bb:cc:dd:ee:ff" }
    ]
  },
  {
    name: "std.arp",
    category: "network",
    source: "std/arp.upp",
    structs: ["ArpPacket"],
    desc: "Константы операций и разбор пакетов Address Resolution Protocol (ARP).",
    funcs: [
      { sig: "pub func arp_request() -> int / arp_reply() -> int", doc: "Коды операций ARP Request (1) и Reply (2)" },
      { sig: "pub func parse(packet: list[int], offset: int) -> ArpPacket", doc: "Разбирает ARP-пакет со смещения offset" }
    ]
  },
  {
    name: "std.icmp",
    category: "network",
    source: "std/icmp.upp",
    structs: ["IcmpHeader"],
    desc: "Константы типов и разбор заголовков протокола ICMP (ping echo request/reply).",
    funcs: [
      { sig: "pub func echo_reply() -> int / echo_request() -> int", doc: "Типы сообщений ICMP Echo Reply (0) и Echo Request (8)" },
      { sig: "pub func parse(packet: list[int], offset: int) -> IcmpHeader", doc: "Разбирает 8-байтный заголовок ICMP" }
    ]
  },

  // ===================== 6. ФАЙЛЫ И АРХИВЫ =====================
  {
    name: "std.fs",
    category: "files",
    source: "std/fs.upp",
    desc: "Основной кроссплатформенный модуль файловой системы (Win32 / POSIX): манипуляция путями, проверка существования/размера, создание/удаление каталогов, чтение/запись текста, построчное чтение и ввод со стандартного потока.",
    funcs: [
      { sig: "pub func path_sep() -> string / join_path(a: string, b: string) -> string / parent_dir(p: string) -> string / abspath(p: string) -> string", doc: "Операции над путями ФС" },
      { sig: "pub func exists(path: string) -> bool / is_dir(path: string) -> bool / is_file(path: string) -> bool", doc: "Проверки типа и наличия объекта" },
      { sig: "pub func file_size(path: string) -> int", doc: "Размер файла в байтах" },
      { sig: "pub func list_dir(dir_path: string) -> list[string] / walk(root_dir: string) -> list[string]", doc: "Список элементов и рекурсивный обход" },
      { sig: "pub func mkdir(dir_path: string) -> bool / mkdir_p(dir_path: string) -> bool", doc: "Создание одного каталога или всей цепочки" },
      { sig: "pub func remove_file(path) -> bool / remove_dir(path) -> bool / remove_all(path) -> bool", doc: "Удаление файлов и каталогов" },
      { sig: "pub func copy_file(src: string, dst: string) -> bool / move_file(src: string, dst: string) -> bool", doc: "Копирование и перемещение файлов" },
      { sig: "pub func read_text(path: string) -> string / write_text(path, content) -> bool / append_text(path, content) -> bool", doc: "Текстовое чтение, перезапись и дозапись" },
      { sig: "pub func read_lines(path: string) -> list[string] / write_lines(path, lines) -> bool", doc: "Построчный обмен" },
      { sig: "pub func read_stdin_line() -> string", doc: "Чтение одной строки со стандартного ввода" }
    ]
  },
  {
    name: "std.files",
    category: "files",
    source: "std/files.upp",
    desc: "Упрощённый фасад над std.fs для лаконичной работы с файлами и каталогами.",
    funcs: [
      { sig: "pub func exists / is_file / is_dir / size(path: string)", doc: "Метаданные пути" },
      { sig: "pub func read_text / write_text / append_text / read_lines / write_lines", doc: "Чтение и запись содержимого" },
      { sig: "pub func list_dir / walk / copy / move / remove", doc: "Операции над файлами и деревом" }
    ]
  },
  {
    name: "std.tempfile",
    category: "files",
    source: "std/tempfile.upp",
    desc: "Работа с системным каталогом временных файлов и генерация уникальных временных имён.",
    funcs: [
      { sig: "pub func gettempdir() -> string", doc: "Возвращает путь к временной папке ОС (TMP/TEMP или /tmp)" },
      { sig: "pub func mktemp(suffix: string) -> string", doc: "Генерирует уникальное имя временного файла с суффиксом suffix" },
      { sig: "pub func named_temp_file(suffix: string) -> string", doc: "Создаёт пустой временный файл и возвращает путь к нему" },
      { sig: "pub func mkdtemp(prefix: string) -> string", doc: "Создаёт уникальную временную директорию" }
    ]
  },
  {
    name: "std.glob",
    category: "files",
    source: "std/glob.upp",
    desc: "Сопоставление имён файлов и путей с шаблонами (*, ?, классы символов).",
    funcs: [
      { sig: "pub func has_magic(path: string) -> bool", doc: "Содержит ли строка спецсимволы glob" },
      { sig: "pub func match_pattern(pattern: string, text: string) -> bool", doc: "Проверяет соответствие строки text шаблону pattern" },
      { sig: "pub func filter(paths: list[string], pattern: string) -> list[string]", doc: "Фильтрует список путей по шаблону" }
    ]
  },
  {
    name: "std.grep",
    category: "files",
    source: "std/grep.upp",
    desc: "Поиск текстовых и регулярных совпадений в строках и списках строк.",
    funcs: [
      { sig: "pub func find_match(pattern: string, text: string) -> bool", doc: "Проверяет совпадение pattern в text" },
      { sig: "pub func filter_lines(lines: list[string], pattern: string) -> list[string]", doc: "Возвращает только строки, содержащие pattern" },
      { sig: "pub func count_matches(lines: list[string], pattern: string) -> int", doc: "Подсчитывает количество подходящих строк" }
    ]
  },
  {
    name: "std.zlib",
    category: "files",
    source: "std/zlib.upp",
    desc: "Сжатие и распаковка DEFLATE / zlib (RFC 1950/1951) на чистом ULang++ для сырых буферов и строк.",
    funcs: [
      { sig: "pub func deflate_compress(srcAddr: int, length: int, dstAddr: int) -> int", doc: "Сжимает сырой поток DEFLATE без zlib-обёртки" },
      { sig: "pub func deflate_decompress(srcAddr: int, srcLen: int, dstAddr: int, dstMax: int) -> int", doc: "Распаковывает поток DEFLATE" },
      { sig: "pub func compress(srcAddr: int, length: int, dstAddr: int) -> int", doc: "Сжатие в формат zlib с заголовком и Adler-32" },
      { sig: "pub func decompress(srcAddr: int, length: int, dstAddr: int) -> int", doc: "Распаковка zlib буфера" },
      { sig: "pub func compress_str(data: string) -> string", doc: "Сжимает строку и возвращает бинарную строку zlib" },
      { sig: "pub func decompress_str(zdata: string, max_out: int) -> string", doc: "Распаковывает zlib строку в буфер до max_out байт" }
    ]
  },
  {
    name: "std.gzip",
    category: "files",
    source: "std/gzip.upp",
    desc: "Сжатие и распаковка GZIP (RFC 1952) с проверкой CRC-32 и длины.",
    funcs: [
      { sig: "pub func compress(srcAddr: int, length: int, dstAddr: int) -> int", doc: "Сжатие буфера в формат GZIP" },
      { sig: "pub func decompress(srcAddr: int, length: int, dstAddr: int) -> int", doc: "Распаковка GZIP буфера" },
      { sig: "pub func compress_str(data: string) -> string", doc: "Сжимает строку в GZIP" },
      { sig: "pub func decompress_str(gz: string, max_out: int) -> string", doc: "Распаковывает GZIP строку" }
    ]
  },
  {
    name: "std.zipfile",
    category: "files",
    source: "std/zipfile.upp",
    structs: ["ZipEntry", "ZipArchive"],
    desc: "Создание, чтение и распаковка ZIP-архивов (поддержка stored и deflate записей).",
    funcs: [
      { sig: "pub func open(path: string) -> ZipArchive", doc: "Открывает существующий ZIP-файл и читает Central Directory" },
      { sig: "pub func write_entries(path: string, entries: list[ZipEntry]) -> bool", doc: "Создаёт ZIP-архив из списка записей" },
      { sig: "pub func add_file(path: string, entry_name: string, content: string) -> bool", doc: "Добавляет файл с содержимым content в архив" },
      { sig: "pub func extract_all(zip: ZipArchive, targetDir: string) -> bool", doc: "Распаковывает все записи архива в каталог targetDir" }
    ]
  },
  {
    name: "std.tarfile",
    category: "files",
    source: "std/tarfile.upp",
    structs: ["TarEntry", "TarArchive"],
    desc: "Чтение, создание и распаковка USTAR TAR-архивов с вычислением контрольной суммы заголовков.",
    funcs: [
      { sig: "pub func parse_bytes(raw: string) -> list[TarEntry]", doc: "Разбирает TAR-архив из строки байтов" },
      { sig: "pub func open(path: string) -> TarArchive", doc: "Открывает TAR-файл с диска" },
      { sig: "pub func add_file(tar_path: string, entry_name: string, content: string) -> bool", doc: "Записывает/добавляет файл в TAR" },
      { sig: "pub func extract_all(path: string, outDir: string) -> bool", doc: "Распаковывает TAR в каталог outDir" }
    ]
  },
  {
    name: "std.bz2",
    category: "files",
    source: "std/bz2.upp",
    desc: "Интерфейс сжатия/распаковки BZip2.",
    funcs: [
      { sig: "pub func compress(data: string) -> string", doc: "Сжимает строку в поток BZip2" },
      { sig: "pub func decompress(data: string) -> string", doc: "Распаковывает поток BZip2" }
    ]
  },
  {
    name: "std.lzma",
    category: "files",
    source: "std/lzma.upp",
    desc: "Интерфейс сжатия/распаковки LZMA.",
    funcs: [
      { sig: "pub func compress(data: string) -> string", doc: "Сжимает строку в формат LZMA" },
      { sig: "pub func decompress(data: string) -> string", doc: "Распаковывает поток LZMA" }
    ]
  },
  {
    name: "std.zstd",
    category: "files",
    source: "std/zstd.upp",
    desc: "Интерфейс сжатия/распаковки Zstandard (Zstd).",
    funcs: [
      { sig: "pub func compress(data: string) -> string", doc: "Сжимает строку в Zstd-фрейм" },
      { sig: "pub func decompress(data: string) -> string", doc: "Распаковывает Zstd-фрейм" }
    ]
  },
  {
    name: "std.archive",
    category: "files",
    source: "builtin",
    desc: "Высокоуровневый встроенный модуль для упаковки, листинга и распаковки ZIP и TAR.GZ архивов целыми каталогами.",
    funcs: [
      { sig: "archive.zip_create(src_dir: string, out_zip: string) -> bool", doc: "Упаковать директорию в ZIP" },
      { sig: "archive.zip_extract(zip_path: string, dst_dir: string) -> bool", doc: "Распаковать ZIP в директорию" },
      { sig: "archive.tar_create(src_dir: string, out_tar: string) -> bool", doc: "Упаковать директорию в TAR" },
      { sig: "archive.tar_extract(tar_path: string, dst_dir: string) -> bool", doc: "Распаковать TAR в директорию" },
      { sig: "archive.list(archive_path: string) -> list[map[string, json]]", doc: "Список записей (name, size) в архиве" }
    ]
  },

  // ===================== 7. МНОГОПОТОЧНОСТЬ И ASYNC =====================
  {
    name: "std.threading",
    category: "async",
    source: "std/threading.upp",
    structs: ["Thread", "Lock", "Event"],
    desc: "Нативные потоки операционной системы (Win32 CreateThread / POSIX pthread) с передачей аргумента через указатель на функцию, мьютексы (Lock) и события (Event).",
    funcs: [
      { sig: "pub func current_thread_id() -> int / yield_thread()", doc: "ID текущего потока ОС и уступка кванта времени" },
      { sig: "pub func spawn(entry_fn: any, arg: int) -> Thread", doc: "Запускает функцию entry_fn(arg) в новом нативном потоке ОС" },
      { sig: "pub func new_thread(id: int) -> Thread", doc: "Оборачивает существующий дескриптор потока" },
      { sig: "pub func join_thread(t: Thread) -> int", doc: "Ожидает завершения потока t и возвращает его целочисленный результат" },
      { sig: "pub func is_finished(t: Thread) -> bool", doc: "Неблокирующая проверка завершения потока" },
      { sig: "pub func new_lock() -> Lock / destroy_lock(l: Lock)", doc: "Создание и удаление мьютекса" },
      { sig: "pub func acquire_lock(l: Lock) / try_acquire(l: Lock) -> bool / release_lock(l: Lock)", doc: "Захват и освобождение блокировки" },
      { sig: "pub func new_event(manual_reset: bool, initial_state: bool) -> Event / close_event(ev: Event)", doc: "Создание и закрытие события синхронизации" },
      { sig: "pub func set_event(ev: Event) -> bool / reset_event(ev: Event) -> bool / wait_event(ev, timeout_ms) -> bool", doc: "Управление состоянием и ожидание события" }
    ]
  },
  {
    name: "std.asyncio",
    category: "async",
    source: "std/asyncio.upp",
    structs: ["Task", "EventLoop", "AsyncChannel", "AsyncMutex"],
    desc: "Нативные асинхронные задачи (Future[int]) с кооперативным планировщиком в рантайме линкера, буферизованные каналы (AsyncChannel), AsyncMutex и EventLoop.",
    funcs: [
      { sig: "pub func spawn(entry_fn: any, arg: int) -> Future[int]", doc: "Планирует задачу в нативном async-рантайме и возвращает Future[int]" },
      { sig: "pub func await_task(t: any) -> int", doc: "Ожидает завершения задачи и возвращает её результат" },
      { sig: "pub func wait_all()", doc: "Ожидает завершения всех активных задач" },
      { sig: "pub func gather(tasks: list[any]) -> list[any]", doc: "Ожидает список задач и собирает их результаты" },
      { sig: "pub func is_done(t: any) -> bool / cancel(t: any) -> bool / current_task_id() -> int", doc: "Статус, отмена и ID текущей задачи" },
      { sig: "pub func yield_now() / sleep_ms(ms: int) / sleep(ms: int)", doc: "Передача управления планировщику и асинхронная пауза" },
      { sig: "pub func to_thread(entry_fn: any, arg: int) -> int", doc: "Выполнение блокирующей функции в отдельном потоке с ожиданием" },
      { sig: "pub func new_channel(cap: int) -> AsyncChannel / close_channel(ch)", doc: "Создание/закрытие FIFO-канала ёмкостью cap" },
      { sig: "pub func send(ch, val: int) -> bool / recv(ch) -> int / try_recv(ch) -> int", doc: "Отправка и приём значений через канал" },
      { sig: "pub func new_mutex() -> AsyncMutex / lock(m) / unlock(m)", doc: "Асинхронный мьютекс" },
      { sig: "pub func new_event_loop() / create_task / spawn_async / complete_task / run_until_complete", doc: "Управление циклом событий Task/EventLoop" }
    ]
  },
  {
    name: "std.multiprocessing",
    category: "async",
    source: "std/multiprocessing.upp",
    structs: ["Process", "ProcessResult"],
    desc: "Запуск дочерних процессов, захват stdout команд, проверка статуса, ожидание и завершение процессов.",
    funcs: [
      { sig: "pub func cpu_count() -> int", doc: "Число доступных ядер процессора" },
      { sig: "pub func exec_capture(cmd: string) -> ProcessResult", doc: "Запускает команду cmd и возвращает exit_code и stdout" },
      { sig: "pub func spawn_process(cmd: string) -> Process / new_process(pid: int) -> Process", doc: "Создаёт процесс" },
      { sig: "pub func start(p: Process) -> int / is_alive(p) -> bool / join_process(p) -> int / terminate(p) -> bool", doc: "Управление жизненным циклом процесса" }
    ]
  },
  {
    name: "std.sched",
    category: "async",
    source: "std/sched.upp",
    structs: ["ScheduledEvent", "Scheduler"],
    desc: "Планировщик отложенных событий с приоритетами.",
    funcs: [
      { sig: "pub func new_scheduler() -> Scheduler", doc: "Создаёт планировщик" },
      { sig: "pub func enter(delay: int, priority: int, id: int) -> ScheduledEvent", doc: "Создаёт объект события" },
      { sig: "pub func schedule(s: Scheduler, delay: int, priority: int, id: int) -> ScheduledEvent", doc: "Добавляет событие в очередь планировщика" },
      { sig: "pub func cancel(event: ScheduledEvent) -> bool", doc: "Отменяет событие" },
      { sig: "pub func next_event(s: Scheduler) -> int / pending_count(s: Scheduler) -> int", doc: "Извлечение ближайшего события и число ожидающих" }
    ]
  },

  // ===================== 8. БАЗЫ ДАННЫХ И СТРУКТУРЫ =====================
  {
    name: "std.sqlite3",
    category: "data",
    source: "std/sqlite3.upp",
    structs: ["Connection", "Cursor"],
    desc: "Нативный драйвер SQLite3 через динамическую загрузку sqlite3.dll / libsqlite3.so: открытие БД, выполнение SQL-запросов, курсоры, выборка строк, last_insert_rowid и транзакции.",
    funcs: [
      { sig: "pub func open_db(filename: string) -> Connection", doc: "Открывает файл БД или ':memory:'" },
      { sig: "pub func close_db(conn: Connection)", doc: "Закрывает соединение с БД" },
      { sig: "pub func exec_sql(conn: Connection, sql: string) -> bool", doc: "Выполняет SQL-инструкцию без возврата строк" },
      { sig: "pub func query_rows(conn: Connection, sql: string) -> list[list[string]]", doc: "Выполняет SELECT и возвращает матрицу строковых значений" },
      { sig: "pub func cursor(conn: Connection) -> Cursor / execute(cur, sql) -> Cursor", doc: "Курсорный интерфейс DB-API" },
      { sig: "pub func fetchall(cur: Cursor) -> list[list[string]] / fetchone(cur: Cursor) -> list[string]", doc: "Получение всех строк или одной строки из курсора" },
      { sig: "pub func last_insert_rowid(conn: Connection) -> int / changes(conn: Connection) -> int", doc: "ID последней вставленной строки и число изменённых записей" },
      { sig: "pub func commit(conn: Connection) -> bool / last_error() -> string", doc: "Фиксация транзакции и текст последней ошибки" }
    ]
  },
  {
    name: "std.db",
    category: "data",
    source: "builtin",
    desc: "Встроенная унифицированная БД-обёртка для SQLite и PostgreSQL с параметризованными запросами и транзакциями.",
    funcs: [
      { sig: "db.sqlite(path?: string) -> json", doc: "Открывает SQLite соединение (по умолчанию :memory:)" },
      { sig: "db.postgres(dsn: string) -> json / db.open(driver: string, dsn: string) -> json", doc: "Открытие соединения с БД" }
    ]
  },
  {
    name: "std.heap",
    category: "data",
    source: "std/heap.upp",
    structs: ["Heap"],
    desc: "Двоичная минимальная куча (min-heap) фиксированной ёмкости для приоритетных очередей и графовых алгоритмов.",
    funcs: [
      { sig: "pub func new_heap(capacity: int) -> Heap", doc: "Создаёт кучу вместимостью capacity" },
      { sig: "pub func parent(i: int) / left_child(i: int) / right_child(i: int) -> int", doc: "Индексы предка и потомков в массиве кучи" },
      { sig: "pub func is_empty(h: Heap) -> bool / peek(h: Heap) -> int", doc: "Проверка пустоты и просмотр минимального элемента" },
      { sig: "pub func push_val(h: Heap, val: int) -> bool / pop_val(h: Heap) -> int", doc: "Вставка и извлечение минимума за O(log n)" }
    ]
  },
  {
    name: "std.queue",
    category: "data",
    source: "std/queue.upp",
    structs: ["Queue"],
    desc: "FIFO-очередь произвольных значений.",
    funcs: [
      { sig: "pub func new_queue() -> Queue", doc: "Создаёт пустую очередь" },
      { sig: "pub func push_item(q: Queue, item: any)", doc: "Добавляет элемент в хвост" },
      { sig: "pub func pop_item(q: Queue) -> any", doc: "Извлекает элемент из головы" },
      { sig: "pub func peek(q: Queue) -> any", doc: "Возвращает голову без удаления" },
      { sig: "pub func is_empty(q: Queue) -> bool / length(q: Queue) -> int", doc: "Проверка пустоты и размер" }
    ]
  },
  {
    name: "std.rbtree",
    category: "data",
    source: "std/rbtree.upp",
    structs: ["RBNode", "RBTree"],
    desc: "Сбалансированное красно-чёрное дерево поиска (ключ int -> значение int) с гарантированным O(log n) поиском и вставкой.",
    funcs: [
      { sig: "pub func new_tree() -> RBTree / make_node(key: int, val: int) -> RBNode", doc: "Создание дерева и узла" },
      { sig: "pub func insert(t: RBTree, key: int, val: int)", doc: "Вставка или обновление пары (key, val) с балансировкой" },
      { sig: "pub func contains(t: RBTree, key: int) -> bool", doc: "Проверка наличия ключа" },
      { sig: "pub func find(t: RBTree, key: int, default_val: int) -> int", doc: "Поиск значения по ключу или default_val" },
      { sig: "pub func size(t: RBTree) -> int", doc: "Количество узлов в дереве" }
    ]
  },
  {
    name: "std.ringbuf",
    category: "data",
    source: "std/ringbuf.upp",
    structs: ["RingBuffer"],
    desc: "Кольцевой буфер фиксированной ёмкости без переаллокаций.",
    funcs: [
      { sig: "pub func new_ringbuf(capacity: int) -> RingBuffer", doc: "Создаёт буфер на capacity элементов" },
      { sig: "pub func is_full(rb: RingBuffer) -> bool / is_empty(rb: RingBuffer) -> bool", doc: "Проверка заполненности" },
      { sig: "pub func push_head(rb: RingBuffer) -> int / pop_tail(rb: RingBuffer) -> int", doc: "Сдвиг головы и хвоста кольцевого индекса" }
    ]
  },
  {
    name: "std.cache",
    category: "data",
    source: "std/cache.upp",
    structs: ["Cache"],
    desc: "Ограниченный по числу записей строковый key-value кэш в памяти.",
    funcs: [
      { sig: "pub func new_cache(max_size: int) -> Cache", doc: "Создаёт кэш с ограничением max_size записей" },
      { sig: "pub func has(c: Cache, key: string) -> bool", doc: "Проверяет наличие ключа" },
      { sig: "pub func get(c: Cache, key: string, default_val: any) -> any", doc: "Читает значение или возвращает default_val" },
      { sig: "pub func put(c: Cache, key: string, val: any)", doc: "Записывает ключ (при переполнении вытесняет старую запись)" },
      { sig: "pub func delete(c: Cache, key: string) -> bool / size(c: Cache) -> int / clear(c: Cache)", doc: "Удаление, размер и очистка" }
    ]
  },
  {
    name: "std.itertools",
    category: "data",
    source: "std/itertools.upp",
    desc: "Утилиты работы с последовательностями: шаговые диапазоны, повторы, сцепление zip, декартово произведение, префиксные суммы и фильтрация.",
    funcs: [
      { sig: "pub func range_step(start: int, stop: int, step: int) -> list[int]", doc: "Список чисел [start, stop) с шагом step" },
      { sig: "pub func count(start: int, step: int, limit: int) -> list[int]", doc: "limit чисел начиная с start с шагом step" },
      { sig: "pub func cycle(items: list[any], n: int) -> list[any]", doc: "Повторяет последовательность до длины n" },
      { sig: "pub func repeat(val: any, n: int) -> list[any]", doc: "Список из n копий val" },
      { sig: "pub func take(items: list[any], n: int) -> list[any]", doc: "Первые n элементов списка" },
      { sig: "pub func zip(a: list[any], b: list[any]) -> list[list[any]]", doc: "Попарное объединение двух списков" },
      { sig: "pub func product(a: list[int], b: list[int]) -> list[list[int]]", doc: "Декартово произведение a x b" },
      { sig: "pub func accumulate(items: list[int]) -> list[int]", doc: "Префиксные суммы" },
      { sig: "pub func reversed(items: list[int]) -> list[int]", doc: "Развёрнутый список" },
      { sig: "pub func filter_gt(items: list[int], threshold: int) -> list[int]", doc: "Элементы строго больше threshold" }
    ]
  },
  {
    name: "std.functools",
    category: "data",
    source: "std/functools.upp",
    desc: "Базовые функциональные комбинаторы: свёртки суммы/произведения, функция тождества и компаратор.",
    funcs: [
      { sig: "pub func reduce_sum(items: list[int], initial: int) -> int", doc: "Сумма элементов списка начиная с initial" },
      { sig: "pub func reduce_mul(items: list[int], initial: int) -> int", doc: "Произведение элементов списка начиная с initial" },
      { sig: "pub func identity(x: any) -> any", doc: "Возвращает аргумент без изменений" },
      { sig: "pub func cmp_to_key(a: int, b: int) -> int", doc: "Трёхзначное сравнение (-1, 0, 1)" }
    ]
  },
  {
    name: "std.list / std.map",
    category: "data",
    source: "builtin",
    desc: "Встроенные модули методов над списками и словарями.",
    funcs: [
      { sig: "list: push / pop / concat / slice / reverse / sort / unique / contains / index_of / find / filter / map / reduce / all / any / flatten / join / length", doc: "Методы и функции над list[T]" },
      { sig: "map: get / set / has / delete / keys / values / entries / from_entries / merge / clone / filter / map / reduce / sort / length", doc: "Методы и функции над map[K, V]" }
    ]
  },

  // ===================== 9. МАТЕМАТИКА, ВРЕМЯ, CLI, ТЕСТЫ =====================
  {
    name: "std.math",
    category: "utils",
    source: "builtin",
    desc: "Математические константы и функции двойной точности: тригонометрия, степени, логарифмы, округление и ограничения диапазонов.",
    funcs: [
      { sig: "math.PI / math.E / math.LN2 / math.LN10 / math.SQRT2", doc: "Математические константы float" },
      { sig: "math.sin / cos / tan / asin / acos / atan / atan2", doc: "Тригонометрические и обратные функции (в радианах)" },
      { sig: "math.deg2rad(deg: float) -> float / rad2deg(rad: float) -> float", doc: "Перевод градусов в радианы и обратно" },
      { sig: "math.sqrt / pow / log / log2 / log10 / hypot", doc: "Корень, степень, логарифмы, гипотенуза" },
      { sig: "math.floor(x) -> int / ceil(x) -> int / round(x) -> int", doc: "Округление к целому" },
      { sig: "math.abs / min / max / clamp(x, lo, hi)", doc: "Модуль, минимум, максимум и ограничение диапазона" }
    ]
  },
  {
    name: "std.fractions",
    category: "utils",
    source: "std/fractions.upp",
    structs: ["Fraction"],
    desc: "Точная арифметика рациональных дробей с автоматическим сокращением через НОД (gcd).",
    funcs: [
      { sig: "pub func gcd(a: int, b: int) -> int", doc: "Наибольший общий делитель" },
      { sig: "pub func new(num: int, den: int) -> Fraction", doc: "Создаёт несократимую дробь num / den" },
      { sig: "pub func add(a, b) / sub(a, b) / mul(a, b) / div(a, b) -> Fraction", doc: "Точные арифметические операции" },
      { sig: "pub func to_float(f: Fraction) -> float / to_string(f: Fraction) -> string", doc: "Перевод в float и строку вида 'num/den'" }
    ]
  },
  {
    name: "std.statistics",
    category: "utils",
    source: "std/statistics.upp",
    desc: "Базовая описательная статистика для списков чисел с плавающей точкой.",
    funcs: [
      { sig: "pub func mean(data: list[float]) -> float", doc: "Среднее арифметическое" },
      { sig: "pub func variance(data: list[float]) -> float / pvariance(data: list[float]) -> float", doc: "Выборочная (n-1) и генеральная (n) дисперсия" },
      { sig: "pub func stdev(data: list[float]) -> float / pstdev(data: list[float]) -> float", doc: "Выборочное и генеральное стандартное отклонение" },
      { sig: "pub func median(data: list[float]) -> float", doc: "Медиана набора данных" },
      { sig: "pub func min_val(data: list[float]) -> float / max_val(data: list[float]) -> float", doc: "Минимум и максимум" }
    ]
  },
  {
    name: "std.numulang",
    category: "utils",
    source: "std/numulang.upp",
    structs: ["Array"],
    desc: "Векторные и числовые операции над массивами float в стиле NumPy.",
    funcs: [
      { sig: "pub func zeros(length: int) -> list[float] / ones(length: int) -> list[float]", doc: "Векторы из 0.0 и 1.0" },
      { sig: "pub func arange(start: float, stop: float, step: float) -> list[float]", doc: "Равномерный шаг" },
      { sig: "pub func linspace(start: float, stop: float, num: int) -> list[float]", doc: "num точек от start до stop включительно" },
      { sig: "pub func dot(a: list[float], b: list[float]) -> float", doc: "Скалярное произведение векторов" },
      { sig: "pub func add(a, b) / sub(a, b) / mul(a, scalar) -> list[float]", doc: "Поэлементная арифметика" },
      { sig: "pub func sum(a: list[float]) -> float / mean(a) -> float / norm(a) -> float", doc: "Сумма, среднее и евклидова норма L2" }
    ]
  },
  {
    name: "std.random",
    category: "utils",
    source: "std/random.upp + builtin",
    desc: "Генератор псевдослучайных чисел для симуляций, игр и перемешивания списков.",
    funcs: [
      { sig: "pub func seed(s: int)", doc: "Инициализирует состояние ГПСЧ" },
      { sig: "pub func randint(min_val: int, max_val: int) -> int", doc: "Случайное целое из [min_val, max_val]" },
      { sig: "pub func random() -> float", doc: "Вещественное число в [0.0, 1.0)" },
      { sig: "pub func uniform(a: float, b: float) -> float", doc: "Равномерное распределение в [a, b]" },
      { sig: "pub func choice(items: list[any]) -> any", doc: "Случайный элемент списка" },
      { sig: "pub func shuffle(items: list[int]) -> list[int]", doc: "Перемешивание по Фишеру–Йетсу" }
    ]
  },
  {
    name: "std.time",
    category: "utils",
    source: "std/time.upp + builtin",
    desc: "Системные и монотонные часы (мс, мкс, нс), задержки и форматирование интервалов.",
    funcs: [
      { sig: "pub func time_ms() -> int / time_sec() -> int", doc: "Текущее время UNIX epoch в миллисекундах и секундах" },
      { sig: "pub func monotonic_us() -> int / monotonic_ns() -> int / monotonic_ms() -> int", doc: "Монотонные таймеры для бенчмарков" },
      { sig: "pub func sleep_ms(ms: int) / sleep_sec(seconds: int)", doc: "Приостановка потока" },
      { sig: "pub func format_duration(seconds: int) -> string", doc: "Форматирование длительности в вид HH:MM:SS" },
      { sig: "builtin: time.now / now_ms / now_ns / now_str / format / parse / parse_duration / diff / since / timer / measure", doc: "Дополнительные встроенные функции времени" }
    ]
  },
  {
    name: "std.datetime",
    category: "utils",
    source: "std/datetime.upp",
    structs: ["DateTime"],
    desc: "Календарная дата и время: конвертация UNIX timestamp <-> ISO 8601, проверка високосных лет и число дней в месяце.",
    funcs: [
      { sig: "pub func unix_timestamp() -> int", doc: "Текущий UNIX timestamp в секундах" },
      { sig: "pub func from_unix(ts: int) -> DateTime", doc: "Преобразует timestamp в структуру DateTime (год, месяц, день, час, мин, сек)" },
      { sig: "pub func now_utc() -> DateTime / now_local() -> DateTime", doc: "Текущие дата и время" },
      { sig: "pub func to_iso8601(dt: DateTime) -> string", doc: "Формат YYYY-MM-DDTHH:MM:SSZ" },
      { sig: "pub func to_date_string(dt: DateTime) -> string / to_time_string(dt: DateTime) -> string", doc: "Отдельное форматирование даты и времени" },
      { sig: "pub func is_leap_year(y: int) -> bool / days_in_month(y: int, m: int) -> int", doc: "Календарные расчёты" },
      { sig: "pub func parse_iso(s: string) -> DateTime", doc: "Разбор строки ISO 8601" }
    ]
  },
  {
    name: "std.argparse",
    category: "utils",
    source: "std/argparse.upp",
    structs: ["ParsedArgs"],
    desc: "Разбор аргументов командной строки (__argv__): булевы флаги (--verbose), опции (--out=path) и позиционные аргументы.",
    funcs: [
      { sig: "pub func parse_args(argv: list[string]) -> ParsedArgs", doc: "Разбирает список аргументов командной строки" },
      { sig: "pub func has_flag(p: ParsedArgs, name: string) -> bool", doc: "Проверяет наличие флага --name" },
      { sig: "pub func get_option(p: ParsedArgs, name: string, fallback: string) -> string", doc: "Возвращает значение опции --name=... или fallback" },
      { sig: "pub func positional_count(p: ParsedArgs) -> int", doc: "Количество позиционных аргументов" },
      { sig: "pub func positional_at(p: ParsedArgs, idx: int) -> string", doc: "Позиционный аргумент по индексу idx" }
    ]
  },
  {
    name: "std.cli",
    category: "utils",
    source: "builtin",
    desc: "Интерактивный CLI: цветной ANSI-вывод, прогресс-бары, интерактивный ввод и подтверждения.",
    funcs: [
      { sig: "cli.args() -> list[string]", doc: "Аргументы командной строки" },
      { sig: "cli.color(color: string, text: string) -> string", doc: "Окрашивает текст ANSI escape-последовательностями" },
      { sig: "cli.progress_bar(cur: int, total: int, width?: int, prefix?: string) -> string", doc: "Генерирует текстовый прогресс-бар" },
      { sig: "cli.prompt(msg: string, def?: string) -> string / prompt_password(msg) -> string / confirm(msg, def?) -> bool", doc: "Интерактивные запросы у пользователя" }
    ]
  },
  {
    name: "std.logging",
    category: "utils",
    source: "std/logging.upp",
    desc: "Уровневое логирование (DEBUG=10 .. CRITICAL=50) с фильтрацией по уровню и записью в файл.",
    funcs: [
      { sig: "pub func set_level(lvl: int) / get_level() -> int", doc: "Установка и чтение минимального уровня логирования" },
      { sig: "pub func set_log_file(path: string)", doc: "Перенаправление логов в файл path" },
      { sig: "pub func log(level: int, msg: string)", doc: "Запись сообщения произвольного уровня" },
      { sig: "pub func debug(msg) / info(msg) / warning(msg) / error(msg) / critical(msg)", doc: "Методы логирования по уровням" }
    ]
  },
  {
    name: "std.testing",
    category: "utils",
    source: "std/testing.upp",
    desc: "Фреймворк модульного тестирования для программ на ULang++ с подсчётом провалов и кодом возврата для CI.",
    funcs: [
      { sig: "pub func reset()", doc: "Сбрасывает счётчики passed/failed" },
      { sig: "pub func passed_count() -> int / failed_count() -> int", doc: "Количество успешных и проваленных проверок" },
      { sig: "pub func assert_true(name: string, cond: bool) -> bool / assert_false(name, cond) -> bool", doc: "Булевы утверждения" },
      { sig: "pub func assert_eq(name: string, actual: int, expected: int) -> bool", doc: "Проверка равенства целых чисел" },
      { sig: "pub func assert_eq_str(name: string, actual: string, expected: string) -> bool", doc: "Проверка равенства строк" },
      { sig: "pub func assert_contains(name: string, haystack: string, needle: string) -> bool", doc: "Проверка вхождения подстроки" },
      { sig: "pub func summary() -> int", doc: "Печатает сводку и возвращает 0 при успехе или 1 при наличии ошибок" }
    ]
  },
  {
    name: "std.curses",
    category: "utils",
    source: "std/curses.upp",
    desc: "Базовый текстовый терминальный интерфейс поверх std.vga и std.serial.",
    funcs: [
      { sig: "pub func initscr() / endwin()", doc: "Инициализация и завершение экрана" },
      { sig: "pub func move(row: int, col: int) / addch(c: int) / addstr(s: string)", doc: "Позиционирование и вывод на VGA" },
      { sig: "pub func serial_move(row: int, col: int) / serial_addstr(s: string)", doc: "ANSI VT100 вывод в последовательный порт" }
    ]
  },
  {
    name: "std.colorsys",
    category: "utils",
    source: "std/colorsys.upp",
    structs: ["RGB", "HSV"],
    desc: "Конвертация между цветовыми пространствами RGB и HSV (значения каналов 0.0..1.0).",
    funcs: [
      { sig: "pub func rgb_to_hsv(r: float, g: float, b: float) -> HSV", doc: "Преобразует RGB в HSV" },
      { sig: "pub func hsv_to_rgb(h: float, s: float, v: float) -> RGB", doc: "Преобразует HSV в RGB" }
    ]
  },
  {
    name: "std.wave",
    category: "utils",
    source: "std/wave.upp",
    structs: ["WaveFile"],
    desc: "Чтение заголовков аудиофайлов RIFF/WAVE и формирование заголовка PCM WAV в памяти.",
    funcs: [
      { sig: "pub func open(path: string) -> WaveFile", doc: "Открывает WAV-файл и разбирает параметры (sampleRate, channels, bitsPerSample, dataSize)" },
      { sig: "pub func write_header(dstAddr, sampleRate, channels, bitsPerSample, dataSize)", doc: "Записывает 44-байтный RIFF/WAVE PCM заголовок по адресу dstAddr" }
    ]
  }
];
