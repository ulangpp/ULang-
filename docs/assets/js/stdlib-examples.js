// ULang++ 2.4.4 — Примеры кода для каждого модуля stdlib
window.ULANG_STDLIB_EXAMPLES = {
  "std.environ": `#include <std.environ>

func main() -> int {
    environ.set("ULANG_ENV", "production")
    mode := environ.get_default("ULANG_ENV", "dev")
    println("Mode: " + mode)
    return 0
}`,
  "std.env": `#include <std.env>

func main() -> int {
    println("Host: " + env.hostname())
    println("Home: " + env.home_dir())
    println("Windows: " + string(env.is_windows()))
    return 0
}`,
  "std.system": `#include <std.system>
#include <std.fs>

func main() -> int {
    system.make_tree("tmp_sys_demo/sub")
    fs.write_text("tmp_sys_demo/sub/hello.txt", "ok")
    files := system.walk("tmp_sys_demo")
    println("Walk count: " + string(len(files)))
    system.remove_tree("tmp_sys_demo")
    return 0
}`,
  "std.sys": `#include <std.sys>

func main() -> int {
    ram := sys.ram_usage()
    println("CPUs: " + string(sys.cpu_count()))
    println("Platform: " + sys.platform() + "/" + sys.arch())
    println("RAM MB: " + string(ram["total_mb"]))
    return 0
}`,
  "std.platform": `#include <std.platform>

func main() -> int {
    println("OS: " + platform.system() + " " + platform.release())
    println("Machine: " + platform.machine())
    println("Node: " + platform.node())
    return 0
}`,
  "std.process": `#include <std.process>

func main() -> int {
    pid := process.get_pid()
    println("Current PID: " + string(pid))
    println("Exists: " + string(process.process_exists(pid)))
    res := process.exec_cmd("echo ulang-ok")
    println("Exit: " + string(res["exit_code"]))
    return 0
}`,
  "std.ring3": `#include <std.ring3>

func main() {
    println("PID: " + string(ring3.getpid()))
    println("CPUs: " + string(ring3.process_cpu_count()))
    println("cwd: " + ring3.get_working_dir())
    path := ring3.join_path(ring3.get_working_dir(), "ring3_demo.txt")
    _ := ring3.write_file(path, "hello from ring 3")
    println("read: " + ring3.read_file(path))
    ring3.sleep_ms(1)
}`,
  "std.mmap": `#include <std.mmap>

func main() -> int {
    reg := mmap.map_anonymous(4096, 3) // RW
    mmap.write_u64(reg, 987654321, 0)
    mmap.write_u8(reg, 42, 8)
    println("qword=" + string(mmap.read_u64(reg, 0)))
    println("byte=" + string(mmap.read_u8(reg, 8)))
    mmap.unmap(reg)
    return 0
}`,
  "std.libpath": `#include <std.libpath>

func main() -> int {
    p := libpath.new_path("docs/guide.md")
    println("File: " + libpath.filename(p))
    println("Stem: " + libpath.stem(p))
    println("Ext: " + libpath.extension(p))
    return 0
}`,
  "std.path": `#include <std.path>

func main() -> int {
    joined := path.join("src", "compiler", "main.upp")
    println("Joined: " + joined)
    println("Base: " + path.base(joined))
    println("Ext: " + path.ext(joined))
    return 0
}`,
  "std.errno": `#include <std.errno>

func main() -> int {
    println("EACCES(13): " + errno.strerror(13))
    println("ENOENT(2): " + errno.strerror(2))
    return 0
}`,
  "std.signal": `#include <std.signal>

func main() -> int {
    sig := signal.sigint()
    println("SIGINT code: " + string(sig))
    println("SIGTERM code: " + string(signal.sigterm()))
    return 0
}`,
  "std.stdlib": `#include <std.stdlib>

func main() -> int {
    println("abs(-42) = " + string(stdlib.abs(-42)))
    stdlib.srand(12345)
    println("rand() = " + string(stdlib.rand()))
    return 0
}`,
  "std.power": `#include <std.power>

func main() -> int {
    println("Source: " + power.power_source())
    println("Plugged: " + string(power.power_plugged()))
    bat := power.battery_status()
    println("Battery: " + string(bat["percent"]))
    return 0
}`,
  "std.devices": `#include <std.devices>

func main() -> int {
    devs := devices.list("")
    println("Devices found: " + string(len(devs)))
    return 0
}`,
  "std.win32": `#include <std.win32>

func main() -> int {
    println("Windows edition: " + win32.edition())
    svcs := win32.service_list()
    println("Services count: " + string(len(svcs)))
    return 0
}`,
  "std.cpu": `#include <std.cpu>

func kernel_panic(halt_now: bool) {
    if halt_now {
        cpu.ud2() // Raises #UD (0x0F 0x0B) on x86-64, nop on ARM64
    }
}

func kernel_main() {
    cpu.cli()
    eax := cpu.cpuid_eax(0, 0)
    println("Max CPUID leaf ready")
    _ := eax
    loop {
        cpu.hlt()
    }
}`,
  "std.io": `#include <std.io>

func kernel_main() {
    io.vga_clear()
    io.serial_putc(72) // 'H'
    io.serial_putc(105) // 'i'
    io.serial_putc(10)
    println("VGA + COM1 active")
}`,
  "std.idt": `#include <std.idt>

func setup_idt() {
    // Таблица по адресу 524288 (0x80000), IDTR по 524272
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
}`,
  "std.pic": `#include <std.pic>

func init_pic() {
    pic.remap(32, 40)   // IRQ0..15 -> 32..47
    pic.unmask_irq(0)   // Разрешить таймер
    pic.send_eoi(0)
}`,
  "std.pit": `#include <std.pit>

func init_timer() {
    pit.init(100) // 100 Гц (тик каждые 10 мс)
}`,
  "std.vga": `#include <std.vga>

func kernel_main() {
    attr := vga.make_color(15, 1) // Белый на синем
    vga.clear_screen(attr)
    vga.put_entry_at(85, attr, 0, 0) // 'U'
    vga.set_cursor(0, 1)
}`,
  "std.serial": `#include <std.serial>

func init_com1() {
    com1 := serial.open(1016, 115200) // 0x3F8
    serial.write_byte(com1, 79)       // 'O'
    serial.write_byte(com1, 75)       // 'K'
}`,
  "std.keyboard": `#include <std.keyboard>

func poll_key() -> int {
    if keyboard.has_key() {
        sc := keyboard.read_scancode()
        return keyboard.scancode_to_ascii(sc)
    }
    return 0
}`,
  "std.pci": `#include <std.pci>

func check_pci_host() {
    vid := pci.get_vendor_id(0, 0, 0)
    did := pci.get_device_id(0, 0, 0)
    println("PCI 0:0.0 vendor=" + string(vid) + " dev=" + string(did))
}`,
  "std.bitmap": `#include <std.bitmap>
#include <std.mem>

func main() -> int {
    bm := mem.alloc(8)
    defer mem.free(bm)
    mem.zero(bm, 8)
    bitmap.set_bit(bm, 0)
    bitmap.set_bit(bm, 1)
    println("Bit 0 set: " + string(bitmap.test_bit(bm, 0)))
    println("First free: " + string(bitmap.find_first_free(bm, 64)))
    return 0
}`,
  "std.fat32": `#include <std.fat32>
#include <std.mem>

func inspect_boot_sector(secAddr: int) {
    bpb := fat32.parse_bpb(secAddr)
    lba := fat32.cluster_to_lba(bpb, 2)
    println("Root cluster LBA: " + string(lba))
}`,
  "std.iso9660": `#include <std.iso9660>

func inspect_pvd(pvdAddr: int) {
    vd := iso9660.parse_pvd(pvdAddr)
    _ := vd
    println("ISO9660 PVD parsed")
}`,
  "std.elf_loader": `#include <std.elf_loader>

func inspect_elf(bufAddr: int) {
    hdr := elf_loader.parse_header(bufAddr)
    _ := hdr
    println("ELF64 header parsed")
}`,
  "std.ctype": `#include <std.ctype>

func main() -> int {
    println("is_digit('7'): " + string(ctype.is_digit(55)))
    println("is_alpha('A'): " + string(ctype.is_alpha(65)))
    println("to_lower('Z'): " + string(ctype.to_lower(90)))
    return 0
}`,
  "std.fmt": `#include <std.fmt>
#include <std.mem>
#include <std.string>

func main() -> int {
    buf := mem.alloc(16)
    defer mem.free(buf)
    fmt.format_hex64(buf, 0, 255)
    println("Hex64: " + string.from_bytes(buf, 16))
    return 0
}`,
  "std.unicodedata": `#include <std.unicodedata>

func main() -> int {
    println("Cat('A'): " + unicodedata.category(65))
    println("Digit('9'): " + string(unicodedata.digit(57, -1)))
    println("Printable(32): " + string(unicodedata.is_printable(32)))
    return 0
}`,
  "std.encoding": `#include <std.encoding>

func main() -> int {
    units := encoding.to_utf16("ULang++")
    println("UTF-16 units: " + string(len(units)))
    println("Decoded: " + encoding.from_utf16(units))
    return 0
}`,
  "std.regex": `#include <std.regex>

func main() -> int {
    text := "port=8080 timeout=3000"
    println("Has digits: " + string(regex.is_match("[0-9]+", text)))
    nums := regex.findall("[0-9]+", text)
    println("Found count: " + string(len(nums)))
    println(regex.sub("[0-9]+", "X", text))
    return 0
}`,
  "std.re": `#include <std.re>

func main() -> int {
    line := "user=alice id=42"
    println("Match: " + string(re.match("id=[0-9]+", line)))
    println("Found: " + string(re.find("[0-9]+", line)))
    println("Replaced: " + re.replace("[0-9]+", "99", line))
    return 0
}`,
  "std.json": `#include <std.json>

func main() -> int {
    keys := ["name", "version", "aot"]
    vals := [json.dumps_string("ULang++"), json.dumps_string("2.4.4"), json.dumps_bool(true)]
    raw := json.dumps_object(keys, vals)
    println(raw)
    println("Valid: " + string(json.validate(raw)))
    println("Name: " + json.get_field(raw, "name"))
    return 0
}`,
  "std.csv": `#include <std.csv>

func main() -> int {
    w := csv.new_writer()
    csv.writerow(w, ["id", "name"])
    csv.writerow(w, ["1", "Alice"])
    text := csv.dump(w)
    rows := csv.parse(text)
    println("Rows: " + string(len(rows)))
    return 0
}`,
  "std.ini": `#include <std.ini>

func main() -> int {
    conf := ini.parse_config("[db]\nhost = localhost\n")
    ini.set(conf, "db", "port", "5432")
    println("Host: " + ini.get(conf, "db", "host"))
    println(ini.dump(conf))
    return 0
}`,
  "std.xml": `#include <std.xml>

func main() -> int {
    doc := xml.parse("<app><server port=\\"8080\\"/></app>")
    srv := xml.find_child(doc, "server")
    println("Port: " + xml.get_attr(srv, "port"))
    return 0
}`,
  "std.html": `#include <std.html>

func main() -> int {
    esc := html.escape("<b>\\"A & B\\"</b>")
    println("Escaped: " + esc)
    println("Unescaped: " + html.unescape(esc))
    return 0
}`,
  "std.marshal": `#include <std.marshal>
#include <std.mem>

func main() -> int {
    buf := mem.alloc(16)
    defer mem.free(buf)
    marshal.dump_int64(424242, buf)
    println("Loaded: " + string(marshal.load_int64(buf)))
    return 0
}`,
  "std.base64": `#include <std.base64>

func main() -> int {
    enc := base64.encode("ULang++ 2.4.4")
    dec := base64.decode(enc)
    println("Encoded: " + enc)
    println("Decoded: " + dec)
    return 0
}`,
  "std.bytes": `#include <std.bytes>

func main() -> int {
    b := bytes.new_buffer(32)
    bytes.push_str(b, "UPP")
    bytes.push_byte(b, 1)
    bytes.push_u32_be(b, 2048)
    println("Hex: " + bytes.to_hex(b))
    bytes.free_buffer(b)
    return 0
}`,
  "std.endian": `#include <std.endian>

func main() -> int {
    net16 := endian.htons(8080)
    host16 := endian.ntohs(net16)
    println("htons(8080)=" + string(net16) + " ntohs=" + string(host16))
    return 0
}`,
  "std.hmac": `#include <std.hmac>

func main() -> int {
    sig := hmac.digest("api-secret", "payload-123")
    ok := hmac.verify("api-secret", "payload-123", sig)
    println("HMAC verified: " + string(ok))
    return 0
}`,
  "std.secrets": `#include <std.secrets>

func main() -> int {
    tok := secrets.token_hex(16)
    urlTok := secrets.token_urlsafe(16)
    println("Hex token: " + tok)
    println("Same: " + string(secrets.compare_digest(tok, tok)))
    println("URL token len: " + string(len(urlTok)))
    return 0
}`,
  "std.uuid": `#include <std.uuid>

func main() -> int {
    id1 := uuid.v4_string()
    id2 := uuid.to_string(uuid.v4())
    println("UUID 1: " + id1)
    println("UUID 2: " + id2)
    return 0
}`,
  "std.net": `#include <std.net>

func main() -> int {
    srv := net.tcp_socket()
    net.set_reuse_addr(srv, true)
    net.bind(srv, 0)
    port := net.local_port(srv)
    net.listen(srv, 4)

    cli := net.tcp_socket()
    net.connect(cli, "127.0.0.1", port)
    peer := net.accept(srv)
    net.send_str(cli, "HELLO")
    println("Got: " + net.recv_str(peer, 32))
    net.close(cli)
    net.close(peer)
    net.close(srv)
    return 0
}`,
  "std.socket": `#include <std.socket>
#include <std.net>

func main() -> int {
    ip := socket.resolve("localhost")
    println("Resolved localhost: " + ip)
    s := socket.socket(2, 1) // AF_INET, SOCK_STREAM
    net.close(s)
    return 0
}`,
  "std.http": `#include <std.http>

func main() -> int {
    raw := "GET /status HTTP/1.1\r\nHost: localhost\r\n\r\n"
    req := http.parse_request(raw)
    resp := http.build_response(200, "OK", "text/plain", "ready")
    println("Method: " + req.method + " Path: " + req.path)
    println("Response len: " + string(len(resp)))
    return 0
}`,
  "std.ssl": `#include <std.ssl>

func main() -> int {
    ctx := ssl.create_default_context()
    println("SSL verify_mode: " + string(ctx.verify_mode))
    return 0
}`,
  "std.urllib2": `#include <std.urllib2>

func main() -> int {
    q := urllib2.quote("hello world & ulang++")
    parts := urllib2.parse_url("https://example.com:8443/api/v1?x=1")
    println("Quoted: " + q)
    println("Host: " + parts.host + " Path: " + parts.path)
    return 0
}`,
  "std.email": `#include <std.email>

func main() -> int {
    msg := email.new_message("bot@example.com", "dev@example.com", "Build OK", "All 92 tests passed.")
    raw := email.as_string(msg)
    println("MIME length: " + string(len(raw)))
    return 0
}`,
  "std.netrc": `#include <std.netrc>

func main() -> int {
    entries := netrc.parse("machine api.local login admin password secret\n")
    println("Entries: " + string(len(entries)))
    return 0
}`,
  "std.ethernet": `#include <std.ethernet>

func main() -> int {
    pkt := [255, 255, 255, 255, 255, 255, 0, 17, 34, 51, 68, 85, 8, 0]
    hdr := ethernet.parse_header(pkt)
    println("EtherType == IPv4: " + string(hdr.ethertype == ethernet.ethertype_ipv4()))
    println("Src MAC: " + ethernet.format_mac([0, 17, 34, 51, 68, 85]))
    return 0
}`,
  "std.arp": `#include <std.arp>

func main() -> int {
    println("ARP Request code: " + string(arp.arp_request()))
    println("ARP Reply code: " + string(arp.arp_reply()))
    return 0
}`,
  "std.icmp": `#include <std.icmp>

func main() -> int {
    pkt := [8, 0, 0, 0, 0, 1, 0, 2]
    hdr := icmp.parse(pkt, 0)
    println("Is Echo Request: " + string(hdr.msg_type == icmp.echo_request()))
    return 0
}`,
  "std.fs": `#include <std.fs>

func main() -> int {
    fs.write_text("fs_doc_tmp.txt", "line1\nline2\n")
    lines := fs.read_lines("fs_doc_tmp.txt")
    println("Lines: " + string(len(lines)))
    fs.remove_file("fs_doc_tmp.txt")
    return 0
}`,
  "std.files": `#include <std.files>

func main() -> int {
    files.write_text("files_tmp.txt", "hello files")
    println("Size: " + string(files.size("files_tmp.txt")))
    println("Body: " + files.read_text("files_tmp.txt"))
    files.remove("files_tmp.txt")
    return 0
}`,
  "std.tempfile": `#include <std.tempfile>

func main() -> int {
    dir := tempfile.gettempdir()
    name := tempfile.mktemp(".log")
    println("Temp dir: " + dir)
    println("Temp path: " + name)
    return 0
}`,
  "std.glob": `#include <std.glob>

func main() -> int {
    paths := ["main.upp", "notes.txt", "test_ir.cpp", "util.upp"]
    upps := glob.filter(paths, "*.upp")
    println("Matched .upp: " + string(len(upps)))
    return 0
}`,
  "std.grep": `#include <std.grep>

func main() -> int {
    lines := ["INFO boot", "ERROR disk full", "INFO ok", "ERROR timeout"]
    errs := grep.filter_lines(lines, "ERROR")
    println("Errors: " + string(len(errs)))
    return 0
}`,
  "std.zlib": `#include <std.zlib>

func main() -> int {
    src := "ULang++ zlib compression test ULang++ zlib compression test!"
    z := zlib.compress_str(src)
    out := zlib.decompress_str(z, 256)
    println("Original=" + string(len(src)) + " Compressed=" + string(len(z)))
    println("Roundtrip OK: " + string(out == src))
    return 0
}`,
  "std.gzip": `#include <std.gzip>

func main() -> int {
    src := "ULang++ gzip stream payload ULang++ gzip stream payload!"
    gz := gzip.compress_str(src)
    out := gzip.decompress_str(gz, 256)
    println("Gzip size: " + string(len(gz)) + " OK=" + string(out == src))
    return 0
}`,
  "std.zipfile": `#include <std.zipfile>
#include <std.fs>

func main() -> int {
    zipfile.add_file("demo_doc.zip", "hello.txt", "Hello from Zip!")
    arch := zipfile.open("demo_doc.zip")
    zipfile.extract_all(arch, "demo_zip_out")
    println(fs.read_text("demo_zip_out/hello.txt"))
    fs.remove_file("demo_zip_out/hello.txt")
    fs.remove_dir("demo_zip_out")
    fs.remove_file("demo_doc.zip")
    return 0
}`,
  "std.tarfile": `#include <std.tarfile>
#include <std.fs>

func main() -> int {
    tarfile.add_file("demo_doc.tar", "readme.txt", "Hello TAR!")
    tarfile.extract_all("demo_doc.tar", "demo_tar_out")
    println(fs.read_text("demo_tar_out/readme.txt"))
    fs.remove_file("demo_tar_out/readme.txt")
    fs.remove_dir("demo_tar_out")
    fs.remove_file("demo_doc.tar")
    return 0
}`,
  "std.bz2": `#include <std.bz2>

func main() -> int {
    comp := bz2.compress("sample bz2 payload")
    rest := bz2.decompress(comp)
    println("Roundtrip OK: " + string(rest == "sample bz2 payload"))
    return 0
}`,
  "std.lzma": `#include <std.lzma>

func main() -> int {
    comp := lzma.compress("sample lzma payload")
    rest := lzma.decompress(comp)
    println("Roundtrip OK: " + string(rest == "sample lzma payload"))
    return 0
}`,
  "std.zstd": `#include <std.zstd>

func main() -> int {
    comp := zstd.compress("sample zstd payload")
    rest := zstd.decompress(comp)
    println("Roundtrip OK: " + string(rest == "sample zstd payload"))
    return 0
}`,
  "std.archive": `#include <std.archive>
#include <std.io>

func main() -> int {
    io.make_dir("arc_src")
    io.write_file("arc_src/a.txt", "archive data")
    archive.zip_create("arc_src", "arc.zip")
    println("Entries: " + string(len(archive.list("arc.zip"))))
    io.delete_file("arc.zip")
    io.delete_file("arc_src/a.txt")
    io.delete_file("arc_src")
    return 0
}`,
  "std.threading": `#include <std.threading>

func worker(x: int) -> int {
    return x * 3
}

func main() -> int {
    fnPtr := worker
    t := threading.spawn(fnPtr, 14)
    res := threading.join_thread(t)
    println("Thread result: " + string(res))
    return 0
}`,
  "std.asyncio": `#include <std.asyncio>

func task_fn(v: int) -> int {
    asyncio.sleep_ms(5)
    return v + 10
}

func main() -> int {
    fnPtr := task_fn
    fut := asyncio.spawn(fnPtr, 32)
    println("Await: " + string(asyncio.await_task(fut)))
    return 0
}`,
  "std.multiprocessing": `#include <std.multiprocessing>

func main() -> int {
    println("CPUs: " + string(multiprocessing.cpu_count()))
    res := multiprocessing.exec_capture("echo child-ok")
    println("Exit code: " + string(res.exit_code))
    return 0
}`,
  "std.sched": `#include <std.sched>

func main() -> int {
    s := sched.new_scheduler()
    sched.schedule(s, 100, 2, 10)
    sched.schedule(s, 50, 1, 20)
    println("Pending: " + string(sched.pending_count(s)))
    println("Next ID: " + string(sched.next_event(s)))
    return 0
}`,
  "std.sqlite3": `#include <std.sqlite3>

func main() -> int {
    db := sqlite3.open_db(":memory:")
    sqlite3.exec_sql(db, "CREATE TABLE items (id INTEGER PRIMARY KEY, name TEXT);")
    sqlite3.exec_sql(db, "INSERT INTO items (name) VALUES ('cpu');")
    rows := sqlite3.query_rows(db, "SELECT id, name FROM items;")
    println("Rows: " + string(len(rows)))
    sqlite3.close_db(db)
    return 0
}`,
  "std.db": `#include <std.db>

func main() -> int {
    conn := db.sqlite(":memory:")
    conn.exec("CREATE TABLE kv (k TEXT, v INT);")
    conn.exec("INSERT INTO kv VALUES (?, ?);", "port", 8080)
    row := conn.query_row("SELECT v FROM kv WHERE k = ?;", "port")
    println("Port: " + string(row["v"]))
    conn.close()
    return 0
}`,
  "std.heap": `#include <std.heap>

func main() -> int {
    h := heap.new_heap(8)
    heap.push_val(h, 40)
    heap.push_val(h, 10)
    heap.push_val(h, 25)
    println("Min: " + string(heap.pop_val(h)))
    println("Next: " + string(heap.peek(h)))
    return 0
}`,
  "std.queue": `#include <std.queue>

func main() -> int {
    q := queue.new_queue()
    queue.push_item(q, "first")
    queue.push_item(q, "second")
    println("Pop: " + string(queue.pop_item(q)))
    println("Len: " + string(queue.length(q)))
    return 0
}`,
  "std.rbtree": `#include <std.rbtree>

func main() -> int {
    t := rbtree.new_tree()
    rbtree.insert(t, 50, 500)
    rbtree.insert(t, 10, 100)
    println("Contains 10: " + string(rbtree.contains(t, 10)))
    println("Find 50: " + string(rbtree.find(t, 50, -1)))
    return 0
}`,
  "std.ringbuf": `#include <std.ringbuf>

func main() -> int {
    rb := ringbuf.new_ringbuf(4)
    println("Empty: " + string(ringbuf.is_empty(rb)))
    idx := ringbuf.push_head(rb)
    println("Pushed slot: " + string(idx))
    println("Popped slot: " + string(ringbuf.pop_tail(rb)))
    return 0
}`,
  "std.cache": `#include <std.cache>

func main() -> int {
    c := cache.new_cache(16)
    cache.put(c, "token", "abc-123")
    println("Has token: " + string(cache.has(c, "token")))
    println("Val: " + string(cache.get(c, "token", "")))
    return 0
}`,
  "std.itertools": `#include <std.itertools>

func main() -> int {
    seq := itertools.range_step(0, 10, 2)
    acc := itertools.accumulate(seq)
    println("Step len: " + string(len(seq)))
    println("Last acc: " + string(acc[len(acc) - 1]))
    return 0
}`,
  "std.functools": `#include <std.functools>

func main() -> int {
    nums := [2, 3, 4]
    println("Sum: " + string(functools.reduce_sum(nums, 0)))
    println("Mul: " + string(functools.reduce_mul(nums, 1)))
    return 0
}`,
  "std.list / std.map": `func main() -> int {
    xs := [3, 1, 2]
    push(xs, 4)
    println("Len: " + string(len(xs)))
    m: map[string, int] = {"a": 10, "b": 20}
    println("Keys: " + string(len(keys(m))))
    return 0
}`,
  "std.math": `#include <std.math>

func main() -> int {
    r := 3.0
    println("PI * r^2 = " + string(math.PI * r * r))
    println("sqrt(81) = " + string(math.sqrt(81.0)))
    println("floor(3.9) = " + string(math.floor(3.9)))
    return 0
}`,
  "std.fractions": `#include <std.fractions>

func main() -> int {
    a := fractions.new(1, 4)
    b := fractions.new(1, 2)
    s := fractions.add(a, b)
    println("1/4 + 1/2 = " + fractions.to_string(s))
    return 0
}`,
  "std.statistics": `#include <std.statistics>

func main() -> int {
    data: list[float] = [10.0, 20.0, 30.0, 40.0]
    println("Mean: " + string(statistics.mean(data)))
    println("Median: " + string(statistics.median(data)))
    println("Stdev: " + string(statistics.stdev(data)))
    return 0
}`,
  "std.numulang": `#include <std.numulang>

func main() -> int {
    a := numulang.ones(3)
    b := numulang.mul(a, 2.5)
    println("Dot: " + string(numulang.dot(a, b)))
    println("Sum: " + string(numulang.sum(b)))
    return 0
}`,
  "std.random": `#include <std.random>

func main() -> int {
    random.seed(42)
    println("Roll 1..6: " + string(random.randint(1, 6)))
    println("Float: " + string(random.random()))
    return 0
}`,
  "std.time": `#include <std.time>

func main() -> int {
    t0 := time.monotonic_ms()
    time.sleep_ms(20)
    dt := time.monotonic_ms() - t0
    println("Elapsed ms: " + string(dt))
    println("Fmt: " + time.format_duration(3665))
    return 0
}`,
  "std.datetime": `#include <std.datetime>

func main() -> int {
    now := datetime.now_utc()
    println("ISO 8601: " + datetime.to_iso8601(now))
    println("2024 leap: " + string(datetime.is_leap_year(2024)))
    return 0
}`,
  "std.argparse": `#include <std.argparse>

func main() -> int {
    p := argparse.parse_args(["app", "--verbose", "--out=build.log", "src.upp"])
    println("Verbose: " + string(argparse.has_flag(p, "verbose")))
    println("Out: " + argparse.get_option(p, "out", "stdout"))
    println("Input: " + argparse.positional_at(p, 0))
    return 0
}`,
  "std.cli": `#include <std.cli>

func main() -> int {
    println(cli.color("green", "[OK]") + " Сборка завершена")
    println(cli.progress_bar(4, 5, 20, "Прогресс:"))
    return 0
}`,
  "std.logging": `#include <std.logging>

func main() -> int {
    logging.set_level(20) // INFO
    logging.debug("Эта строка отфильтруется")
    logging.info("Сервис запущен")
    logging.warning("Низкий заряд кэша")
    return 0
}`,
  "std.testing": `#include <std.testing>

func main() -> int {
    testing.reset()
    testing.assert_eq("add", 2 + 2, 4)
    testing.assert_eq_str("str", "U" + "++", "U++")
    testing.assert_contains("sub", "ULang++ 2.4.4", "2.4.4")
    return testing.summary()
}`,
  "std.curses": `#include <std.curses>

func draw_banner() {
    curses.initscr()
    curses.move(1, 2)
    curses.addstr("ULang++ Console UI")
    curses.endwin()
}`,
  "std.colorsys": `#include <std.colorsys>

func main() -> int {
    hsv := colorsys.rgb_to_hsv(1.0, 0.5, 0.0)
    rgb := colorsys.hsv_to_rgb(hsv.h, hsv.s, hsv.v)
    println("H=" + string(hsv.h) + " R=" + string(rgb.r))
    return 0
}`,
  "std.wave": `#include <std.wave>
#include <std.mem>

func main() -> int {
    hdr := mem.alloc(44)
    defer mem.free(hdr)
    wave.write_header(hdr, 44100, 2, 16, 44100 * 4)
    println("RIFF magic byte 0: " + string(mem.read_u8(hdr, 0))) // 82 ('R')
    return 0
}`
};
