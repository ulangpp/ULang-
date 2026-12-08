// ULang++ 2.4.4 Comprehensive Examples Collection (30 Programs)

window.ULANG_EXAMPLES = [
  // === 1. ОСНОВЫ И АЛГОРИТМЫ ===
  {
    id: "hello-interpolation",
    title: "1. Hello World и системные макро-константы",
    category: "basics",
    tags: ["syntax", "strings", "macros"],
    desc: "Первая программа на ULang++: вывод в консоль, вывод типов через := и встроенные константы среды сборки.",
    cmd: "ulang++ run hello.upp",
    output: `Привет, ULang++ 2.4.4!
ОС: windows | Архитектура: x86_64
Сумма 10 + 32 = 42`,
    code: `func main() -> int {
    lang := "ULang++"
    ver := __version__
    println("Привет, " + lang + " " + ver + "!")
    println("ОС: " + __os__ + " | Архитектура: " + __arch__)

    a: int = 10
    b := 32
    println("Сумма 10 + 32 = " + string(a + b))
    return 0
}`
  },
  {
    id: "brace-blocks-and-fn-alias",
    title: "2. Функции (func / fn), циклы и области видимости",
    category: "basics",
    tags: ["functions", "fn", "loops"],
    desc: "ULang++ поддерживает ключевые слова func и fn, вложенные блоки {} и завершение инструкций переводом строки без ';'.",
    cmd: "ulang++ run functions_demo.upp",
    output: `Факториал(6) = 720
Фибоначчи(10) = 55`,
    code: `func factorial(n: int) -> int {
    if n <= 1 {
        return 1
    }
    return n * factorial(n - 1)
}

func fib(n: int) -> int {
    a := 0
    b := 1
    for i in 0..n {
        next := a + b
        a = b
        b = next
    }
    return a
}

func main() -> int {
    println("Факториал(6) = " + string(factorial(6)))
    println("Фибоначчи(10) = " + string(fib(10)))
    return 0
}`
  },
  {
    id: "sieve-eratosthenes",
    title: "3. Решето Эратосфена (поиск простых чисел)",
    category: "basics",
    tags: ["algorithms", "list", "loops"],
    desc: "Классический алгоритм поиска простых чисел до N с использованием динамического списка и вложенных циклов.",
    cmd: "ulang++ run sieve.upp",
    output: `Простых чисел до 100: 25
Первые простые: 2 3 5 7 11 13 17 19 23 29`,
    code: `func sieve(limit: int) -> list[int] {
    is_prime: list[bool] = []
    for i in 0..=limit {
        push(is_prime, i >= 2)
    }
    p := 2
    while p * p <= limit {
        if is_prime[p] {
            m := p * p
            while m <= limit {
                is_prime[m] = false
                m = m + p
            }
        }
        p = p + 1
    }
    primes: list[int] = []
    for i in 2..=limit {
        if is_prime[i] {
            push(primes, i)
        }
    }
    return primes
}

func main() -> int {
    primes := sieve(100)
    println("Простых чисел до 100: " + string(len(primes)))
    line := "Первые простые:"
    for i in 0..10 {
        line = line + " " + string(primes[i])
    }
    println(line)
    return 0
}`
  },
  {
    id: "quicksort-bsearch",
    title: "4. Быстрая сортировка (QuickSort) и бинарный поиск",
    category: "basics",
    tags: ["algorithms", "sorting", "search"],
    desc: "Сортировка списка на месте и логарифмический поиск индекса элемента.",
    cmd: "ulang++ run qsort.upp",
    output: `Отсортировано: 3 9 14 27 38 42 81
Индекс числа 27: 3`,
    code: `func quicksort(arr: list[int], low: int, high: int) {
    if low >= high { return }
    pivot := arr[(low + high) / 2]
    i := low
    j := high
    while i <= j {
        while arr[i] < pivot { i = i + 1 }
        while arr[j] > pivot { j = j - 1 }
        if i <= j {
            tmp := arr[i]
            arr[i] = arr[j]
            arr[j] = tmp
            i = i + 1
            j = j - 1
        }
    }
    if low < j { quicksort(arr, low, j) }
    if i < high { quicksort(arr, i, high) }
}

func binary_search(arr: list[int], target: int) -> int {
    lo := 0
    hi := len(arr) - 1
    while lo <= hi {
        mid := lo + (hi - lo) / 2
        if arr[mid] == target { return mid }
        if arr[mid] < target { lo = mid + 1 }
        else { hi = mid - 1 }
    }
    return -1
}

func main() -> int {
    nums := [42, 9, 81, 3, 27, 14, 38]
    quicksort(nums, 0, len(nums) - 1)
    out := "Отсортировано:"
    for x in nums { out = out + " " + string(x) }
    println(out)
    println("Индекс числа 27: " + string(binary_search(nums, 27)))
    return 0
}`
  },
  {
    id: "enum-match-state",
    title: "5. Перечисления (enum) и сопоставление (match)",
    category: "basics",
    tags: ["enum", "match", "control-flow"],
    desc: "Конечный автомат разбора команд с использованием enum и конструкции match / case.",
    cmd: "ulang++ run match_enum.upp",
    output: `Статус: Запуск сервера
Статус: Ожидание пакетов
Статус: Завершение работы`,
    code: `enum State {
    Init,
    Running,
    Stopped
}

func describe(st: State) -> string {
    match st {
        case State.Init { return "Запуск сервера" }
        case State.Running { return "Ожидание пакетов" }
        case State.Stopped { return "Завершение работы" }
        else { return "Неизвестно" }
    }
}

func main() -> int {
    states := [State.Init, State.Running, State.Stopped]
    for s in states {
        println("Статус: " + describe(s))
    }
    return 0
}`
  },
  {
    id: "cli-argparse-tool",
    title: "6. CLI-утилита с разбором аргументов (__argv__ + std.argparse)",
    category: "basics",
    tags: ["cli", "argparse", "argv"],
    desc: "Полноценная консольная утилита, разбирающая флаги (--verbose), опции (--out=...) и позиционные параметры.",
    cmd: "ulang++ build cli_tool.upp && ./cli_tool --verbose --out=report.txt input.log",
    output: `Verbose: true
Output file: report.txt
Input count: 1
First input: input.log`,
    code: `#include <std.argparse>

func main() -> int {
    parsed := argparse.parse_args(__argv__)
    verbose := argparse.has_flag(parsed, "verbose")
    outFile := argparse.get_option(parsed, "out", "stdout")
    cnt := argparse.positional_count(parsed)

    println("Verbose: " + string(verbose))
    println("Output file: " + outFile)
    println("Input count: " + string(cnt))
    if cnt > 0 {
        println("First input: " + argparse.positional_at(parsed, 0))
    }
    return 0
}`
  },

  // === 2. ТИПЫ, ООП, GENERICS И ПАМЯТЬ ===
  {
    id: "generics-identity-pair",
    title: "7. Обобщённые функции (Generics) и перегрузка",
    category: "oop",
    tags: ["generics", "overloading", "types"],
    desc: "Мономорфизация дженериков на этапе компиляции для разных типов и статическая перегрузка функций.",
    cmd: "ulang++ run generics.upp",
    output: `id(100) = 100
id(hello) = hello
fmt(42) = [int:42]
fmt(ok) = [str:ok]`,
    code: `func identity[T](val: T) -> T {
    return val
}

func format_val(x: int) -> string {
    return "[int:" + string(x) + "]"
}

func format_val(x: string) -> string {
    return "[str:" + x + "]"
}

func main() -> int {
    println("id(100) = " + string(identity(100)))
    println("id(hello) = " + identity("hello"))
    println("fmt(42) = " + format_val(42))
    println("fmt(ok) = " + format_val("ok"))
    return 0
}`
  },
  {
    id: "operator-overloading-vec2",
    title: "8. Перегрузка операторов для математических векторов",
    category: "oop",
    tags: ["operators", "struct", "math"],
    desc: "Определение пользовательских операторов +, - и скалярного умножения * для структуры Vec2.",
    cmd: "ulang++ run vec2.upp",
    output: `v1 + v2 = (4, 6)
v2 - v1 = (2, 2)
v1 * v2 = 11`,
    code: `struct Vec2 {
    x: int
    y: int
}

func +(a: Vec2, b: Vec2) -> Vec2 {
    return Vec2(a.x + b.x, a.y + b.y)
}

func -(a: Vec2, b: Vec2) -> Vec2 {
    return Vec2(a.x - b.x, a.y - b.y)
}

func *(a: Vec2, b: Vec2) -> int {
    return a.x * b.x + a.y * b.y
}

func main() -> int {
    v1 := Vec2(1, 2)
    v2 := Vec2(3, 4)
    sum := v1 + v2
    diff := v2 - v1
    dot := v1 * v2
    println("v1 + v2 = (" + string(sum.x) + ", " + string(sum.y) + ")")
    println("v2 - v1 = (" + string(diff.x) + ", " + string(diff.y) + ")")
    println("v1 * v2 = " + string(dot))
    return 0
}`
  },
  {
    id: "classes-inheritance-interface",
    title: "9. Классы, наследование и полиморфизм через интерфейсы",
    category: "oop",
    tags: ["class", "extends", "interface"],
    desc: "Иерархия классов с ключевыми словами extends, pub и контрактом interface.",
    cmd: "ulang++ run oop.upp",
    output: `ConsoleLogger: Система запущена
PrefixLogger: [AUDIT] Доступ разрешён`,
    code: `interface Logger {
    func log(msg: string)
}

class ConsoleLogger {
    pub name: string = "ConsoleLogger"

    pub func log(msg: string) {
        println(self.name + ": " + msg)
    }
}

class PrefixLogger extends ConsoleLogger {
    pub prefix: string = "[AUDIT]"

    pub func log(msg: string) {
        println(self.name + ": " + self.prefix + " " + msg)
    }
}

func main() -> int {
    c := ConsoleLogger("ConsoleLogger")
    c.log("Система запущена")

    p := PrefixLogger("PrefixLogger", "[AUDIT]")
    p.log("Доступ разрешён")
    return 0
}`
  },
  {
    id: "raii-destructor-defer",
    title: "10. Деструкторы (~Buffer) и defer (детерминированный RAII)",
    category: "oop",
    tags: ["raii", "destructor", "defer", "memory"],
    desc: "Автоматическое освобождение ресурсов при выходе из лексического блока или функции в обратном порядке создания.",
    cmd: "ulang++ run raii.upp",
    output: `Allocated 128 bytes
First byte: 65
Defer cleanup executed
~Buffer freeing memory`,
    code: `#include <std.mem>

struct ManagedBuffer {
    ptr: int
    size: int
}

func ~ManagedBuffer(self: ManagedBuffer) {
    if self.ptr != 0 {
        mem.free(self.ptr)
        println("~Buffer freeing memory")
    }
}

func work() {
    b := ManagedBuffer(mem.alloc(128), 128)
    println("Allocated 128 bytes")
    mem.write_u8(b.ptr, 65, 0)
    println("First byte: " + string(mem.read_u8(b.ptr, 0)))

    scratch := mem.alloc(32)
    defer mem.free(scratch)
    defer println("Defer cleanup executed")
}

func main() -> int {
    work()
    return 0
}`
  },
  {
    id: "exceptions-typed-catch",
    title: "11. Исключения try / catch / finally и раскрутка стека",
    category: "oop",
    tags: ["exceptions", "try", "catch", "finally"],
    desc: "Перехват типизированных исключений, гарантированное выполнение блока finally и отлов выхода за границы списка.",
    cmd: "ulang++ run exceptions.upp",
    output: `Поймано исключение: Неверный порт
Finally выполнен
Границы списка: index out of bounds`,
    code: `func validate_port(port: int) {
    if port < 1 or port > 65535 {
        throw "Неверный порт"
    }
}

func main() -> int {
    try {
        validate_port(70000)
    } catch (e: string) {
        println("Поймано исключение: " + e)
    } finally {
        println("Finally выполнен")
    }

    try {
        xs := [10, 20, 30]
        _ := xs[10]
    } catch (oob: string) {
        println("Границы списка: " + oob)
    }
    return 0
}`
  },
  {
    id: "tco-recursion",
    title: "12. Хвостовая рекурсия (TCO) — миллион итераций без переполнения стека",
    category: "oop",
    tags: ["tco", "optimizer", "recursion"],
    desc: "Оптимизатор IR превращает саморекурсивный хвостовой вызов в цикл с параллельным обновлением аргументов.",
    cmd: "ulang++ run tco.upp",
    output: `НОД(1071, 462) = 21
Сумма 1..1000000 = 500000500000`,
    code: `func gcd(a: int, b: int) -> int {
    if b == 0 { return a }
    return gcd(b, a % b)
}

func sum_acc(n: int, acc: int) -> int {
    if n <= 0 { return acc }
    return sum_acc(n - 1, acc + n)
}

func main() -> int {
    println("НОД(1071, 462) = " + string(gcd(1071, 462)))
    println("Сумма 1..1000000 = " + string(sum_acc(1000000, 0)))
    return 0
}`
  },
  {
    id: "fn-pointers-and-err-stream",
    title: "13. Указатели на функции (таблица диспетчеризации) и ?>>>",
    category: "oop",
    tags: ["fn-ptr", "dispatch", "error-stream"],
    desc: "Хранение функций в переменных/таблицах и потоковый перехват ошибок через err() + ?>>>.",
    cmd: "ulang++ run dispatch.upp",
    output: `fn(7, 3) = 10
fn(7, 3) = 21
Ошибка: Деление на ноль`,
    code: `func add(a: int, b: int) -> int { return a + b }
func mul(a: int, b: int) -> int { return a * b }

func safe_div(a: int, b: int) -> int {
    if b === 0 {
        err("Деление на ноль", code=1)
        return 0
    }
    return a / b
}

func main() -> int {
    op := add
    println("fn(7, 3) = " + string(op(7, 3)))
    op = mul
    println("fn(7, 3) = " + string(op(7, 3)))

    failure: error | null = null
    safe_div(10, 0) ?>>> failure
    if failure != null {
        println("Ошибка: " + failure.msg)
    }
    return 0
}`
  },

  // === 3. ДАННЫЕ, ТЕКСТ И СТРУКТУРЫ ===
  {
    id: "json-build-validate",
    title: "14. Генерация, валидация и разбор JSON (std.json)",
    category: "data",
    tags: ["json", "serialization", "formats"],
    desc: "Сериализация объектов JSON, проверка синтаксиса и извлечение полей по ключу.",
    cmd: "ulang++ run json_demo.upp",
    output: `{"service":"auth","port":8443,"tls":true}
Valid JSON: true
Service field: auth`,
    code: `#include <std.json>

func main() -> int {
    keys := ["service", "port", "tls"]
    vals := [json.dumps_string("auth"), json.dumps_int(8443), json.dumps_bool(true)]
    raw := json.dumps_object(keys, vals)
    println(raw)
    println("Valid JSON: " + string(json.validate(raw)))
    println("Service field: " + json.get_field(raw, "service"))
    return 0
}`
  },
  {
    id: "csv-ini-formats",
    title: "15. Парсинг и генерация CSV и INI конфигов",
    category: "data",
    tags: ["csv", "ini", "config"],
    desc: "Чтение табличных данных CSV в карты и изменение INI-конфигураций с помощью std.csv и std.ini.",
    cmd: "ulang++ run formats.upp",
    output: `Строк CSV: 2
host = 10.0.0.5
[server]
port = 9090`,
    code: `#include <std.csv>
#include <std.ini>

func main() -> int {
    csv_raw := "id,role\n1,admin\n2,worker\n"
    rows := csv.parse(csv_raw)
    println("Строк CSV: " + string(len(rows)))

    conf := ini.parse_config("[server]\nhost = 127.0.0.1\n")
    ini.set(conf, "server", "host", "10.0.0.5")
    ini.set(conf, "server", "port", "9090")
    println("host = " + ini.get(conf, "server", "host"))
    println(ini.dump(conf))
    return 0
}`
  },
  {
    id: "xml-html-parsing",
    title: "16. Разбор XML и безопасное экранирование HTML",
    category: "data",
    tags: ["xml", "html", "parsing"],
    desc: "Построение дерева XML, поиск дочерних узлов, чтение атрибутов и защита от XSS через html.escape.",
    cmd: "ulang++ run xml_html.upp",
    output: `Port: 8080
Escaped: &lt;script&gt;alert(1)&lt;/script&gt;`,
    code: `#include <std.xml>
#include <std.html>

func main() -> int {
    doc := xml.parse("<config><http port=\\"8080\\"/></config>")
    httpNode := xml.find_child(doc, "http")
    println("Port: " + xml.get_attr(httpNode, "port"))

    unsafe := "<script>alert(1)</script>"
    println("Escaped: " + html.escape(unsafe))
    return 0
}`
  },
  {
    id: "regex-log-analyzer",
    title: "17. Анализатор логов на регулярных выражениях (std.regex)",
    category: "data",
    tags: ["regex", "logs", "strings"],
    desc: "Поиск IP-адресов, кодов ответа и очистка текста с использованием движка std.regex.",
    cmd: "ulang++ run regex_demo.upp",
    output: `Найдено цифр/чисел: 4
После замены: [NUM] - [NUM] OK`,
    code: `#include <std.regex>

func main() -> int {
    line := "2026-12-06 status=200 latency=14ms"
    if regex.is_match("status=200", line) {
        nums := regex.findall("[0-9]+", line)
        println("Найдено цифр/чисел: " + string(len(nums)))
    }
    masked := regex.sub("[0-9]+", "[NUM]", "100 - 200 OK")
    println("После замены: " + masked)
    return 0
}`
  },
  {
    id: "heap-and-rbtree",
    title: "18. Двоичная куча (Min-Heap) и красно-чёрное дерево",
    category: "data",
    tags: ["heap", "rbtree", "data-structures"],
    desc: "Извлечение элементов в порядке возрастания из min-heap и O(log n) поиск по ключу в RBTree.",
    cmd: "ulang++ run ds_tree.upp",
    output: `Heap min pop: 5, 12, 30
RBTree size: 3 | key 20 -> 200`,
    code: `#include <std.heap>
#include <std.rbtree>

func main() -> int {
    h := heap.new_heap(16)
    heap.push_val(h, 30)
    heap.push_val(h, 5)
    heap.push_val(h, 12)
    a := heap.pop_val(h)
    b := heap.pop_val(h)
    c := heap.pop_val(h)
    println("Heap min pop: " + string(a) + ", " + string(b) + ", " + string(c))

    t := rbtree.new_tree()
    rbtree.insert(t, 10, 100)
    rbtree.insert(t, 20, 200)
    rbtree.insert(t, 5, 50)
    println("RBTree size: " + string(rbtree.size(t)) + " | key 20 -> " + string(rbtree.find(t, 20, -1)))
    return 0
}`
  },
  {
    id: "cache-bytebuffer",
    title: "19. Бинарный пакетный буфер (std.bytes) и кэш (std.cache)",
    category: "data",
    tags: ["bytes", "cache", "binary"],
    desc: "Формирование бинарного сетевого заголовка в Big/Little-Endian и кэширование результатов в памяти.",
    cmd: "ulang++ run buf_cache.upp",
    output: `Packet hex: 484901000004d2
Cache hit: active`,
    code: `#include <std.bytes>
#include <std.cache>

func main() -> int {
    buf := bytes.new_buffer(32)
    bytes.push_str(buf, "HI")
    bytes.push_byte(buf, 1)
    bytes.push_u32_be(buf, 1234)
    println("Packet hex: " + bytes.to_hex(buf))
    bytes.free_buffer(buf)

    c := cache.new_cache(64)
    cache.put(c, "session_1", "active")
    if cache.has(c, "session_1") {
        println("Cache hit: " + string(cache.get(c, "session_1", "none")))
    }
    return 0
}`
  },
  {
    id: "stats-fractions-numulang",
    title: "20. Статистика, рациональные дроби и векторы (std.numulang)",
    category: "data",
    tags: ["statistics", "fractions", "numulang"],
    desc: "Вычисление среднего, стандартного отклонения, точная арифметика дробей и скалярное произведение.",
    cmd: "ulang++ run math_ds.upp",
    output: `1/3 + 1/6 = 1/2
Mean: 20.0 | Dot: 32.0`,
    code: `#include <std.fractions>
#include <std.statistics>
#include <std.numulang>

func main() -> int {
    f1 := fractions.new(1, 3)
    f2 := fractions.new(1, 6)
    fsum := fractions.add(f1, f2)
    println("1/3 + 1/6 = " + fractions.to_string(fsum))

    samples: list[float] = [10.0, 20.0, 30.0]
    m := statistics.mean(samples)
    v1: list[float] = [1.0, 2.0, 3.0]
    v2: list[float] = [4.0, 5.0, 6.0]
    d := numulang.dot(v1, v2)
    println("Mean: " + string(m) + " | Dot: " + string(d))
    return 0
}`
  },

  // === 4. КРИПТОГРАФИЯ, ФАЙЛЫ, АРХИВЫ И БД ===
  {
    id: "crypto-hash-hmac-kdf",
    title: "21. SHA-256, HMAC-SHA256 и PBKDF2-HMAC-SHA256",
    category: "security",
    tags: ["crypto", "sha256", "hmac", "pbkdf2"],
    desc: "Хеширование, проверка целостности сообщений с constant-time сравнением и выработка ключей из пароля.",
    cmd: "ulang++ run crypto_kdf.upp",
    output: `SHA256 len: 64
HMAC valid: true
PBKDF2 key hex len: 64`,
    code: `#include <std.crypto>
#include <std.hmac>

func main() -> int {
    h := crypto.sha256("ULang++")
    println("SHA256 len: " + string(len(h)))

    mac := hmac.digest("secret-key", "transfer:100")
    ok := hmac.verify("secret-key", "transfer:100", mac)
    println("HMAC valid: " + string(ok))

    dk := crypto.pbkdf2_hmac_sha256("correct-horse", "salty", 1000, 32)
    println("PBKDF2 key hex len: " + string(len(dk)))
    return 0
}`
  },
  {
    id: "crypto-aead-chacha",
    title: "22. Шифрование ChaCha20 и AEAD (encrypt_aead / decrypt_aead)",
    category: "security",
    tags: ["crypto", "chacha20", "aead"],
    desc: "Аутентифицированное шифрование текста по паролю и симметричное шифрование ChaCha20.",
    cmd: "ulang++ run aead.upp",
    output: `Расшифровано: Секретные данные
ChaCha20 roundtrip OK: true`,
    code: `#include <std.crypto>

func main() -> int {
    token := crypto.encrypt_aead("my-strong-password", "Секретные данные")
    plain := crypto.decrypt_aead("my-strong-password", token)
    println("Расшифровано: " + plain)

    key32 := "0123456789abcdef0123456789abcdef"
    nonce12 := "123456789012"
    ct := crypto.chacha20_xor(key32, nonce12, 1, "stream-payload")
    pt := crypto.chacha20_xor(key32, nonce12, 1, ct)
    println("ChaCha20 roundtrip OK: " + string(pt == "stream-payload"))
    return 0
}`
  },
  {
    id: "secrets-uuid-base64",
    title: "23. Криптостойкие токены CSPRNG, UUID v4 и Base64",
    category: "security",
    tags: ["secrets", "uuid", "base64", "csprng"],
    desc: "Генерация безопасных API-токенов на базе системного CSPRNG, идентификаторов UUID v4 и URL-safe Base64.",
    cmd: "ulang++ run tokens.upp",
    output: `UUID v4: 550e8400-e29b-41d4-a716-446655440000
Token hex (32 chars): ...
Base64 roundtrip: true`,
    code: `#include <std.secrets>
#include <std.uuid>
#include <std.base64>

func main() -> int {
    id := uuid.v4_string()
    tok := secrets.token_hex(16)
    urlTok := secrets.token_urlsafe(24)

    enc := base64.encode_urlsafe(urlTok)
    dec := base64.decode_urlsafe(enc)

    println("UUID v4: " + id)
    println("Token hex len: " + string(len(tok)))
    println("Base64 roundtrip: " + string(secrets.compare_digest(urlTok, dec)))
    return 0
}`
  },
  {
    id: "fs-tree-files",
    title: "24. Работа с файловой системой: каталоги, обход и временные файлы",
    category: "security",
    tags: ["fs", "system", "tempfile"],
    desc: "Создание директорий, запись/чтение строк, рекурсивный обход дерева файлов и очистка.",
    cmd: "ulang++ run fs_demo.upp",
    output: `Файлов найдено: 2
Прочитано: вторая строка`,
    code: `#include <std.fs>
#include <std.system>

func main() -> int {
    dir := "tmp_ulang_docs_demo"
    fs.mkdir_p(dir)
    p1 := fs.join_path(dir, "a.txt")
    p2 := fs.join_path(dir, "b.txt")

    fs.write_text(p1, "первая строка\nвторая строка\n")
    fs.write_text(p2, "data")

    files := fs.list_dir(dir)
    println("Файлов найдено: " + string(len(files)))

    lines := fs.read_lines(p1)
    if len(lines) >= 2 {
        println("Прочитано: " + lines[1])
    }
    system.remove_tree(dir)
    return 0
}`
  },
  {
    id: "compression-zlib-tar",
    title: "25. Сжатие строк (Zlib / Gzip) и упаковка TAR/ZIP",
    category: "security",
    tags: ["zlib", "gzip", "tarfile", "zipfile"],
    desc: "Сжатие повторяющегося текста в памяти и создание архивов на диске.",
    cmd: "ulang++ run compress_demo.upp",
    output: `Исходный размер: 140 | Сжатый Gzip: ...
Zlib roundtrip OK: true`,
    code: `#include <std.zlib>
#include <std.gzip>

func main() -> int {
    src := "ULang++ native AOT compiler and stdlib! ULang++ native AOT compiler and stdlib! ULang++ native AOT compiler and stdlib! ULang++"
    gz := gzip.compress_str(src)
    println("Исходный размер: " + string(len(src)) + " | Сжатый Gzip: " + string(len(gz)))

    z := zlib.compress_str(src)
    restored := zlib.decompress_str(z, 512)
    println("Zlib roundtrip OK: " + string(restored == src))
    return 0
}`
  },
  {
    id: "sqlite3-database",
    title: "26. Встроенная SQL база данных SQLite3 (std.sqlite3)",
    category: "security",
    tags: ["sqlite3", "sql", "database"],
    desc: "Создание таблицы в памяти (:memory:), вставка записей, выборка строк и получение rowid.",
    cmd: "ulang++ run sqlite_demo.upp",
    output: `Inserted rowid: 1
Rows count: 2`,
    code: `#include <std.sqlite3>

func main() -> int {
    conn := sqlite3.open_db(":memory:")
    sqlite3.exec_sql(conn, "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);")
    sqlite3.exec_sql(conn, "INSERT INTO users (name) VALUES ('Alice');")
    println("Inserted rowid: " + string(sqlite3.last_insert_rowid(conn)))
    sqlite3.exec_sql(conn, "INSERT INTO users (name) VALUES ('Bob');")

    rows := sqlite3.query_rows(conn, "SELECT id, name FROM users ORDER BY id;")
    println("Rows count: " + string(len(rows)))
    sqlite3.close_db(conn)
    return 0
}`
  },

  // === 5. СЕТЬ, МНОГОПОТОЧНОСТЬ И DLL ===
  {
    id: "net-tcp-loopback",
    title: "27. TCP клиент-сервер на localhost (std.net)",
    category: "network",
    tags: ["net", "tcp", "sockets"],
    desc: "Открытие TCP-сокета, прослушивание локального порта, подключение клиента и обмен сообщениями.",
    cmd: "ulang++ run tcp_echo.upp",
    output: `Listening on port: ...
Server received: PING
Client received: PONG`,
    code: `#include <std.net>

func main() -> int {
    srv := net.tcp_socket()
    net.set_reuse_addr(srv, true)
    net.bind(srv, 0)
    port := net.local_port(srv)
    net.listen(srv, 4)
    println("Listening on port: " + string(port))

    cli := net.tcp_socket()
    net.connect(cli, "127.0.0.1", port)
    peer := net.accept(srv)

    net.send_str(cli, "PING")
    msg := net.recv_str(peer, 64)
    println("Server received: " + msg)

    net.send_str(peer, "PONG")
    reply := net.recv_str(cli, 64)
    println("Client received: " + reply)

    net.close(cli)
    net.close(peer)
    net.close(srv)
    return 0
}`
  },
  {
    id: "http-https-client",
    title: "28. HTTP/HTTPS клиент с проверкой TLS (std.http + std.ssl)",
    category: "network",
    tags: ["http", "https", "ssl", "tls"],
    desc: "Выполнение HTTP/HTTPS GET и POST запросов с таймаутами и верификацией TLS-сертификатов.",
    cmd: "ulang++ run http_client.upp",
    output: `HTTP Status: 200
Body length: ...`,
    code: `#include <std.http>

func main() -> int {
    resp := http.request_with_timeout("GET", "https://example.com/", "", "", 5000)
    println("HTTP Status: " + string(resp.status))
    println("Body length: " + string(len(resp.body)))
    return 0
}`
  },
  {
    id: "threading-lock-workers",
    title: "29. Многопоточность с потоками ОС и мьютексом (std.threading)",
    category: "network",
    tags: ["threading", "mutex", "concurrency"],
    desc: "Запуск нескольких нативных потоков ОС через указатель на функцию и ожидание результатов через join_thread.",
    cmd: "ulang++ run threads_demo.upp",
    output: `Worker 1 result: 100
Worker 2 result: 200`,
    code: `#include <std.threading>

func compute(val: int) -> int {
    return val * 10
}

func main() -> int {
    lock := threading.new_lock()
    fnPtr := compute

    t1 := threading.spawn(fnPtr, 10)
    t2 := threading.spawn(fnPtr, 20)

    r1 := threading.join_thread(t1)
    r2 := threading.join_thread(t2)

    threading.acquire_lock(lock)
    println("Worker 1 result: " + string(r1))
    println("Worker 2 result: " + string(r2))
    threading.release_lock(lock)
    threading.destroy_lock(lock)
    return 0
}`
  },
  {
    id: "asyncio-channels",
    title: "30. Асинхронные задачи (Future[int]) и каналы (std.asyncio)",
    category: "network",
    tags: ["asyncio", "future", "channels"],
    desc: "Запуск асинхронной задачи через asyncio.spawn, ожидание через await_task и передача чисел через AsyncChannel.",
    cmd: "ulang++ run async_demo.upp",
    output: `Async task result: 84
Channel value: 777`,
    code: `#include <std.asyncio>

func async_job(x: int) -> int {
    asyncio.sleep_ms(10)
    return x * 2
}

func main() -> int {
    job := async_job
    fut := asyncio.spawn(job, 42)
    res := asyncio.await_task(fut)
    println("Async task result: " + string(res))

    ch := asyncio.new_channel(4)
    asyncio.send(ch, 777)
    println("Channel value: " + string(asyncio.recv(ch)))
    asyncio.close_channel(ch)
    return 0
}`
  },
  {
    id: "dll-build-and-testing",
    title: "31. Нативные тесты (std.testing) и экспорт DLL (--dll)",
    category: "network",
    tags: ["testing", "dll", "shared-library"],
    desc: "Написание модульных тестов с std.testing и экспорт функций в нативную Win64 DLL / Linux .so.",
    cmd: "ulang++ run unit_tests.upp",
    output: `[PASS] math_add
[PASS] str_concat
Passed: 2, Failed: 0`,
    code: `#include <std.testing>

pub func fast_mul(a: int, b: int) -> int {
    return a * b
}

func main() -> int {
    testing.reset()
    testing.assert_eq("fast_mul", fast_mul(6, 7), 42)
    testing.assert_eq_str("str_concat", "U" + "Lang++", "ULang++")
    testing.assert_true("positive", fast_mul(3, 3) > 0)
    return testing.summary()
}`
  },

  // === 6. BARE-METAL И OS DEV ===
  {
    id: "baremetal-kernel-ring0",
    title: "32. Ядро ОС на Ring-0 (Multiboot + VGA + COM1 + IDT/PIC/PIT)",
    category: "osdev",
    tags: ["kernel", "bare-metal", "ring0", "multiboot"],
    desc: "Загружаемое в QEMU ядро x86-64 без ОС и libc: очистка VGA, вывод в COM1, настройка IDT, переназначение PIC и запуск таймера PIT.",
    cmd: "ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp && qemu-system-x86_64 -kernel kernel.elf -serial stdio",
    output: `ULang++ Kernel booted in Ring 0!
IDT & PIC & PIT initialized`,
    code: `#include <std.cpu>
#include <std.vga>
#include <std.idt>
#include <std.pic>
#include <std.pit>

func kernel_main() {
    cpu.cli()
    attr := vga.make_color(15, 1) // Белый на синем
    vga.clear_screen(attr)
    println("ULang++ Kernel booted in Ring 0!")

    // Настройка таблицы IDT по адресу 0x80000 и IDTR по адресу 0x7FFF0
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)

    pic.remap(32, 40)
    pit.init(100)
    println("IDT & PIC & PIT initialized")

    loop {
        cpu.hlt()
    }
}`
  },
  {
    id: "uefi-efi-app",
    title: "33. UEFI-приложение (--efi) для загрузки без ОС",
    category: "osdev",
    tags: ["uefi", "efi", "bootloader"],
    desc: "Сборка нативного EFI_APPLICATION (bootx64.efi) для прошивок UEFI с использованием std.mem и std.bitmap.",
    cmd: "ulang++ build --efi -o bootx64.efi uefi_app.upp",
    output: `ULang++ UEFI Boot Application
PMM first free page: 2`,
    code: `#include <std.mem>
#include <std.bitmap>

func main() -> int {
    println("ULang++ UEFI Boot Application")

    // Простой физический менеджер страниц (битовая карта на 64 страницы)
    pmm := mem.alloc(8)
    mem.zero(pmm, 8)
    bitmap.set_bit(pmm, 0)
    bitmap.set_bit(pmm, 1)
    freePage := bitmap.find_first_free(pmm, 64)
    println("PMM first free page: " + string(freePage))
    mem.free(pmm)
    return 0
}`
  }
];
