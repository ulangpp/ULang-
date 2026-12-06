// ULang++ Documentation App (Themes, Syntax Highlighting, Search, Copy, Dynamic Pages)
(function () {
  "use strict";

  const SVG = {
    sun: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41"/></svg>',
    moon: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg>',
    copy: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="9" width="13" height="13" rx="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg>',
    check: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><polyline points="20 6 9 17 4 12"/></svg>',
    search: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="11" cy="11" r="8"/><line x1="21" y1="21" x2="16.65" y2="16.65"/></svg>',
    code: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="16 18 22 12 16 6"/><polyline points="8 6 2 12 8 18"/></svg>',
    terminal: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="4 17 10 11 4 5"/><line x1="12" y1="19" x2="20" y2="19"/></svg>',
    chevronDown: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="6 9 12 15 18 9"/></svg>'
  };

  // === Theme Management (White / Black) ===
  function getPreferredTheme() {
    const saved = localStorage.getItem("ulang-docs-theme");
    if (saved === "dark" || saved === "light") return saved;
    if (window.matchMedia && window.matchMedia("(prefers-color-scheme: dark)").matches) {
      return "dark";
    }
    return "light";
  }

  function applyTheme(theme) {
    document.documentElement.setAttribute("data-theme", theme);
    localStorage.setItem("ulang-docs-theme", theme);
    const btns = document.querySelectorAll("[data-theme-toggle]");
    btns.forEach(function (btn) {
      btn.innerHTML = theme === "dark"
        ? SVG.sun + '<span>Светлая</span>'
        : SVG.moon + '<span>Тёмная</span>';
      btn.setAttribute("aria-label", theme === "dark" ? "Включить светлую тему" : "Включить тёмную тему");
    });
  }

  applyTheme(getPreferredTheme());

  // === Safe Syntax Highlighting for ULang++ & Shell ===
  function escHtml(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  const ULANG_KEYWORDS = new Set([
    "func", "fn", "return", "if", "else", "elif", "while", "for", "loop", "foreach",
    "in", "break", "continue", "and", "or", "not", "true", "false", "null",
    "struct", "class", "extends", "pub", "public", "private", "const", "constexpr",
    "use", "as", "assert", "defer", "try", "catch", "finally", "throw", "match",
    "case", "err", "import", "enum", "interface", "trait", "async", "await", "self"
  ]);

  const ULANG_TYPES = new Set([
    "int", "float", "string", "bool", "list", "map", "blob", "secret", "json",
    "void", "any", "error", "Future"
  ]);

  const ULANG_BUILTINS = new Set([
    "print", "println", "input", "len", "push", "pop", "append", "keys", "values",
    "abs", "min", "max", "sleep", "exit", "type", "typeof", "exec", "json_encode",
    "json_decode", "json_query"
  ]);

  function highlightULang(raw) {
    const tokens = [];
    let i = 0;
    const n = raw.length;
    while (i < n) {
      const ch = raw[i];
      // Line comment
      if (ch === "/" && raw[i + 1] === "/") {
        let j = i + 2;
        while (j < n && raw[j] !== "\n") j++;
        tokens.push('<span class="tok-com">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      // Block comment
      if (ch === "/" && raw[i + 1] === "*") {
        let j = raw.indexOf("*/", i + 2);
        if (j === -1) j = n; else j += 2;
        tokens.push('<span class="tok-com">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      // String / backtick
      if (ch === '"' || ch === "'" || ch === "`") {
        const q = ch;
        let j = i + 1;
        while (j < n && raw[j] !== q) {
          if (raw[j] === "\\" && q !== "`") j += 2;
          else j++;
        }
        if (j < n) j++;
        tokens.push('<span class="tok-str">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      // Number
      if ((ch >= "0" && ch <= "9")) {
        let j = i + 1;
        while (j < n && /[0-9a-fA-FxXoObB._]/.test(raw[j])) j++;
        tokens.push('<span class="tok-num">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      // Identifier / keyword / macro
      if (/[a-zA-Z_]/.test(ch)) {
        let j = i + 1;
        while (j < n && /[a-zA-Z0-9_]/.test(raw[j])) j++;
        const word = raw.slice(i, j);
        if (word.startsWith("__") && word.endsWith("__")) {
          tokens.push('<span class="tok-const">' + escHtml(word) + "</span>");
        } else if (ULANG_KEYWORDS.has(word)) {
          tokens.push('<span class="tok-kw">' + escHtml(word) + "</span>");
        } else if (ULANG_TYPES.has(word)) {
          tokens.push('<span class="tok-type">' + escHtml(word) + "</span>");
        } else if (ULANG_BUILTINS.has(word) || raw[j] === "(") {
          tokens.push('<span class="tok-fn">' + escHtml(word) + "</span>");
        } else {
          tokens.push(escHtml(word));
        }
        i = j;
        continue;
      }
      // Decorator
      if (ch === "@") {
        let j = i + 1;
        while (j < n && /[a-zA-Z0-9_]/.test(raw[j])) j++;
        tokens.push('<span class="tok-type">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      tokens.push(escHtml(ch));
      i++;
    }
    return tokens.join("");
  }

  function highlightShell(raw) {
    return raw.split("\n").map(function (line) {
      const trimmed = line.trim();
      if (trimmed.startsWith("#")) {
        return '<span class="tok-com">' + escHtml(line) + "</span>";
      }
      return escHtml(line).replace(/\b(ulang\+\+|u\+\+|upp|ulang-lib|qemu-system-x86_64|powershell|make|bash|git)\b/g, '<span class="tok-kw">$1</span>')
        .replace(/(--?[a-zA-Z0-9_-]+)/g, '<span class="tok-fn">$1</span>');
    }).join("\n");
  }

  function applyCodeHighlighting(root) {
    const scope = root || document;
    scope.querySelectorAll("pre[data-lang]").forEach(function (pre) {
      if (pre.dataset.highlighted === "1") return;
      const lang = pre.dataset.lang;
      const text = pre.textContent;
      pre.dataset.raw = text;
      if (lang === "ulang" || lang === "upp") {
        pre.innerHTML = highlightULang(text);
      } else if (lang === "bash" || lang === "sh" || lang === "powershell") {
        pre.innerHTML = highlightShell(text);
      }
      pre.dataset.highlighted = "1";
    });
  }

  // === Copy buttons ===
  function wireCopyButtons(root) {
    const scope = root || document;
    scope.querySelectorAll(".copy-btn").forEach(function (btn) {
      if (btn.dataset.wired === "1") return;
      btn.dataset.wired = "1";
      if (!btn.querySelector("svg")) {
        btn.innerHTML = SVG.copy + "<span>Копировать</span>";
      }
      btn.addEventListener("click", function () {
        const block = btn.closest(".code-block, .hero-terminal");
        const pre = block ? block.querySelector("pre") : null;
        const text = pre ? (pre.dataset.raw || pre.textContent) : "";
        if (!text) return;
        navigator.clipboard.writeText(text).then(function () {
          btn.classList.add("copied");
          btn.innerHTML = SVG.check + "<span>Скопировано</span>";
          setTimeout(function () {
            btn.classList.remove("copied");
            btn.innerHTML = SVG.copy + "<span>Копировать</span>";
          }, 1600);
        });
      });
    });
  }

  // === Global Search Modal ===
  function buildSearchIndex() {
    const items = [
      { title: "Язык: Структура и синтаксис блоков", sub: "language.html#structure", url: "language.html#structure" },
      { title: "Язык: Переменные, const и constexpr", sub: "language.html#variables", url: "language.html#variables" },
      { title: "Язык: Система типов и Union types", sub: "language.html#types", url: "language.html#types" },
      { title: "Язык: Операторы и потоки (?>>>, >>, ..=)", sub: "language.html#operators", url: "language.html#operators" },
      { title: "Язык: Управляющие конструкции и match", sub: "language.html#control", url: "language.html#control" },
      { title: "Язык: Функции, Generics [T], TCO и перегрузка", sub: "language.html#functions", url: "language.html#functions" },
      { title: "Язык: Структуры, классы, интерфейсы, деструкторы", sub: "language.html#oop", url: "language.html#oop" },
      { title: "Язык: Ошибки try/catch/finally, defer, err()", sub: "language.html#errors", url: "language.html#errors" },
      { title: "Язык: Модули, пакеты и DLL/.so", sub: "language.html#modules", url: "language.html#modules" },
      { title: "Язык: Встроенные функции и __макросы__", sub: "language.html#builtins", url: "language.html#builtins" },
      { title: "Язык: 9 проходов оптимизации IR", sub: "language.html#optimizer", url: "language.html#optimizer" },
      { title: "CLI: build, run, check, ir, parse, lex, lib", sub: "cli.html#commands", url: "cli.html#commands" },
      { title: "CLI: 12 целевых платформ и архитектуры x64/x86/ARM64", sub: "cli.html#targets", url: "cli.html#targets" },
      { title: "CLI: Пакетный менеджер ulang-lib (ulang.pkg)", sub: "cli.html#pkg", url: "cli.html#pkg" },
      { title: "OS Dev: Multiboot 1+2, VGA 0xB8000, COM1 0x3F8", sub: "osdev.html#boot", url: "osdev.html#boot" },
      { title: "OS Dev: Ring-0 интринсики std.cpu и IDT/PIC/PIT", sub: "osdev.html#intrinsics", url: "osdev.html#intrinsics" },
      { title: "OS Dev: Приложения UEFI (--efi)", sub: "osdev.html#uefi", url: "osdev.html#uefi" }
    ];

    if (Array.isArray(window.ULANG_STDLIB)) {
      window.ULANG_STDLIB.forEach(function (m) {
        items.push({
          title: "Модуль " + m.name,
          sub: m.desc.slice(0, 90) + " — " + m.funcs.slice(0, 2).join("; "),
          url: "stdlib.html?q=" + encodeURIComponent(m.name)
        });
      });
    }

    if (Array.isArray(window.ULANG_EXAMPLES)) {
      window.ULANG_EXAMPLES.forEach(function (ex) {
        items.push({
          title: "Пример: " + ex.title,
          sub: ex.tags.join(", ") + " — " + ex.cmd,
          url: "examples.html#" + ex.id
        });
      });
    }
    return items;
  }

  function setupSearchModal() {
    const modal = document.getElementById("search-modal");
    const input = document.getElementById("global-search-input");
    const results = document.getElementById("global-search-results");
    if (!modal || !input || !results) return;

    const index = buildSearchIndex();

    function renderResults(query) {
      const q = query.trim().toLowerCase();
      const matched = q
        ? index.filter(function (it) {
            return it.title.toLowerCase().includes(q) || it.sub.toLowerCase().includes(q);
          }).slice(0, 14)
        : index.slice(0, 10);

      if (matched.length === 0) {
        results.innerHTML = '<div style="padding:18px;text-align:center;color:var(--text-muted)">Ничего не найдено</div>';
        return;
      }
      results.innerHTML = matched.map(function (it) {
        return '<a class="modal-item" href="' + it.url + '">' +
          '<span class="modal-item-title"><span>' + escHtml(it.title) + '</span></span>' +
          '<span class="modal-item-sub">' + escHtml(it.sub) + '</span>' +
          '</a>';
      }).join("");
    }

    function openModal() {
      modal.classList.add("open");
      input.value = "";
      renderResults("");
      setTimeout(function () { input.focus(); }, 20);
    }

    function closeModal() {
      modal.classList.remove("open");
    }

    document.querySelectorAll("[data-open-search]").forEach(function (btn) {
      btn.addEventListener("click", openModal);
    });
    modal.addEventListener("click", function (e) {
      if (e.target === modal) closeModal();
    });
    input.addEventListener("input", function () {
      renderResults(input.value);
    });
    document.addEventListener("keydown", function (e) {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
        e.preventDefault();
        if (modal.classList.contains("open")) closeModal(); else openModal();
      } else if (e.key === "Escape" && modal.classList.contains("open")) {
        closeModal();
      }
    });
  }

  // === Hero Interactive Console ===
  function setupHeroTerminal() {
    const pre = document.getElementById("hero-code-pre");
    const cmdOut = document.getElementById("hero-term-cmd");
    const tabs = document.querySelectorAll(".hero-tab");
    if (!pre || !tabs.length) return;

    const SNIPPETS = {
      hello: {
        cmd: "$ ulang++ run hello.upp",
        code: `// Функции, вывод типов и системные константы
use std.math

func circle_area(r: float) -> float {
    return math.PI * r * r
}

func main() -> int {
    name := "ULang++"
    println("Добро пожаловать в " + name + " " + __version__)
    println("Платформа: " + __os__ + "/" + __arch__)
    println("Площадь круга (r=5): " + string(circle_area(5.0)))
    return 0
}`
      },
      generics: {
        cmd: "$ ulang++ run generics_raii.upp",
        code: `// Generics, перегрузка операторов, RAII деструктор и defer
use std.mem

struct Vec2 { x: int; y: int }
func +(a: Vec2, b: Vec2) -> Vec2 { return Vec2(a.x + b.x, a.y + b.y) }

func identity[T](v: T) -> T { return v }

func main() -> int {
    buf := mem.alloc(64)
    defer mem.free(buf)
    p := Vec2(10, 20) + Vec2(5, 12)
    println("Vec2 sum: (" + string(p.x) + ", " + string(p.y) + ")")
    println("Generic: " + string(identity(42)))
    return 0
}`
      },
      crypto: {
        cmd: "$ ulang++ run secure.upp",
        code: `// Криптография без libc: SHA-256, AEAD и системный CSPRNG
use std.crypto
use std.uuid

func main() -> int {
    id := uuid.v4_string()
    hash := crypto.sha256("payload:" + id)
    token := crypto.encrypt_aead("master-key", "secret data")
    plain := crypto.decrypt_aead("master-key", token)

    println("UUID: " + id)
    println("SHA256: " + hash)
    println("AEAD: " + plain)
    return 0
}`
      },
      async: {
        cmd: "$ ulang++ run concurrency.upp",
        code: `// Нативные потоки ОС и асинхронные каналы
use std.asyncio

func worker(n: int) -> int {
    asyncio.sleep_ms(10)
    return n * n
}

func main() -> int {
    fn := worker
    fut := asyncio.spawn(fn, 9)
    ch := asyncio.new_channel(2)
    asyncio.send(ch, asyncio.await_task(fut))
    println("Результат из канала: " + string(asyncio.recv(ch)))
    asyncio.close_channel(ch)
    return 0
}`
      },
      kernel: {
        cmd: "$ ulang++ build --target linux/amd64/multiboot -o kernel.elf kernel.upp",
        code: `// Bare-metal Ring-0 ядро (Multiboot 1+2, VGA + COM1 + IDT)
use std.cpu
use std.vga
use std.idt

func kernel_main() {
    cpu.cli()
    vga.clear_screen(vga.make_color(15, 1))
    println("ULang++ OS booted in Ring 0!")
    idt.write_pointer(524288, 256, 524272)
    idt.load(524272)
    loop {
        cpu.hlt()
    }
}`
      }
    };

    function selectTab(key) {
      const item = SNIPPETS[key];
      if (!item) return;
      tabs.forEach(function (t) {
        t.classList.toggle("active", t.dataset.tab === key);
      });
      pre.textContent = item.code;
      pre.dataset.highlighted = "0";
      pre.dataset.raw = item.code;
      applyCodeHighlighting(pre.parentElement);
      if (cmdOut) cmdOut.textContent = item.cmd;
    }

    tabs.forEach(function (tab) {
      tab.addEventListener("click", function () {
        selectTab(tab.dataset.tab);
      });
    });
    selectTab("hello");
  }

  // === Stdlib Page Renderer ===
  function setupStdlibPage() {
    const container = document.getElementById("stdlib-container");
    if (!container || !Array.isArray(window.ULANG_STDLIB)) return;

    const searchInput = document.getElementById("stdlib-search");
    const countEl = document.getElementById("stdlib-count");
    const filterBtns = document.querySelectorAll("[data-stdlib-cat]");
    let currentCat = "all";

    const params = new URLSearchParams(window.location.search);
    if (params.get("q") && searchInput) {
      searchInput.value = params.get("q");
    }

    function render() {
      const q = (searchInput ? searchInput.value : "").trim().toLowerCase();
      const filtered = window.ULANG_STDLIB.filter(function (m) {
        if (currentCat !== "all" && m.category !== currentCat) return false;
        if (!q) return true;
        return m.name.toLowerCase().includes(q) ||
          m.desc.toLowerCase().includes(q) ||
          m.funcs.some(function (f) { return f.toLowerCase().includes(q); });
      });

      if (countEl) {
        countEl.textContent = "Показано модулей: " + filtered.length + " из " + window.ULANG_STDLIB.length;
      }

      if (!filtered.length) {
        container.innerHTML = '<div class="callout">Модули по запросу не найдены. Попробуйте очистить фильтр.</div>';
        return;
      }

      container.innerHTML = filtered.map(function (m) {
        const isBuiltin = m.source.indexOf("builtin") !== -1;
        const funcsHtml = m.funcs.map(function (fn) {
          return '<div class="sig-item">' + highlightULang(fn) + '</div>';
        }).join("");
        const exHtml = m.example
          ? '<div class="code-block" style="margin-top:14px;margin-bottom:0">' +
              '<div class="code-header"><span class="code-lang">' + SVG.code + ' Пример: ' + escHtml(m.name) + '</span>' +
              '<button class="copy-btn" type="button">' + SVG.copy + '<span>Копировать</span></button></div>' +
              '<pre data-lang="ulang">' + escHtml(m.example) + '</pre>' +
            '</div>'
          : "";

        return '<article class="module-card" id="mod-' + escHtml(m.name.replace(/[^a-zA-Z0-9]/g, "-")) + '">' +
          '<div class="module-card-head">' +
            '<span class="module-name">' + SVG.code + '<span>' + escHtml(m.name) + '</span></span>' +
            '<div class="module-badges">' +
              '<span class="badge ' + (isBuiltin ? "builtin" : "") + '">' + escHtml(m.source) + '</span>' +
              '<span class="badge gold">' + m.funcs.length + ' API</span>' +
            '</div>' +
          '</div>' +
          '<div class="module-card-body">' +
            '<p class="module-desc">' + escHtml(m.desc) + '</p>' +
            '<div class="sig-grid">' + funcsHtml + '</div>' +
            exHtml +
          '</div>' +
        '</article>';
      }).join("");

      applyCodeHighlighting(container);
      wireCopyButtons(container);
    }

    filterBtns.forEach(function (btn) {
      btn.addEventListener("click", function () {
        currentCat = btn.dataset.stdlibCat;
        filterBtns.forEach(function (b) { b.classList.toggle("active", b === btn); });
        render();
      });
    });

    if (searchInput) {
      searchInput.addEventListener("input", render);
    }
    render();
  }

  // === Examples Page Renderer ===
  function setupExamplesPage() {
    const container = document.getElementById("examples-container");
    if (!container || !Array.isArray(window.ULANG_EXAMPLES)) return;

    const searchInput = document.getElementById("examples-search");
    const countEl = document.getElementById("examples-count");
    const filterBtns = document.querySelectorAll("[data-ex-cat]");
    let currentCat = "all";

    function render() {
      const q = (searchInput ? searchInput.value : "").trim().toLowerCase();
      const filtered = window.ULANG_EXAMPLES.filter(function (ex) {
        if (currentCat !== "all" && ex.category !== currentCat) return false;
        if (!q) return true;
        return ex.title.toLowerCase().includes(q) ||
          ex.desc.toLowerCase().includes(q) ||
          ex.code.toLowerCase().includes(q) ||
          ex.tags.some(function (t) { return t.toLowerCase().includes(q); });
      });

      if (countEl) {
        countEl.textContent = "Показано программ: " + filtered.length + " из " + window.ULANG_EXAMPLES.length;
      }

      if (!filtered.length) {
        container.innerHTML = '<div class="callout">Программы по запросу не найдены.</div>';
        return;
      }

      container.innerHTML = filtered.map(function (ex) {
        const tagsHtml = ex.tags.map(function (t) {
          return '<span class="badge">' + escHtml(t) + '</span>';
        }).join("");

        return '<article class="example-card" id="' + escHtml(ex.id) + '">' +
          '<div class="example-head">' +
            '<div>' +
              '<h3>' + escHtml(ex.title) + '</h3>' +
              '<p>' + escHtml(ex.desc) + '</p>' +
            '</div>' +
            '<div class="module-badges">' + tagsHtml + '</div>' +
          '</div>' +
          '<div class="code-block" style="margin:0;border:none;border-radius:0">' +
            '<div class="code-header">' +
              '<span class="code-lang">' + SVG.code + ' ULang++ (.upp)</span>' +
              '<button class="copy-btn" type="button">' + SVG.copy + '<span>Копировать</span></button>' +
            '</div>' +
            '<pre data-lang="ulang">' + escHtml(ex.code) + '</pre>' +
          '</div>' +
          '<div class="example-meta">' +
            '<span>' + SVG.terminal + ' <code>' + escHtml(ex.cmd) + '</code></span>' +
          '</div>' +
          '<pre class="example-output">' + escHtml(ex.output) + '</pre>' +
        '</article>';
      }).join("");

      applyCodeHighlighting(container);
      wireCopyButtons(container);
    }

    filterBtns.forEach(function (btn) {
      btn.addEventListener("click", function () {
        currentCat = btn.dataset.exCat;
        filterBtns.forEach(function (b) { b.classList.toggle("active", b === btn); });
        render();
      });
    });

    if (searchInput) {
      searchInput.addEventListener("input", render);
    }
    render();
  }

  // === Sidebar ScrollSpy ===
  function setupScrollSpy() {
    const links = document.querySelectorAll(".sidebar-nav a[href^='#']");
    if (!links.length) return;
    const targets = [];
    links.forEach(function (a) {
      const id = a.getAttribute("href").slice(1);
      const el = document.getElementById(id);
      if (el) targets.push({ a: a, el: el });
    });

    function onScroll() {
      const y = window.scrollY + 120;
      let active = targets[0];
      for (let i = 0; i < targets.length; i++) {
        if (targets[i].el.offsetTop <= y) active = targets[i];
      }
      links.forEach(function (l) { l.classList.remove("active"); });
      if (active) active.a.classList.add("active");
    }

    window.addEventListener("scroll", onScroll, { passive: true });
    onScroll();
  }

  // === Init ===
  document.addEventListener("DOMContentLoaded", function () {
    applyTheme(getPreferredTheme());

    document.querySelectorAll("[data-theme-toggle]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        const cur = document.documentElement.getAttribute("data-theme") || "light";
        applyTheme(cur === "dark" ? "light" : "dark");
      });
    });

    const menuBtn = document.querySelector("[data-mobile-menu]");
    const mainNav = document.querySelector(".main-nav");
    if (menuBtn && mainNav) {
      menuBtn.addEventListener("click", function () {
        mainNav.classList.toggle("open");
      });
    }

    applyCodeHighlighting(document);
    wireCopyButtons(document);
    setupSearchModal();
    setupHeroTerminal();
    setupStdlibPage();
    setupExamplesPage();
    setupScrollSpy();
  });
})();
