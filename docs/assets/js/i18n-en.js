// ULang++ 2.4.4 — Full English translation overlay for stdlib, stdlib examples, and program examples
window.ULANG_I18N_EN = {
  stdlib: {
    "std.mem": {
      desc: "Low-level memory management: thread-safe first-fit free-list heap allocator with automatic block coalescing/splitting and OS arena growth (VirtualAlloc / mmap), plus direct linear and MMIO memory read/write primitives.",
      notes: "In the native runtime, allocated block sizes are 16-byte aligned; blocks >= 32 bytes can be split on reuse. Always pair allocations with mem.free() or defer mem.free(ptr).",
      docs: [
        "Allocates size bytes on the heap and returns a 64-bit address (or 0 on invalid size / OOM)",
        "Resizes a previously allocated block (builtin)",
        "Returns a block to the heap free list (ptr == 0 is safely ignored)",
        "Zero-fills size bytes starting at addr",
        "Fills memory range with byteVal",
        "Copies size bytes from src to dst",
        "Checks whether pointer equals null (0)",
        "Returns a pointer to the string's raw byte buffer",
        "Reads an unsigned 8-bit byte at addr + offset",
        "Reads an unsigned 16-bit word (little-endian)",
        "Reads an unsigned 32-bit double word",
        "Reads a 64-bit word",
        "Reads a signed 8-bit integer",
        "Reads a signed 16-bit integer",
        "Reads a signed 32-bit integer",
        "Reads a signed 64-bit integer",
        "Reads a 64-bit IEEE 754 float",
        "Writes an 8-bit value (in std.mem builtin: 2nd arg is val, 3rd is offset)",
        "Writes a 16-bit value",
        "Writes a 32-bit value",
        "Writes a 64-bit value",
        "Writes a 64-bit float"
      ]
    },
    "std.os": {
      desc: "Cross-platform operating system interface: environment variables, current working directory management, basic file/directory operations, process PID, and immediate exit.",
      docs: [
        "Reads environment variable k (empty string if unset)",
        "Sets environment variable k = v",
        "Returns the current working directory of the process",
        "Changes the current working directory (0 on success)",
        "Deletes the file at path",
        "Creates a directory",
        "Lists entry names in directory",
        "Checks whether path is a regular file",
        "Checks whether path is a directory",
        "Checks whether path exists on the filesystem",
        "Returns the current process ID (PID)",
        "Terminates the process with exit code"
      ]
    },
    "std.environ": {
      desc: "Minimalist environment variable wrapper with default fallback value support.",
      docs: [
        "Reads environment variable name",
        "Reads environment variable name or returns default_val if empty",
        "Sets the value of an environment variable"
      ]
    },
    "std.env": {
      desc: "Builtin environment module: reading/writing all variables, managing system and user PATH, platform and home directory detection.",
      docs: [
        "Gets environment variable value",
        "Sets environment variable",
        "Removes environment variable",
        "Map of all environment variables",
        "Expands $VAR / %VAR% placeholders",
        "List of directories from PATH",
        "User and system PATH values",
        "Appends/prepends a directory to PATH",
        "Manages PATH entries",
        "Home and working directories",
        "Hostname and current username",
        "Operating system detection",
        "Searches for an executable in PATH"
      ]
    },
    "std.system": {
      desc: "High-level file and system utilities built on std.fs: recursive directory creation/removal, tree walk, and binary lookup in PATH.",
      docs: [
        "Copies file src to dst",
        "Moves or renames a file",
        "Removes a file",
        "Recursively creates directory tree (mkdir -p)",
        "Recursively removes a directory and all its contents",
        "Lists directory entries",
        "Recursively lists all files in subtree dir",
        "Searches PATH for executable cmd"
      ]
    },
    "std.sys": {
      desc: "System monitoring: CPU info, physical/virtual memory statistics, disks, processes, network interfaces, and current user details.",
      docs: [
        "Architecture and OS name",
        "Number of logical CPU cores",
        "System uptime in seconds and boot timestamp",
        "RAM usage (total_mb, free_mb, percent_used)",
        "Detailed virtual memory statistics",
        "Used and free disk space",
        "List of mounted partitions",
        "System load average",
        "Network interfaces and addresses",
        "List of running processes",
        "Details for a specific process",
        "Current user, host, and administrator status"
      ]
    },
    "std.platform": {
      desc: "Platform, architecture, OS distribution, and supported runtime capabilities metadata.",
      docs: [
        "OS name and version",
        "Hardware platform and node hostname",
        "POSIX uname-style system information tuple",
        "CPU bitness and executable format",
        "Linux distribution metadata",
        "Windows version metadata",
        "Summary information and supported capabilities",
        "Checks whether capability name is supported"
      ]
    },
    "std.process": {
      desc: "Process management and child command execution.",
      docs: [
        "Number of available CPU cores",
        "Current and parent process IDs",
        "Runs command and captures exit code and output",
        "Starts command in the background and returns PID",
        "Checks whether process pid exists",
        "Forcefully terminates a process",
        "Sends a signal to a process",
        "Memory consumption and uptime of a process"
      ]
    },
    "std.ring3": {
      desc: "User-mode (Ring 3) interface: a unified facade over std.env, std.fs, std.process, std.multiprocessing, std.threading, and std.time for process, thread, environment, and file operations.",
      docs: [
        "PID of the current process",
        "Terminates the process with the given exit code",
        "Reads and sets environment variables",
        "Current working directory",
        "Checks path existence and type",
        "Lists directory entry names",
        "File size in bytes",
        "Joins and splits paths",
        "Reads and writes a text file",
        "Sleep and monotonic uptime",
        "Current thread ID and thread yield",
        "Spawns, joins, and checks a thread",
        "Spawns and manages a child process",
        "Number of available CPU cores"
      ]
    },
    "std.udll": {
      desc: "Dynamic loading of native shared libraries (.dll on Windows, .so on Linux) and runtime symbol address resolution.",
      docs: [
        "Loads a shared library by name or path",
        "Checks whether the library loaded successfully",
        "Unloads the library (FreeLibrary / dlclose)",
        "Resolves exported symbol/function address by name",
        "Checks that the resolved symbol address is non-zero"
      ]
    },
    "std.mmap": {
      desc: "Anonymous OS virtual memory page mapping (VirtualAlloc / mmap) with protection flags (RW / RWX) and direct byte/64-bit word access.",
      docs: [
        "Allocates an anonymous memory region of length bytes (prot: 3=RW, 7=RWX)",
        "Unmaps/frees a mapped memory region",
        "Reads a byte at offset",
        "Writes a byte at offset",
        "Reads a 64-bit word",
        "Writes a 64-bit word"
      ]
    },
    "std.libpath": {
      desc: "Object-oriented filesystem path manipulation modeled after Python pathlib.",
      docs: [
        "Creates a Path object from a string",
        "Converts Path back to string",
        "Checks whether path exists",
        "Checks whether path is a file",
        "Checks whether path is a directory",
        "Returns the absolute path",
        "Returns the parent directory",
        "Filename including extension",
        "File extension (with dot)",
        "Filename stem without extension",
        "Joins a child path segment",
        "Reads entire file as UTF-8 text",
        "Writes text to file",
        "Lists directory contents",
        "Creates directory and all missing parents"
      ]
    },
    "std.path": {
      desc: "Functional filesystem path operations modeled after Go path/filepath.",
      docs: [
        "Absolute and normalized path",
        "Last segment (base) and parent directory",
        "File extension and stem",
        "Whether path is absolute",
        "Joins path segments",
        "Relative path from base to target",
        "OS path and PATH list separators",
        "Splits path into parts",
        "Slash conversion, glob matching, and command lookup"
      ]
    },
    "std.errno": {
      desc: "Decodes numeric OS error codes (POSIX errno) into human-readable messages.",
      docs: [
        "Returns human-readable error message for code err"
      ]
    },
    "std.signal": {
      desc: "Standard POSIX signal numbers, handler registration, and raising signals in the current process.",
      docs: [
        "Constants SIGHUP (1), SIGINT (2), SIGQUIT (3)",
        "Constants SIGILL (4), SIGABRT (6), SIGFPE (8)",
        "Constants SIGKILL (9), SIGSEGV (11), SIGTERM (15)",
        "Registers a handler for signal sig",
        "Sends signal sig to the current process"
      ]
    },
    "std.stdlib": {
      desc: "Core C-compatible utilities: integer absolute value, C-string integer parsing, and LCG pseudo-random generator rand/srand.",
      docs: [
        "Absolute value of an integer",
        "Parses a null-terminated ASCII string at addr into int",
        "Next pseudo-random integer (LCG)",
        "Initializes seed for rand()"
      ]
    },
    "std.power": {
      desc: "System power management, battery status polling, and CPU thermal sensor readings.",
      docs: [
        "Battery state and specifications",
        "Whether AC power is connected",
        "Thermal sensor readings",
        "OS power state control"
      ]
    },
    "std.devices": {
      desc: "Enumerates attached OS hardware devices and watches device attach/detach events.",
      docs: [
        "List of devices (with optional class filter)",
        "Detailed metadata for a device",
        "Watches device events"
      ]
    },
    "std.win32": {
      desc: "Windows OS integration: system registry, Windows services, WMI queries, and Windows edition/version detection.",
      docs: [
        "Windows version and edition info",
        "Opens a registry key",
        "Reads a registry value",
        "Writes a registry value",
        "Enumerates subkeys and closes handles",
        "Lists and queries Windows services",
        "Starts and stops Windows services",
        "Executes WMI queries"
      ]
    },
    "std.cpu": {
      desc: "Ring-0 CPU intrinsics for x86-64 and ARM64: interrupt control, port I/O, CR0-CR4 and EL1 control registers, MSR, CPUID, GDT/IDT/TSS tables, syscalls, ud2 trap, and atomic operations.",
      docs: [
        "Disable/enable interrupts, halt CPU, spinlock pause hint, ud2 instruction (0x0F 0x0B #UD on x86-64, nop on ARM64)",
        "Reads 8/16/32-bit I/O port",
        "Writes to an I/O port",
        "Reads x86-64 control registers",
        "Writes x86-64 control registers",
        "Flushes TLB entry for virtual address addr",
        "Reads and writes Model-Specific Registers (MSR)",
        "Executes CPUID instruction",
        "Loads GDTR, IDTR, and Task Register",
        "Interrupt return, GS swap, syscall return, and TSC timestamp counter",
        "Transitions from Ring-0 to Ring-3 via iretq",
        "Atomic operations on 64-bit words",
        "Direct system call invocation (x86-64 / ARM64)",
        "ARM64 memory barriers and event wait hints",
        "AArch64 kernel-level system registers"
      ]
    },
    "std.io": {
      desc: "In bare-metal mode provides COM1 serial output (port 0x3F8) and VGA text buffer (0xB8000). In hosted mode builtin `io` provides file streams, locks, and permissions.",
      docs: [
        "Sends a single ASCII byte to COM1 (0x3F8)",
        "Sends string at strAddr to COM1",
        "Prints an integer to COM1",
        "Clears the 80x25 VGA text screen",
        "Writes a character cell to VGA memory",
        "Writes a string to the VGA buffer",
        "User-space file I/O operations"
      ]
    },
    "std.idt": {
      desc: "Constructs x86-64 Interrupt Descriptor Table (IDT) gates and loads IDTR.",
      docs: [
        "Builds a 16-byte interrupt gate descriptor",
        "Writes descriptor into the table by vector index",
        "Writes an interrupt gate directly to memory (without struct copy)",
        "Fills the 10-byte IDTR structure (limit + base)",
        "Executes lidt instruction",
        "Executes iret instruction"
      ]
    },
    "std.pic": {
      desc: "Intel 8259 Programmable Interrupt Controller driver (master and slave PICs).",
      docs: [
        "Remaps hardware IRQ vectors (typically 32 and 40 to avoid CPU exceptions)",
        "Sends End-Of-Interrupt (0x20) signal for irq",
        "Masks (disables) IRQ line irq",
        "Unmasks (enables) IRQ line irq"
      ]
    },
    "std.pit": {
      desc: "Initializes the 8253/8254 Programmable Interval Timer (1,193,182 Hz base clock).",
      docs: [
        "Programs PIT channel 0 in square-wave rate generator mode at freqHz Hz"
      ]
    },
    "std.vga": {
      desc: "VGA 80x25 text-mode driver (linear framebuffer at 0xB8000 and CRTC cursor ports 0x3D4/0x3D5).",
      docs: [
        "Packs 8-bit VGA color attribute (foreground 0..15, background 0..15)",
        "Moves the hardware cursor to (row, col)",
        "Writes character and color attribute to screen cell",
        "Clears the entire screen with the specified attribute"
      ]
    },
    "std.serial": {
      desc: "16550 UART serial port driver for kernel debugging and I/O over COM1-COM4.",
      docs: [
        "Initializes UART (e.g. port=1016 / 0x3F8, baud=115200)",
        "Waits for transmitter ready and sends byte b",
        "Waits for incoming data and reads a byte"
      ]
    },
    "std.keyboard": {
      desc: "i8042 PS/2 keyboard controller access (ports 0x60/0x64) and Set-1 scancode decoding.",
      docs: [
        "Checks output buffer ready flag (port 0x64)",
        "Reads raw scancode from data port 0x60",
        "Translates Set-1 make scancode to ASCII (or 0)"
      ]
    },
    "std.pci": {
      desc: "PCI Configuration Space Mechanism #1 probing via ports 0xCF8 and 0xCFC.",
      docs: [
        "Reads a 32-bit PCI configuration register",
        "Returns 16-bit Vendor ID (0xFFFF if no device)",
        "Returns 16-bit Device ID"
      ]
    },
    "std.bitmap": {
      desc: "Bitset / bitmap helper for physical page allocators (PMM) and free block tracking.",
      docs: [
        "Tests state of bit bitIndex",
        "Sets bit bitIndex to 1",
        "Clears bit bitIndex to 0",
        "Finds index of first zero bit (or -1)"
      ]
    },
    "std.fat32": {
      desc: "FAT32 boot sector (BIOS Parameter Block) parser and cluster-to-LBA offset calculator.",
      docs: [
        "Parses 512-byte BPB sector into a struct",
        "Calculates starting LBA sector for cluster"
      ]
    },
    "std.iso9660": {
      desc: "ISO 9660 (CD-ROM) image header decoder for OS bootloaders.",
      docs: [
        "Parses Primary Volume Descriptor (sector 16)"
      ]
    },
    "std.elf_loader": {
      desc: "Reads and validates ELF64 executable headers in kernel memory.",
      docs: [
        "Parses ELF64 header (magic, type, machine, entry point, phoff)"
      ]
    },
    "std.string": {
      desc: "Complete compiler string manipulation suite (search, split, join, trim, case, byte-buffer conversions) plus C-level pointer helpers from std/string.upp.",
      docs: [
        "String length in bytes",
        "Copies len bytes from ptr into a new string (O(n), safe for null/0)",
        "Character from Unicode code point and code point at index",
        "Extracts character or substring",
        "Splits string by separator, lines, whitespace, or runes",
        "Linear join of string list with separator sep",
        "Substring search and occurrence count",
        "Replace, reverse, repeat, and formatting",
        "Case conversion",
        "Whitespace/prefix trimming and padding",
        "Character-class string predicates",
        "Low-level operations over raw memory addresses"
      ]
    },
    "std.ctype": {
      desc: "ASCII character classification by numeric code point and case conversion.",
      docs: [
        "Whether character is digit 0-9",
        "Whether character is ASCII letter A-Z / a-z",
        "Alphanumeric check",
        "Whitespace check (space, tab, \\r, \\n)",
        "Case predicate",
        "Case conversion"
      ]
    },
    "std.fmt": {
      desc: "Zero-allocation 64-bit hexadecimal formatting directly into a memory buffer (ideal for kernels).",
      docs: [
        "Writes a single hex digit (0-15) at offset",
        "Writes 16 hex digits of val into bufAddr + offset"
      ]
    },
    "std.unicodedata": {
      desc: "Basic Unicode character properties by code point.",
      docs: [
        "Unicode general category (Lu, Ll, Nd, Zs, etc.)",
        "Decimal digit numeric value or default_val",
        "Whether character is printable",
        "Character Unicode name string"
      ]
    },
    "std.encoding": {
      desc: "Text encoding, decoding, and encoding detection including UTF-16.",
      docs: [
        "Encodes string into target encoding",
        "Decodes string from encoding",
        "Detects likely text encoding",
        "UTF-8 <-> UTF-16 code unit conversion",
        "List of supported encodings"
      ]
    },
    "std.regex": {
      desc: "Pure ULang++ regular expressions: matching, position search, extracting all matches, and replacement.",
      docs: [
        "Checks whether pattern matches anywhere in text",
        "Index of first match or -1",
        "List of all non-overlapping matches",
        "Replaces all occurrences of pattern with repl"
      ]
    },
    "std.re": {
      desc: "Builtin compiler regular expression module (also aliased as std.regex in builtin signatures) with capture group support.",
      docs: [
        "Tests pattern match",
        "First match or null",
        "All matches",
        "Capture groups of first match",
        "Capture groups of all matches",
        "Regex replacement",
        "Splits string by regex",
        "Escapes regex metacharacters"
      ]
    },
    "std.json": {
      desc: "JSON serialization and parsing: string escaping, building JSON objects/arrays, field extraction, validation, and dotted JSON queries.",
      docs: [
        "Escapes special string characters for JSON",
        "Serializes string with quotes",
        "Number and boolean serialization",
        "Builds JSON array from encoded elements",
        "Builds JSON object from key and value lists",
        "Extracts top-level field value by key",
        "Validates JSON syntax",
        "High-level parse and JSON query functions"
      ]
    },
    "std.csv": {
      desc: "RFC-compliant CSV parser and writer (escaped quotes, streaming Reader, Writer, and header-to-map parsing).",
      docs: [
        "Creates a streaming CSV Reader from text",
        "Whether more rows remain",
        "Reads the next row of cells",
        "Reads all rows into a 2D matrix",
        "Creates a CSV Writer buffer",
        "Writes a row of cells with automatic escaping",
        "Returns final CSV string",
        "Parses CSV with header row into list of maps"
      ]
    },
    "std.ini": {
      desc: "Parses, modifies, and serializes sectioned INI configuration files.",
      docs: [
        "Parses INI text into mutable Config object",
        "Reads key value in section",
        "Checks key existence",
        "Sets or updates key in section",
        "Serializes Config back to INI string",
        "Quick parse into nested map"
      ]
    },
    "std.xml": {
      desc: "Tree-based XML parser supporting attributes, nested tags, child lookup, and serialization.",
      docs: [
        "Parses XML string and returns root element",
        "Returns attribute value for key",
        "Finds first child element matching tag_name",
        "Serializes element and subtree back to XML"
      ]
    },
    "std.html": {
      desc: "HTML entity escaping and unescaping for safe templates and output.",
      docs: [
        "Escapes &, <, >, \", ' into HTML entities",
        "Decodes &lt;, &gt;, &amp;, &quot;, &#39; entities"
      ]
    },
    "std.marshal": {
      desc: "Binary serialization of 32-bit and 64-bit integers directly in memory.",
      docs: [
        "Writes 64-bit integer to dstAddr",
        "Reads 64-bit integer from srcAddr",
        "Writes 32-bit integer",
        "Reads 32-bit integer"
      ]
    },
    "std.base64": {
      desc: "Standard and URL-safe Base64 encoding and decoding (RFC 4648).",
      docs: [
        "Encodes string to standard Base64",
        "Encodes using '-' and '_' URL-safe alphabet",
        "Decodes standard Base64",
        "Decodes URL-safe Base64"
      ]
    },
    "std.bytes": {
      desc: "Growable binary byte buffer supporting Little-Endian and Big-Endian integer writes, string appends, and hex export.",
      docs: [
        "Creates buffer with initial capacity",
        "Frees internal buffer memory",
        "Appends 1 byte",
        "Appends all bytes of string s",
        "Writes integers in Little-Endian order",
        "Writes integers in Big-Endian order",
        "Reads byte at index",
        "Resets buffer length to 0",
        "Exports buffer contents to string or hex"
      ]
    },
    "std.endian": {
      desc: "Byte-order swapping for network protocols (Big-Endian) and x86/ARM64 (Little-Endian).",
      docs: [
        "Swaps 2 bytes",
        "Swaps 4 bytes",
        "16-bit host <-> network byte order",
        "32-bit host <-> network byte order"
      ]
    },
    "std.crypto": {
      desc: "Pure ULang++ cryptography suite: SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256, ChaCha20, AEAD encryption, CRC32/Adler32/FNV-1a, constant-time compare, and OS CSPRNG.",
      notes: "csprng_u64() and random_bytes() use the OS entropy source (BCryptGenRandom / /dev/urandom) and are fail-closed: if the CSPRNG is unavailable, they throw an exception.",
      docs: [
        "Computes SHA-256 and returns a 64-char hex string",
        "Computes HMAC-SHA256 in hex",
        "PBKDF2 key derivation using HMAC-SHA256",
        "ChaCha20 stream encryption/decryption (RFC 8439)",
        "Authenticated encryption producing Base64 token",
        "Verifies tag and decrypts AEAD token",
        "Fills buffer with cryptographically secure random bytes",
        "Random 63-bit non-negative int (throws on OS error)",
        "Cryptographic random bytes and alphanumeric string",
        "Constant-time string comparison",
        "Hex encode/decode",
        "Base64 encode/decode",
        "CRC-32 checksum (IEEE 802.3)",
        "Adler-32 checksum and 64-bit FNV-1a hash",
        "RC4 stream cipher over memory buffers",
        "32-bit and 8-bit bitwise operations and rotations"
      ]
    },
    "std.hmac": {
      desc: "HMAC-SHA256 message authentication code computation and verification with constant-time compare.",
      docs: [
        "Creates HMAC-SHA256 signature in hex",
        "Alias for computing hex digest",
        "Safely verifies signature against expected_hex"
      ]
    },
    "std.secrets": {
      desc: "Cryptographically secure tokens, unbiased range integers, and constant-time secret comparison.",
      docs: [
        "Random integer in [0, upper) without modulo bias",
        "nbytes cryptographic random bytes",
        "Hex token of length 2 * nbytes characters",
        "URL-safe Base64 token",
        "Constant-time comparison of two secrets",
        "Cryptographically random element choice from list"
      ]
    },
    "std.uuid": {
      desc: "Random UUID version 4 generator (RFC 4122) backed by OS CSPRNG.",
      docs: [
        "Generates UUID v4 struct",
        "Formats UUID as xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx",
        "Generates UUID v4 and directly returns string"
      ]
    },
    "std.net": {
      desc: "Cross-platform TCP/UDP sockets stack (WinSock2 ws2_32.dll on Windows, POSIX sockets on Linux): DNS resolution, bind/listen/accept/connect, timeouts, stream and datagram I/O.",
      docs: [
        "IPv4 address constructor and formatting",
        "Resolves hostname via DNS to IPv4 string",
        "Creates TCP or UDP socket",
        "Descriptor validity check and last error code",
        "Enables/disables SO_REUSEADDR option",
        "Sets send/recv timeout in ms",
        "Binds socket to port / address",
        "Returns actual bound local port",
        "Listens and accepts incoming connection",
        "Connects to remote host",
        "Sends raw bytes and strings",
        "Reads from socket (recv_all joins chunks with string.join)",
        "UDP datagram send/receive",
        "Closes socket"
      ]
    },
    "std.socket": {
      desc: "Concise socket wrapper modeled after Python's socket module.",
      docs: [
        "Creates socket (AF_INET=2, SOCK_STREAM=1 / SOCK_DGRAM=2)",
        "DNS address resolution",
        "Bind to host and port",
        "Server listen and accept",
        "Client connect",
        "Text send and receive",
        "Close socket and retrieve last error"
      ]
    },
    "std.http": {
      desc: "HTTP/HTTPS client and HTTP message parser/builder. Uses WinHTTP with certificate verification on Windows; OpenSSL with mandatory chain verification (SSL_CTX_set_verify) and hostname check (SSL_set1_host) on Linux.",
      docs: [
        "Executes HTTP/HTTPS request with explicit timeout",
        "Executes HTTP/HTTPS request with default timeout",
        "HTTP/HTTPS GET request",
        "HTTP/HTTPS POST request",
        "HTTP/HTTPS PUT request",
        "HTTP/HTTPS DELETE request",
        "Parses raw HTTP request (method, path, headers, body)",
        "Builds raw HTTP/1.1 response with Content-Length"
      ]
    },
    "std.ssl": {
      desc: "TLS transport over OpenSSL (libssl.so / libssl-3-x64.dll) with fail-closed behavior if OpenSSL is unavailable and mandatory peer certificate verification.",
      docs: [
        "Creates TLS context with certificate verification enabled",
        "Performs TLS handshake on sockFd (returns sslHandle or -1)",
        "Encrypts and sends data over TLS",
        "Reads and decrypts up to maxBytes bytes",
        "Cleanly terminates TLS session (SSL_shutdown + SSL_free)",
        "Simplified HTTPS request helpers",
        "Number of trusted root certificates loaded in store"
      ]
    },
    "std.urllib2": {
      desc: "URL encoding and parsing (percent-encoding, scheme, host, port, path, query) plus builtin HTTP and WebSocket helpers.",
      docs: [
        "URL-encodes and decodes strings",
        "Parses URL into scheme, host, port, path, query",
        "Client HTTP helpers and query string parsing",
        "WebSocket client"
      ]
    },
    "std.email": {
      desc: "Constructing, parsing, and sending emails over SMTP via std.net.",
      docs: [
        "Builds an email with From, To, Subject, and body",
        "Serializes email to RFC 5322 format",
        "Parses raw email message text",
        "Sends email through an SMTP server"
      ]
    },
    "std.netrc": {
      desc: "Parser for ~/.netrc authentication files.",
      docs: [
        "Extracts machine / login / password entries"
      ]
    },
    "std.ethernet": {
      desc: "Ethernet II link-layer frame header parser and MAC address formatter.",
      docs: [
        "EtherType constants (0x0800, 0x0806, 0x86DD)",
        "Extracts dst MAC, src MAC, and EtherType from first 14 bytes",
        "Formats 6 MAC bytes as aa:bb:cc:dd:ee:ff"
      ]
    },
    "std.arp": {
      desc: "Operation constants and parser for Address Resolution Protocol (ARP) packets.",
      docs: [
        "ARP Request (1) and Reply (2) operation codes",
        "Parses ARP packet starting at offset"
      ]
    },
    "std.icmp": {
      desc: "Message type constants and parser for ICMP protocol headers (ping echo request/reply).",
      docs: [
        "ICMP Echo Reply (0) and Echo Request (8) type codes",
        "Parses 8-byte ICMP header"
      ]
    },
    "std.fs": {
      desc: "Core cross-platform filesystem module (Win32 / POSIX): path manipulation, existence/size checks, directory creation/removal, text read/write, line-by-line I/O, and stdin reading.",
      docs: [
        "Filesystem path operations",
        "Type and existence checks",
        "File size in bytes",
        "Directory listing and recursive walk",
        "Create single directory or full chain",
        "Delete files and directories",
        "Copy and move files",
        "Text read, write, and append",
        "Line-by-line file I/O",
        "Reads a single line from standard input"
      ]
    },
    "std.files": {
      desc: "Simplified facade over std.fs for concise file and directory handling.",
      docs: [
        "Path metadata checks",
        "Reading and writing file contents",
        "File and tree operations"
      ]
    },
    "std.tempfile": {
      desc: "System temporary directory lookup and unique temporary file/folder creation.",
      docs: [
        "Returns OS temp directory path (TMP/TEMP or /tmp)",
        "Generates unique temporary filename with suffix",
        "Creates empty temporary file and returns its path",
        "Creates unique temporary directory"
      ]
    },
    "std.glob": {
      desc: "Matches filenames and paths against glob patterns (*, ?, character classes).",
      docs: [
        "Checks whether string contains glob wildcards",
        "Matches text against glob pattern",
        "Filters a list of paths by pattern"
      ]
    },
    "std.grep": {
      desc: "Text and regex search over strings and string lists.",
      docs: [
        "Checks whether text matches pattern",
        "Returns only lines matching pattern",
        "Counts matching lines"
      ]
    },
    "std.zlib": {
      desc: "Pure ULang++ DEFLATE / zlib (RFC 1950/1951) compression and decompression for raw buffers and strings.",
      docs: [
        "Compresses raw DEFLATE stream without zlib wrapper",
        "Decompresses raw DEFLATE stream",
        "Compresses into zlib format with header and Adler-32",
        "Decompresses zlib buffer",
        "Compresses string and returns zlib binary string",
        "Decompresses zlib string up to max_out bytes"
      ]
    },
    "std.gzip": {
      desc: "GZIP (RFC 1952) compression and decompression with CRC-32 and length verification.",
      docs: [
        "Compresses buffer into GZIP format",
        "Decompresses GZIP buffer",
        "Compresses string to GZIP",
        "Decompresses GZIP string"
      ]
    },
    "std.zipfile": {
      desc: "Creating, reading, and extracting ZIP archives (supports stored and deflate entries).",
      docs: [
        "Opens existing ZIP file and parses Central Directory",
        "Creates ZIP archive from entry list",
        "Adds a file with content to the archive",
        "Extracts all archive entries into targetDir"
      ]
    },
    "std.tarfile": {
      desc: "Reading, creating, and extracting USTAR TAR archives with header checksum calculation.",
      docs: [
        "Parses TAR archive from byte string",
        "Opens TAR file from disk",
        "Writes/adds a file entry to TAR",
        "Extracts TAR archive into outDir"
      ]
    },
    "std.bz2": {
      desc: "BZip2 compression and decompression interface.",
      docs: [
        "Compresses string into BZip2 stream",
        "Decompresses BZip2 stream"
      ]
    },
    "std.lzma": {
      desc: "LZMA compression and decompression interface.",
      docs: [
        "Compresses string into LZMA format",
        "Decompresses LZMA stream"
      ]
    },
    "std.zstd": {
      desc: "Zstandard (Zstd) compression and decompression interface.",
      docs: [
        "Compresses string into Zstd frame",
        "Decompresses Zstd frame"
      ]
    },
    "std.archive": {
      desc: "High-level builtin module for packing, listing, and extracting ZIP and TAR.GZ archives across whole directories.",
      docs: [
        "Packs directory into ZIP",
        "Extracts ZIP into directory",
        "Packs directory into TAR",
        "Extracts TAR into directory",
        "Lists entries (name, size) inside archive"
      ]
    },
    "std.threading": {
      desc: "Native OS threads (Win32 CreateThread / POSIX pthread) with function-pointer argument passing, mutexes (Lock), and events (Event).",
      docs: [
        "Current OS thread ID and timeslice yield",
        "Spawns entry_fn(arg) in a new native OS thread",
        "Wraps an existing thread handle",
        "Waits for thread t to finish and returns its int result",
        "Non-blocking check if thread finished",
        "Creates and destroys mutex",
        "Acquires and releases lock",
        "Creates and closes synchronization event",
        "Signals, resets, and waits on event"
      ]
    },
    "std.asyncio": {
      desc: "Native async tasks (Future[int]) with cooperative scheduler in linker runtime, buffered channels (AsyncChannel), AsyncMutex, and EventLoop.",
      docs: [
        "Schedules task on native async runtime and returns Future[int]",
        "Awaits task completion and returns its result",
        "Waits for all active tasks to finish",
        "Awaits list of tasks and collects results",
        "Task status, cancellation, and current task ID",
        "Yields control to scheduler and asynchronous sleep",
        "Runs blocking function on an OS thread and awaits result",
        "Creates/closes FIFO channel with capacity cap",
        "Sends and receives values through channel",
        "Cooperative async mutex",
        "Task/EventLoop compatibility API"
      ]
    },
    "std.multiprocessing": {
      desc: "Spawning child processes, capturing stdout, status checks, waiting, and termination.",
      docs: [
        "Number of available CPU cores",
        "Runs command cmd and returns exit_code and stdout",
        "Creates child process",
        "Process lifecycle management"
      ]
    },
    "std.sched": {
      desc: "Priority-based delayed event scheduler.",
      docs: [
        "Creates scheduler",
        "Creates event object",
        "Schedules event into queue",
        "Cancels scheduled event",
        "Pops next due event and counts pending events"
      ]
    },
    "std.sqlite3": {
      desc: "Native SQLite3 driver via dynamic loading of sqlite3.dll / libsqlite3.so: open DB, execute SQL, cursors, fetch rows, last_insert_rowid, and transactions.",
      docs: [
        "Opens database file or ':memory:'",
        "Closes database connection",
        "Executes SQL statement without returning rows",
        "Executes SELECT query and returns matrix of string cells",
        "DB-API cursor interface",
        "Fetches all rows or single row from cursor",
        "Last inserted row ID and changed row count",
        "Commits transaction and retrieves last error message"
      ]
    },
    "std.db": {
      desc: "Builtin unified database wrapper for SQLite and PostgreSQL with parameterized queries and transactions.",
      docs: [
        "Opens SQLite connection (defaults to :memory:)",
        "Opens database connection"
      ]
    },
    "std.heap": {
      desc: "Fixed-capacity binary min-heap for priority queues and graph algorithms.",
      docs: [
        "Creates heap with capacity",
        "Parent and child index calculations",
        "Empty check and peek at minimum element",
        "O(log n) push and pop minimum"
      ]
    },
    "std.queue": {
      desc: "FIFO queue for arbitrary values.",
      docs: [
        "Creates an empty queue",
        "Pushes element to tail",
        "Pops element from head",
        "Peeks head without removing",
        "Empty check and size"
      ]
    },
    "std.rbtree": {
      desc: "Balanced Red-Black Search Tree (int key -> int value) with guaranteed O(log n) lookup and insertion.",
      docs: [
        "Tree and node constructors",
        "Inserts or updates (key, val) pair with rebalancing",
        "Checks if key exists",
        "Finds value by key or returns default_val",
        "Number of nodes in tree"
      ]
    },
    "std.ringbuf": {
      desc: "Fixed-capacity circular ring buffer without reallocations.",
      docs: [
        "Creates buffer for capacity elements",
        "Checks if buffer is full",
        "Advances head and tail ring indices"
      ]
    },
    "std.cache": {
      desc: "Bounded-capacity in-memory string key-value cache.",
      docs: [
        "Creates cache limited to max_size entries",
        "Checks key existence",
        "Gets value or returns default_val",
        "Stores key-value pair (evicts oldest entry if full)",
        "Delete, size, and clear operations"
      ]
    },
    "std.itertools": {
      desc: "Sequence utilities: stepped ranges, repeats, zipping, Cartesian product, prefix sums, and filtering.",
      docs: [
        "List of numbers in [start, stop) with step",
        "limit numbers starting from start by step",
        "Repeats sequence up to length n",
        "List of n copies of val",
        "First n elements of list",
        "Pairs elements from two lists",
        "Cartesian product a x b",
        "Prefix sums (running total)",
        "Reversed list",
        "Elements strictly greater than threshold"
      ]
    },
    "std.functools": {
      desc: "Core functional combinators: sum/product reductions, identity function, and comparator.",
      docs: [
        "Sum of list elements starting at initial",
        "Product of list elements starting at initial",
        "Returns argument unchanged",
        "Three-way comparison (-1, 0, 1)"
      ]
    },
    "std.list / std.map": {
      desc: "Builtin module methods operating on lists and hash maps.",
      docs: [
        "Methods and functions for list[T]",
        "Methods and functions for map[K, V]"
      ]
    },
    "std.math": {
      desc: "Double-precision mathematical constants and functions: trigonometry, powers, logarithms, rounding, and clamping.",
      docs: [
        "Mathematical float constants",
        "Trigonometric and inverse functions (in radians)",
        "Degrees-to-radians and radians-to-degrees",
        "Roots, powers, logarithms, and hypotenuse",
        "Rounding to integers",
        "Absolute value, min, max, and range clamping"
      ]
    },
    "std.fractions": {
      desc: "Exact rational fraction arithmetic with automatic GCD reduction.",
      docs: [
        "Greatest common divisor",
        "Creates reduced fraction num / den",
        "Exact rational arithmetic operations",
        "Converts to float or 'num/den' string"
      ]
    },
    "std.statistics": {
      desc: "Descriptive statistics for lists of floating-point numbers.",
      docs: [
        "Arithmetic mean",
        "Sample (n-1) and population (n) variance",
        "Sample and population standard deviation",
        "Median of dataset",
        "Minimum and maximum values"
      ]
    },
    "std.numulang": {
      desc: "NumPy-style vectorized numeric operations over float arrays.",
      docs: [
        "Vectors filled with 0.0 and 1.0",
        "Evenly spaced range",
        "num points from start to stop inclusive",
        "Vector dot product",
        "Element-wise arithmetic",
        "Sum, mean, and Euclidean L2 norm"
      ]
    },
    "std.random": {
      desc: "Pseudo-random number generator for simulations, games, and shuffling lists.",
      docs: [
        "Seeds PRNG state",
        "Random integer in [min_val, max_val]",
        "Random float in [0.0, 1.0)",
        "Uniform distribution in [a, b]",
        "Random choice from list",
        "In-place Fisher-Yates shuffle"
      ]
    },
    "std.time": {
      desc: "System wall-clock and monotonic timers (ms, us, ns), sleep delays, and duration formatting.",
      docs: [
        "Current UNIX epoch time in milliseconds and seconds",
        "Monotonic high-resolution timers for benchmarks",
        "Thread sleep",
        "Formats duration as HH:MM:SS",
        "Additional builtin time helpers"
      ]
    },
    "std.datetime": {
      desc: "Calendar date and time: UNIX timestamp <-> ISO 8601 conversion, leap year checks, and days in month.",
      docs: [
        "Current UNIX timestamp in seconds",
        "Converts timestamp into DateTime struct (year, month, day, hour, min, sec)",
        "Current date and time",
        "YYYY-MM-DDTHH:MM:SSZ format",
        "Separate date and time formatting",
        "Calendar calculations",
        "ISO 8601 string parsing"
      ]
    },
    "std.argparse": {
      desc: "Command-line argument parser (__argv__): boolean flags (--verbose), options (--out=path), and positional arguments.",
      docs: [
        "Parses command-line argument list",
        "Checks whether flag --name was passed",
        "Returns value of option --name=... or fallback",
        "Number of positional arguments",
        "Positional argument at index idx"
      ]
    },
    "std.cli": {
      desc: "Interactive CLI utilities: ANSI color styling, progress bars, prompts, and confirmations.",
      docs: [
        "Command-line arguments",
        "Wraps text in ANSI color escape sequences",
        "Renders a text progress bar",
        "Interactive user prompts"
      ]
    },
    "std.logging": {
      desc: "Leveled logging (DEBUG=10 .. CRITICAL=50) with threshold filtering and optional log file output.",
      docs: [
        "Sets and reads minimum log level",
        "Redirects log output to file path",
        "Logs message at arbitrary level",
        "Convenience per-level logging methods"
      ]
    },
    "std.testing": {
      desc: "Unit testing framework for ULang++ programs with failure counting and CI exit code.",
      docs: [
        "Resets passed/failed counters",
        "Counts of passed and failed assertions",
        "Boolean assertions",
        "Integer equality assertion",
        "String equality assertion",
        "Substring containment assertion",
        "Prints summary and returns 0 on success or 1 on failure"
      ]
    },
    "std.curses": {
      desc: "Minimal text terminal UI built over std.vga and std.serial.",
      docs: [
        "Initializes and tears down screen",
        "Cursor positioning and output on VGA",
        "ANSI VT100 output over serial port"
      ]
    },
    "std.colorsys": {
      desc: "Color space conversions between RGB and HSV (channel values 0.0..1.0).",
      docs: [
        "Converts RGB to HSV",
        "Converts HSV to RGB"
      ]
    },
    "std.wave": {
      desc: "RIFF/WAVE audio file header parser and in-memory PCM WAV header writer.",
      docs: [
        "Opens WAV file and parses format metadata (sampleRate, channels, bitsPerSample, dataSize)",
        "Writes a 44-byte RIFF/WAVE PCM header at dstAddr"
      ]
    }
  },
  examples: {
    "hello-interpolation": {
      title: "1. Hello World & System Macro Constants",
      desc: "First ULang++ program: console output, := type inference, and builtin compiler environment constants."
    },
    "brace-blocks-and-fn-alias": {
      title: "2. Functions (func / fn), Loops & Scopes",
      desc: "ULang++ supports both func and fn keywords, nested {} blocks, and newline-delimited statements without ';'."
    },
    "sieve-eratosthenes": {
      title: "3. Sieve of Eratosthenes (Prime Numbers)",
      desc: "Classic prime-finding algorithm up to N using a dynamic list and nested loops."
    },
    "quicksort-bsearch": {
      title: "4. QuickSort & Binary Search",
      desc: "In-place list sorting and logarithmic element index lookup."
    },
    "enum-match-state": {
      title: "5. Enums & Pattern Matching (match)",
      desc: "Command-dispatch finite state machine built with enum and match / case."
    },
    "cli-argparse-tool": {
      title: "6. CLI Utility with Argument Parsing (__argv__ + std.argparse)",
      desc: "Full command-line tool parsing flags (--verbose), key=value options (--out=...), and positional args."
    },
    "generics-identity-pair": {
      title: "7. Generic Functions & Overloading",
      desc: "Compile-time monomorphization of generics across types and static function overloading."
    },
    "operator-overloading-vec2": {
      title: "8. Operator Overloading for Math Vectors",
      desc: "Defining custom +, -, and dot-product * operators on struct Vec2."
    },
    "classes-inheritance-interface": {
      title: "9. Classes, Inheritance & Interfaces",
      desc: "Class hierarchy using extends, pub visibility, and interface contracts."
    },
    "raii-destructor-defer": {
      title: "10. Destructors (~Buffer) & defer (Deterministic RAII)",
      desc: "Automatic resource cleanup on block or function exit in reverse construction order."
    },
    "exceptions-typed-catch": {
      title: "11. Exceptions (try / catch / finally) & Stack Unwinding",
      desc: "Typed exception handling, guaranteed finally execution, and catching list bounds errors."
    },
    "tco-recursion": {
      title: "12. Tail Call Optimization (TCO) — 1M Iterations Without Stack Overflow",
      desc: "The IR optimizer transforms self-recursive tail calls into loops with parallel argument updates."
    },
    "fn-pointers-and-err-stream": {
      title: "13. Function Pointers (Dispatch Table) & ?>>> Capture",
      desc: "Storing functions in variables/tables and stream error capture via err() + ?>>>."
    },
    "json-build-validate": {
      title: "14. Building, Validating & Parsing JSON (std.json)",
      desc: "Serializing JSON objects, validating syntax, and extracting fields by key."
    },
    "csv-ini-formats": {
      title: "15. Parsing & Generating CSV and INI Configs",
      desc: "Loading CSV rows into maps and updating INI files using std.csv and std.ini."
    },
    "xml-html-parsing": {
      title: "16. XML Parsing & Safe HTML Escaping",
      desc: "Building XML trees, finding child nodes, reading attributes, and XSS escaping via html.escape."
    },
    "regex-log-analyzer": {
      title: "17. Regular Expression Log Analyzer (std.regex)",
      desc: "Extracting IP addresses, HTTP status codes, and normalizing logs with std.regex."
    },
    "heap-and-rbtree": {
      title: "18. Binary Min-Heap & Red-Black Tree",
      desc: "Extracting elements in ascending order from a min-heap and O(log n) key lookup in RBTree."
    },
    "cache-bytebuffer": {
      title: "19. Binary Packet Buffer (std.bytes) & Cache (std.cache)",
      desc: "Constructing binary network headers in Big/Little-Endian and caching results in memory."
    },
    "stats-fractions-numulang": {
      title: "20. Statistics, Rational Fractions & Vectors (std.numulang)",
      desc: "Computing mean and standard deviation, exact fraction math, and vector dot products."
    },
    "crypto-hash-hmac-kdf": {
      title: "21. SHA-256, HMAC-SHA256 & PBKDF2-HMAC-SHA256",
      desc: "Hashing, constant-time HMAC verification, and password-based key derivation."
    },
    "crypto-aead-chacha": {
      title: "22. ChaCha20 & AEAD Encryption (encrypt_aead / decrypt_aead)",
      desc: "Password-based authenticated encryption and symmetric ChaCha20 cipher."
    },
    "secrets-uuid-base64": {
      title: "23. CSPRNG Tokens, UUID v4 & Base64",
      desc: "Generating secure API tokens from the OS CSPRNG, UUID v4 identifiers, and URL-safe Base64."
    },
    "fs-tree-files": {
      title: "24. Filesystem Operations: Directories, Walk & Tempfiles",
      desc: "Creating directories, reading/writing files, recursive directory walk, and cleanup."
    },
    "compression-zlib-tar": {
      title: "25. String Compression (Zlib / Gzip) & TAR/ZIP Archives",
      desc: "In-memory text compression and creating archive files on disk."
    },
    "sqlite3-database": {
      title: "26. Embedded SQLite3 SQL Database (std.sqlite3)",
      desc: "Opening an :memory: database, creating tables, inserting rows, querying, and reading rowid."
    },
    "net-tcp-loopback": {
      title: "27. Localhost TCP Client-Server (std.net)",
      desc: "Binding a local TCP listener, accepting a client connection, and exchanging messages."
    },
    "http-https-client": {
      title: "28. HTTP/HTTPS Client with TLS Verification (std.http + std.ssl)",
      desc: "Issuing HTTP/HTTPS GET and POST requests with timeouts and TLS certificate verification."
    },
    "threading-lock-workers": {
      title: "29. Multithreading with OS Threads & Mutexes (std.threading)",
      desc: "Spawning native OS threads via function pointers and awaiting completion with join_thread."
    },
    "asyncio-channels": {
      title: "30. Async Tasks (Future[int]) & Channels (std.asyncio)",
      desc: "Spawning cooperative tasks with asyncio.spawn, awaiting via await_task, and passing values through AsyncChannel."
    },
    "dll-build-and-testing": {
      title: "31. Native Unit Tests (std.testing) & DLL Export (--dll)",
      desc: "Writing unit tests with std.testing and exporting symbols into a Win64 DLL / Linux .so."
    },
    "baremetal-kernel-ring0": {
      title: "32. Ring-0 OS Kernel (Multiboot + VGA + COM1 + IDT/PIC/PIT)",
      desc: "QEMU-bootable freestanding x86-64 kernel: clearing VGA, COM1 serial logging, IDT setup, PIC remapping, and PIT timer."
    },
    "uefi-efi-app": {
      title: "33. UEFI Application (--efi) for Bare-Metal Boot",
      desc: "Building a native EFI_APPLICATION (bootx64.efi) for UEFI firmware using std.mem and std.bitmap."
    }
  },
  stdlibExamples: {
    "std.idt": `#include <std.idt>

func isr_stub() { }

func setup_idt() {
    // Table at address 524288 (0x80000), IDTR at 524272
    idt.write_gate(524288, 0, 4096, 8, 142)
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
}`,
    "std.pic": `#include <std.pic>

func init_irqs() {
    pic.remap(32, 40)
    pic.unmask_irq(0)   // Enable PIT timer IRQ
    pic.send_eoi(0)
}`,
    "std.pit": `#include <std.pit>

func init_timer() {
    pit.init(100) // 100 Hz (1 tick every 10 ms)
}`,
    "std.vga": `#include <std.vga>

func draw_banner() {
    attr := vga.make_color(15, 1) // White on blue
    vga.clear(attr)
    vga.put_char_at(0, 0, 85, attr) // 'U'
    vga.set_cursor(1, 0)
}`,
    "std.cli": `#include <std.cli>

func main() -> int {
    println(cli.color("green", "[OK]") + " Build finished")
    println(cli.progress_bar(4, 5, 20, "Progress:"))
    return 0
}`,
    "std.logging": `#include <std.logging>

func main() -> int {
    logging.set_level(logging.LEVEL_INFO)
    logging.debug("This line is filtered out")
    logging.info("Service started")
    logging.warning("Low cache headroom")
    return 0
}`
  }
};
