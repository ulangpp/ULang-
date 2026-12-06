// ULang++ Documentation — 2016 Sphinx Classic Controller
(function () {
  "use strict";

  const LANG = document.documentElement.lang === "en" ? "en" : "ru";
  const IS_EN = LANG === "en";

  const UI = IS_EN
    ? {
        copy: "Copy",
        searchResults: "Search results",
        close: "Close",
        noMatches: "No matches found.",
        stdlibSuffix: "standard library module",
        examplePrefix: "Example",
        modulesCount: function (a, b) { return "Modules: " + a + " of " + b; },
        programsCount: function (a, b) { return "Programs: " + a + " of " + b; },
        noteTitle: "Note",
        noModulesFound: "No modules matched the filter.",
        noProgramsFound: "No programs matched the filter.",
        colSig: "Function / Constant",
        colDoc: "Description",
        typesLabel: "Structs & types:",
        exampleUsage: "Usage example",
        linkToSection: "Link to this section",
        linkTitle: "Permalink",
        expectedOutput: "Expected output",
        expandSidebar: "Expand sidebar",
        collapseSidebar: "Collapse sidebar"
      }
    : {
        copy: "Копировать",
        searchResults: "Результаты поиска",
        close: "Закрыть",
        noMatches: "Совпадений не найдено.",
        stdlibSuffix: "модуль стандартной библиотеки",
        examplePrefix: "Пример",
        modulesCount: function (a, b) { return "Модулей: " + a + " из " + b; },
        programsCount: function (a, b) { return "Программ: " + a + " из " + b; },
        noteTitle: "Примечание",
        noModulesFound: "Модули по заданному фильтру не найдены.",
        noProgramsFound: "Программы не найдены.",
        colSig: "Функция / Константа",
        colDoc: "Описание",
        typesLabel: "Структуры и типы:",
        exampleUsage: "Пример использования",
        linkToSection: "Ссылка на этот раздел",
        linkTitle: "Ссылка",
        expectedOutput: "Ожидаемый вывод",
        expandSidebar: "Развернуть боковую панель",
        collapseSidebar: "Свернуть боковую панель"
      };

  function applyEnglishDataOverlay() {
    if (!IS_EN || !window.ULANG_I18N_EN) return;
    const en = window.ULANG_I18N_EN;
    if (Array.isArray(window.ULANG_STDLIB) && en.stdlib) {
      window.ULANG_STDLIB.forEach(function (m) {
        const t = en.stdlib[m.name];
        if (!t) return;
        if (t.desc) m.desc = t.desc;
        if (t.notes) m.notes = t.notes;
        if (Array.isArray(t.docs) && Array.isArray(m.funcs)) {
          m.funcs.forEach(function (fn, idx) {
            if (typeof fn === "object" && fn !== null && t.docs[idx]) {
              fn.doc = t.docs[idx];
            }
          });
        }
      });
    }
    if (Array.isArray(window.ULANG_EXAMPLES) && en.examples) {
      window.ULANG_EXAMPLES.forEach(function (ex) {
        const t = en.examples[ex.id];
        if (!t) return;
        if (t.title) ex.title = t.title;
        if (t.desc) ex.desc = t.desc;
      });
    }
    if (window.ULANG_STDLIB_EXAMPLES && en.stdlibExamples) {
      Object.keys(en.stdlibExamples).forEach(function (k) {
        window.ULANG_STDLIB_EXAMPLES[k] = en.stdlibExamples[k];
      });
    }
  }
  applyEnglishDataOverlay();

  const SVG = {
    copy: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="9" y="9" width="13" height="13" rx="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg>',
    check: '<svg class="icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2"><polyline points="20 6 9 17 4 12"/></svg>'
  };

  function escHtml(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  // === Theme Switcher (auto / light / dark) ===
  function resolveTheme(mode) {
    if (mode === "dark" || mode === "light") return mode;
    return window.matchMedia && window.matchMedia("(prefers-color-scheme: dark)").matches
      ? "dark"
      : "light";
  }

  function applyThemeMode(mode) {
    const chosen = mode || localStorage.getItem("ulang-docs-theme-mode") || "auto";
    localStorage.setItem("ulang-docs-theme-mode", chosen);
    const actual = resolveTheme(chosen);
    document.documentElement.setAttribute("data-theme", actual);
    document.querySelectorAll(".theme-selector").forEach(function (sel) {
      sel.value = chosen;
    });
  }

  applyThemeMode(localStorage.getItem("ulang-docs-theme-mode") || "auto");
  if (window.matchMedia) {
    window.matchMedia("(prefers-color-scheme: dark)").addEventListener("change", function () {
      if ((localStorage.getItem("ulang-docs-theme-mode") || "auto") === "auto") {
        applyThemeMode("auto");
      }
    });
  }

  // === ULang++ & Shell Syntax Highlighting ===
  const ULANG_KW = new Set([
    "func", "fn", "return", "if", "else", "elif", "while", "for", "loop", "foreach",
    "in", "break", "continue", "and", "or", "not", "true", "false", "null",
    "struct", "class", "extends", "pub", "public", "private", "const", "constexpr",
    "use", "as", "assert", "defer", "try", "catch", "finally", "throw", "match",
    "case", "err", "import", "enum", "interface", "trait", "async", "await", "self",
    "ba", "wait", "threads", "tx"
  ]);
  const ULANG_TYPES = new Set([
    "int", "float", "string", "bool", "list", "map", "blob", "secret", "json",
    "void", "any", "error", "Future"
  ]);
  const ULANG_BUILTINS = new Set([
    "print", "println", "input", "len", "push", "pop", "append", "keys", "values",
    "abs", "min", "max", "sleep", "exit", "type", "typeof", "exec",
    "json_encode", "json_decode", "json_query"
  ]);

  function highlightULang(raw) {
    const out = [];
    let i = 0;
    const n = raw.length;
    while (i < n) {
      const ch = raw[i];
      if (ch === "/" && raw[i + 1] === "/") {
        let j = i + 2;
        while (j < n && raw[j] !== "\n") j++;
        out.push('<span class="tok-com">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      if (ch === "/" && raw[i + 1] === "*") {
        let j = raw.indexOf("*/", i + 2);
        if (j === -1) j = n; else j += 2;
        out.push('<span class="tok-com">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      if (ch === '"' || ch === "'" || ch === "`") {
        const q = ch;
        let j = i + 1;
        while (j < n && raw[j] !== q) {
          if (raw[j] === "\\" && q !== "`") j += 2;
          else j++;
        }
        if (j < n) j++;
        out.push('<span class="tok-str">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      if (ch >= "0" && ch <= "9") {
        let j = i + 1;
        while (j < n && /[0-9._]/.test(raw[j])) j++;
        out.push('<span class="tok-num">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      if (/[a-zA-Z_]/.test(ch)) {
        let j = i + 1;
        while (j < n && /[a-zA-Z0-9_]/.test(raw[j])) j++;
        const w = raw.slice(i, j);
        if (w.startsWith("__") && w.endsWith("__")) {
          out.push('<span class="tok-const">' + escHtml(w) + "</span>");
        } else if (ULANG_KW.has(w)) {
          out.push('<span class="tok-kw">' + escHtml(w) + "</span>");
        } else if (ULANG_TYPES.has(w)) {
          out.push('<span class="tok-type">' + escHtml(w) + "</span>");
        } else if (ULANG_BUILTINS.has(w) || raw[j] === "(") {
          out.push('<span class="tok-fn">' + escHtml(w) + "</span>");
        } else {
          out.push(escHtml(w));
        }
        i = j;
        continue;
      }
      if (ch === "@") {
        let j = i + 1;
        while (j < n && /[a-zA-Z0-9_]/.test(raw[j])) j++;
        out.push('<span class="tok-type">' + escHtml(raw.slice(i, j)) + "</span>");
        i = j;
        continue;
      }
      out.push(escHtml(ch));
      i++;
    }
    return out.join("");
  }

  function highlightShell(raw) {
    const SH_CMDS = new Set([
      "ulang++", "u++", "upp", "ulang-lib", "ulib", "qemu-system-x86_64",
      "powershell", "make", "bash", "git", "Start-Process"
    ]);
    return raw.split("\n").map(function (line) {
      const trimmed = line.trim();
      if (trimmed.startsWith("#")) {
        return '<span class="tok-com">' + escHtml(line) + "</span>";
      }
      const out = [];
      let i = 0;
      const n = line.length;
      while (i < n) {
        const ch = line[i];
        if (ch === '"' || ch === "'") {
          const q = ch;
          let j = i + 1;
          while (j < n && line[j] !== q) j++;
          if (j < n) j++;
          out.push('<span class="tok-str">' + escHtml(line.slice(i, j)) + "</span>");
          i = j;
          continue;
        }
        if (ch === "#") {
          out.push('<span class="tok-com">' + escHtml(line.slice(i)) + "</span>");
          break;
        }
        if (ch === "-" && (i === 0 || /\s/.test(line[i - 1]))) {
          let j = i + 1;
          while (j < n && /[a-zA-Z0-9_-]/.test(line[j])) j++;
          out.push('<span class="tok-fn">' + escHtml(line.slice(i, j)) + "</span>");
          i = j;
          continue;
        }
        if (/[a-zA-Z0-9_.\+]/.test(ch)) {
          let j = i + 1;
          while (j < n && /[a-zA-Z0-9_.\+-]/.test(line[j])) j++;
          const tok = line.slice(i, j);
          if (SH_CMDS.has(tok)) {
            out.push('<span class="tok-kw">' + escHtml(tok) + "</span>");
          } else {
            out.push(escHtml(tok));
          }
          i = j;
          continue;
        }
        out.push(escHtml(ch));
        i++;
      }
      return out.join("");
    }).join("\n");
  }

  function enhanceCodeBlocks(root) {
    const scope = root || document;
    scope.querySelectorAll("div.highlight pre[data-lang]").forEach(function (pre) {
      if (pre.dataset.highlighted === "1") return;
      const raw = pre.textContent;
      pre.dataset.raw = raw;
      const lang = pre.dataset.lang;
      if (lang === "ulang" || lang === "upp") {
        pre.innerHTML = highlightULang(raw);
      } else if (lang === "bash" || lang === "sh" || lang === "powershell") {
        pre.innerHTML = highlightShell(raw);
      }
      pre.dataset.highlighted = "1";

      const hl = pre.closest("div.highlight");
      if (hl && !hl.querySelector(".copybutton")) {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "copybutton";
        btn.title = UI.copy;
        btn.innerHTML = SVG.copy;
        btn.addEventListener("click", function () {
          navigator.clipboard.writeText(pre.dataset.raw || pre.textContent).then(function () {
            btn.classList.add("copied");
            btn.innerHTML = SVG.check;
            setTimeout(function () {
              btn.classList.remove("copied");
              btn.innerHTML = SVG.copy;
            }, 1400);
          });
        });
        hl.appendChild(btn);
      }
    });
  }

  // === Inline Sphinx Search ===
  function buildIndex() {
    const items = IS_EN
      ? [
          { title: "Language: Program structure & block syntax", sub: "language.html#structure", url: "language.html#structure" },
          { title: "Language: Variables, const & constexpr", sub: "language.html#variables", url: "language.html#variables" },
          { title: "Language: Strings, quotes (\", ', ''', \"\"\", `, r, f)", sub: "language.html#strings-quotes", url: "language.html#strings-quotes" },
          { title: "Language: Numbers & suffixes (ms, s, KB, MB, GB)", sub: "language.html#numbers-suffixes", url: "language.html#numbers-suffixes" },
          { title: "Language: Brackets ({}, (), [], <>) & delimiters", sub: "language.html#brackets-syntax", url: "language.html#brackets-syntax" },
          { title: "Language: Dunder variables (__version__, __os__, __line__, ...)", sub: "language.html#dunder", url: "language.html#dunder" },
          { title: "Language: Type system & Union types", sub: "language.html#types", url: "language.html#types" },
          { title: "Language: Operators & streams (?>>>, >>, ..=)", sub: "language.html#operators", url: "language.html#operators" },
          { title: "Language: Conditions (if, elif, else, match)", sub: "language.html#conditions", url: "language.html#conditions" },
          { title: "Language: Loops (for, foreach, while, loop, break, continue)", sub: "language.html#loops", url: "language.html#loops" },
          { title: "Language: Functions, Generics [T], overloading & TCO", sub: "language.html#functions", url: "language.html#functions" },
          { title: "Language: Structs, classes, interfaces & operators", sub: "language.html#oop", url: "language.html#oop" },
          { title: "Language: Pipelines, background tasks & async/await", sub: "language.html#concurrency", url: "language.html#concurrency" },
          { title: "Language: Native OS multithreading (std.threading) & atomics", sub: "language.html#multithreading", url: "language.html#multithreading" },
          { title: "Language: Exception handling (try / catch / finally / throw)", sub: "language.html#async-try-catch", url: "language.html#async-try-catch" },
          { title: "Language: Memory (std.mem), defer & RAII destructors", sub: "language.html#errors", url: "language.html#errors" },
          { title: "Language: Modules, packages & DLL/.so", sub: "language.html#modules", url: "language.html#modules" },
          { title: "Language: Builtin functions", sub: "language.html#builtins", url: "language.html#builtins" },
          { title: "Language: IR Optimizer passes", sub: "language.html#optimizer", url: "language.html#optimizer" },
          { title: "CLI: Graphical installer (ULangSetup.exe) & Linux install.sh", sub: "cli.html#installer", url: "cli.html#installer" },
          { title: "CLI: Build, commands (build/run/check/ir/parse/lex)", sub: "cli.html#commands", url: "cli.html#commands" },
          { title: "CLI: Target platforms & architectures", sub: "cli.html#targets", url: "cli.html#targets" },
          { title: "CLI: Shared libraries (--dll) & ulang-lib packages", sub: "cli.html#pkg", url: "cli.html#pkg" },
          { title: "User Libraries: Structure, ulang.pkg manifest, ULangLibs & ulang-lib", sub: "userlibs.html#overview", url: "userlibs.html#overview" },
          { title: "User Libraries: Creating, installing (--system, -r) & search order", sub: "userlibs.html#installing", url: "userlibs.html#installing" },
          { title: "OS Dev: Multiboot 1+2, VGA 0xB8000, COM1 0x3F8", sub: "osdev.html#boot", url: "osdev.html#boot" },
          { title: "OS Dev: Ring-0 intrinsics std.cpu (incl. ud2) & MMIO", sub: "osdev.html#intrinsics", url: "osdev.html#intrinsics" },
          { title: "OS Dev: UEFI applications (--efi) & QEMU", sub: "osdev.html#uefi", url: "osdev.html#uefi" }
        ]
      : [
          { title: "Язык: Структура и синтаксис блоков", sub: "language.html#structure", url: "language.html#structure" },
          { title: "Язык: Переменные, const и constexpr", sub: "language.html#variables", url: "language.html#variables" },
          { title: "Язык: Строки, кавычки (\", ', ''', \"\"\", `, r, f)", sub: "language.html#strings-quotes", url: "language.html#strings-quotes" },
          { title: "Язык: Числа и суффиксы (ms, s, KB, MB, GB)", sub: "language.html#numbers-suffixes", url: "language.html#numbers-suffixes" },
          { title: "Язык: Скобки ({}, (), [], <>) и пунктуация", sub: "language.html#brackets-syntax", url: "language.html#brackets-syntax" },
          { title: "Язык: Dunder-переменные (__version__, __os__, __line__, ...)", sub: "language.html#dunder", url: "language.html#dunder" },
          { title: "Язык: Система типов и Union types", sub: "language.html#types", url: "language.html#types" },
          { title: "Язык: Операторы и потоки (?>>>, >>, ..=)", sub: "language.html#operators", url: "language.html#operators" },
          { title: "Язык: Условия (if, elif, else, match)", sub: "language.html#conditions", url: "language.html#conditions" },
          { title: "Язык: Циклы (for, foreach, while, loop, break, continue)", sub: "language.html#loops", url: "language.html#loops" },
          { title: "Язык: Функции, Generics [T], перегрузка и TCO", sub: "language.html#functions", url: "language.html#functions" },
          { title: "Язык: Структуры, классы, интерфейсы и операторы", sub: "language.html#oop", url: "language.html#oop" },
          { title: "Язык: Конвейеры, ba/wait и асинхронность", sub: "language.html#concurrency", url: "language.html#concurrency" },
          { title: "Язык: Нативная многопоточность (std.threading) и атомики", sub: "language.html#multithreading", url: "language.html#multithreading" },
          { title: "Язык: Обработка ошибок (try / catch / finally / throw)", sub: "language.html#async-try-catch", url: "language.html#async-try-catch" },
          { title: "Язык: Ресурсы (defer/RAII) и память", sub: "language.html#errors", url: "language.html#errors" },
          { title: "Язык: Модули, пакеты и DLL/.so", sub: "language.html#modules", url: "language.html#modules" },
          { title: "Язык: Встроенные функции", sub: "language.html#builtins", url: "language.html#builtins" },
          { title: "Язык: Оптимизации IR", sub: "language.html#optimizer", url: "language.html#optimizer" },
          { title: "CLI: Графический инсталлятор (ULangSetup.exe) и Linux install.sh", sub: "cli.html#installer", url: "cli.html#installer" },
          { title: "CLI: Установка, команды build/run/check/ir/parse/lex", sub: "cli.html#commands", url: "cli.html#commands" },
          { title: "CLI: Целевые платформы и архитектуры", sub: "cli.html#targets", url: "cli.html#targets" },
          { title: "CLI: Сборка DLL и пакетный менеджер ulang-lib", sub: "cli.html#pkg", url: "cli.html#pkg" },
          { title: "Пользовательские библиотеки: устройство, ulang.pkg и ULangLibs", sub: "userlibs.html#overview", url: "userlibs.html#overview" },
          { title: "Пользовательские библиотеки: создание, установка ulang-lib и импорт", sub: "userlibs.html#installing", url: "userlibs.html#installing" },
          { title: "OS Dev: Multiboot 1+2, VGA 0xB8000, COM1 0x3F8", sub: "osdev.html#boot", url: "osdev.html#boot" },
          { title: "OS Dev: Ring-0 интринсики std.cpu (вкл. ud2) и MMIO", sub: "osdev.html#intrinsics", url: "osdev.html#intrinsics" },
          { title: "OS Dev: UEFI приложения (--efi) и QEMU", sub: "osdev.html#uefi", url: "osdev.html#uefi" }
        ];
    if (Array.isArray(window.ULANG_STDLIB)) {
      window.ULANG_STDLIB.forEach(function (m) {
        items.push({
          title: m.name + " — " + UI.stdlibSuffix,
          sub: m.desc.slice(0, 100),
          url: "stdlib.html?q=" + encodeURIComponent(m.name)
        });
      });
    }
    if (Array.isArray(window.ULANG_EXAMPLES)) {
      window.ULANG_EXAMPLES.forEach(function (ex) {
        items.push({
          title: UI.examplePrefix + ": " + ex.title,
          sub: ex.cmd,
          url: "examples.html#" + ex.id
        });
      });
    }
    return items;
  }

  function setupInlineSearch() {
    const forms = document.querySelectorAll("form.inline-search, form.search");
    const box = document.getElementById("search-results-box");
    if (!forms.length || !box) return;
    const index = buildIndex();

    function runSearch(qRaw) {
      const q = (qRaw || "").trim().toLowerCase();
      if (!q) {
        box.classList.remove("open");
        box.innerHTML = "";
        return;
      }
      const hits = index.filter(function (it) {
        return it.title.toLowerCase().includes(q) || it.sub.toLowerCase().includes(q);
      }).slice(0, 20);

      let html = '<div style="display:flex;justify-content:space-between;align-items:center">' +
        '<strong>' + UI.searchResults + ': "' + escHtml(qRaw) + '" (' + hits.length + ')</strong>' +
        '<button type="button" class="classic-tab" id="close-search-box">' + UI.close + '</button></div>';
      if (!hits.length) {
        html += "<p>" + UI.noMatches + "</p>";
      } else {
        html += '<ul class="search">' + hits.map(function (h) {
          return '<li><a href="' + h.url + '">' + escHtml(h.title) + '</a> — <span>' + escHtml(h.sub) + "</span></li>";
        }).join("") + "</ul>";
      }
      box.innerHTML = html;
      box.classList.add("open");
      const closeBtn = document.getElementById("close-search-box");
      if (closeBtn) {
        closeBtn.addEventListener("click", function () {
          box.classList.remove("open");
        });
      }
    }

    forms.forEach(function (form) {
      form.addEventListener("submit", function (e) {
        e.preventDefault();
        const inp = form.querySelector("input[type='search'], input[type='text']");
        if (inp) runSearch(inp.value);
      });
    });
  }

  // === Stdlib Classic Renderer (dl.py.module) ===
  function setupStdlib() {
    const container = document.getElementById("stdlib-container");
    if (!container || !Array.isArray(window.ULANG_STDLIB)) return;
    const searchInput = document.getElementById("stdlib-search");
    const countEl = document.getElementById("stdlib-count");
    const tabs = document.querySelectorAll("[data-stdlib-cat]");
    let cat = "all";

    const params = new URLSearchParams(window.location.search);
    if (params.get("q") && searchInput) searchInput.value = params.get("q");

    function render() {
      const q = (searchInput ? searchInput.value : "").trim().toLowerCase();
      const list = window.ULANG_STDLIB.filter(function (m) {
        if (cat !== "all" && m.category !== cat) return false;
        if (!q) return true;
        return m.name.toLowerCase().includes(q) ||
          m.desc.toLowerCase().includes(q) ||
          m.funcs.some(function (f) {
            if (typeof f === "string") return f.toLowerCase().includes(q);
            return f.sig.toLowerCase().includes(q) || (f.doc && f.doc.toLowerCase().includes(q));
          });
      });

      if (countEl) countEl.textContent = UI.modulesCount(list.length, window.ULANG_STDLIB.length);
      if (!list.length) {
        container.innerHTML = '<div class="admonition note"><p class="admonition-title">' + UI.noteTitle + '</p><p>' + UI.noModulesFound + '</p></div>';
        return;
      }

      container.innerHTML = list.map(function (m) {
        const sigRows = m.funcs.map(function (fn) {
          if (typeof fn === "string") {
            return '<tr><td class="sig-col"><code>' + highlightULang(fn) + "</code></td><td>—</td></tr>";
          }
          return '<tr><td class="sig-col"><code>' + highlightULang(fn.sig) + "</code></td><td>" +
            escHtml(fn.doc || "") + "</td></tr>";
        }).join("");
        const sigTable = '<div class="responsive-table__container"><table class="docutils stdlib-table">' +
          '<thead><tr><th>' + UI.colSig + '</th><th>' + UI.colDoc + '</th></tr></thead>' +
          "<tbody>" + sigRows + "</tbody></table></div>";
        const structsHtml = Array.isArray(m.structs) && m.structs.length
          ? '<p style="margin:6px 0 8px"><strong>' + UI.typesLabel + '</strong> ' +
            m.structs.map(function (st) { return "<code>" + escHtml(st) + "</code>"; }).join(", ") + "</p>"
          : "";
        const notesHtml = m.notes
          ? '<div class="admonition note"><p class="admonition-title">' + UI.noteTitle + '</p><p>' + escHtml(m.notes) + "</p></div>"
          : "";
        const exCode = m.example || (window.ULANG_STDLIB_EXAMPLES && window.ULANG_STDLIB_EXAMPLES[m.name]) || "";
        const ex = exCode
          ? '<div class="highlight-block"><div class="code-block-caption">' + UI.exampleUsage + ': ' + escHtml(m.name) + '</div>' +
            '<div class="highlight"><pre data-lang="ulang">' + escHtml(exCode) + "</pre></div></div>"
          : "";
        const slug = "mod-" + m.name.replace(/[^a-zA-Z0-9]/g, "-");
        return '<dl class="py module" id="' + escHtml(slug) + '">' +
          '<dt><code>' + escHtml(m.name) + '</code> <span class="mod-meta">[' + escHtml(m.source) + ', ' + m.funcs.length + ' API]</span>' +
          '<a class="headerlink" href="#' + escHtml(slug) + '" title="' + UI.linkToSection + '">¶</a></dt>' +
          '<dd><p class="mod-desc">' + escHtml(m.desc) + "</p>" + structsHtml + sigTable + notesHtml + ex + "</dd></dl>";
      }).join("");

      enhanceCodeBlocks(container);

      const sbList = document.getElementById("stdlib-sidebar-list");
      if (sbList) {
        sbList.innerHTML = list.map(function (m) {
          const slug = "mod-" + m.name.replace(/[^a-zA-Z0-9]/g, "-");
          return '<li><a href="#' + escHtml(slug) + '">' + escHtml(m.name) + "</a></li>";
        }).join("");
        wireSmoothAnchorLinks(sbList);
      }
    }

    tabs.forEach(function (btn) {
      btn.addEventListener("click", function () {
        cat = btn.dataset.stdlibCat;
        tabs.forEach(function (b) { b.classList.toggle("active", b === btn); });
        render();
      });
    });
    if (searchInput) searchInput.addEventListener("input", render);
    render();
  }

  // === Examples Classic Renderer ===
  function setupExamples() {
    const container = document.getElementById("examples-container");
    if (!container || !Array.isArray(window.ULANG_EXAMPLES)) return;
    const searchInput = document.getElementById("examples-search");
    const countEl = document.getElementById("examples-count");
    const tabs = document.querySelectorAll("[data-ex-cat]");
    let cat = "all";

    const params = new URLSearchParams(window.location.search);
    if (params.get("q") && searchInput) searchInput.value = params.get("q");

    function render() {
      const q = (searchInput ? searchInput.value : "").trim().toLowerCase();
      const list = window.ULANG_EXAMPLES.filter(function (ex) {
        if (cat !== "all" && ex.category !== cat) return false;
        if (!q) return true;
        return ex.title.toLowerCase().includes(q) ||
          ex.desc.toLowerCase().includes(q) ||
          ex.code.toLowerCase().includes(q) ||
          ex.tags.some(function (t) { return t.toLowerCase().includes(q); });
      });

      if (countEl) countEl.textContent = UI.programsCount(list.length, window.ULANG_EXAMPLES.length);
      if (!list.length) {
        container.innerHTML = '<div class="admonition note"><p class="admonition-title">' + UI.noteTitle + '</p><p>' + UI.noProgramsFound + '</p></div>';
        return;
      }

      container.innerHTML = list.map(function (ex) {
        return '<section id="' + escHtml(ex.id) + '" style="margin-bottom:24px">' +
          '<h2>' + escHtml(ex.title) + '<a class="headerlink" href="#' + escHtml(ex.id) + '" title="' + UI.linkTitle + '">¶</a></h2>' +
          '<p>' + escHtml(ex.desc) + ' <code>[' + escHtml(ex.tags.join(", ")) + ']</code></p>' +
          '<div class="highlight-block">' +
            '<div class="code-block-caption">' + escHtml(ex.cmd) + '</div>' +
            '<div class="highlight"><pre data-lang="ulang">' + escHtml(ex.code) + '</pre></div>' +
          '</div>' +
          '<div class="highlight-block">' +
            '<div class="code-block-caption">' + UI.expectedOutput + '</div>' +
            '<div class="highlight"><pre>' + escHtml(ex.output) + '</pre></div>' +
          '</div>' +
        '</section>';
      }).join("");

      enhanceCodeBlocks(container);

      const exList = document.getElementById("examples-sidebar-list");
      if (exList) {
        exList.innerHTML = list.map(function (ex) {
          return '<li><a href="#' + escHtml(ex.id) + '">' + escHtml(ex.title) + "</a></li>";
        }).join("");
        wireSmoothAnchorLinks(exList);
      }
    }

    tabs.forEach(function (btn) {
      btn.addEventListener("click", function () {
        cat = btn.dataset.exCat;
        tabs.forEach(function (b) { b.classList.toggle("active", b === btn); });
        render();
      });
    });
    if (searchInput) searchInput.addEventListener("input", render);
    render();
  }

  let scrollAnimId = 0;

  function smoothScrollToY(targetY, durationMs) {
    if (scrollAnimId) cancelAnimationFrame(scrollAnimId);
    const startY = window.scrollY || window.pageYOffset || 0;
    const maxY = Math.max(0, document.documentElement.scrollHeight - window.innerHeight);
    const destY = Math.min(Math.max(0, targetY), maxY);
    const delta = destY - startY;
    if (Math.abs(delta) < 2) {
      window.scrollTo(0, destY);
      return;
    }
    const startTime = performance.now();
    const dur = durationMs || 460;

    function step(now) {
      const elapsed = now - startTime;
      const t = Math.min(1, elapsed / dur);
      const ease = t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
      const nextY = Math.round(startY + delta * ease);
      try {
        window.scrollTo({ top: nextY, behavior: "instant" });
      } catch (err) {
        window.scrollTo(0, nextY);
      }
      if (t < 1) {
        scrollAnimId = requestAnimationFrame(step);
      } else {
        scrollAnimId = 0;
      }
    }
    scrollAnimId = requestAnimationFrame(step);
  }

  function focusAndHighlightTarget(id) {
    if (!id) return;
    const target = document.getElementById(id);
    if (!target) return;
    const offset = window.innerWidth <= 1023 ? 52 : 16;
    const rect = target.getBoundingClientRect();
    const targetY = (window.scrollY || window.pageYOffset || 0) + rect.top - offset;
    smoothScrollToY(targetY, 460);

    const flashEl = target.matches("h1, h2, h3, h4, dt")
      ? target
      : (target.querySelector("h1, h2, h3, h4, dt") || target);
    flashEl.classList.remove("section-flash");
    void flashEl.offsetWidth;
    flashEl.classList.add("section-flash");
    if (flashEl !== target && target.matches("section, dl")) {
      target.classList.remove("section-flash");
      void target.offsetWidth;
      target.classList.add("section-flash");
      setTimeout(function () { target.classList.remove("section-flash"); }, 2500);
    }
    setTimeout(function () { flashEl.classList.remove("section-flash"); }, 2500);

    document.querySelectorAll(".sphinxsidebar a").forEach(function (link) {
      link.classList.toggle("active", link.getAttribute("href") === "#" + id);
    });
  }

  function wireSmoothAnchorLinks(root) {
    const scope = root || document;
    scope.querySelectorAll('a[href^="#"]').forEach(function (a) {
      if (a.dataset.smoothWired === "1") return;
      a.dataset.smoothWired = "1";
      a.addEventListener("click", function (e) {
        const href = a.getAttribute("href");
        if (!href || href.length < 2) return;
        const id = decodeURIComponent(href.slice(1));
        const target = document.getElementById(id);
        if (!target) return;
        e.preventDefault();
        history.pushState(null, "", "#" + encodeURIComponent(id));
        focusAndHighlightTarget(id);
        const menuWrapper = document.querySelector(".menu-wrapper");
        if (menuWrapper) menuWrapper.classList.remove("open");
      });
    });
  }

  function switchLanguageTo(targetLang) {
    const lang = targetLang === "en" ? "en" : "ru";
    localStorage.setItem("ulang-docs-lang", lang);
    if (lang === LANG) return;
    const path = window.location.pathname;
    let file = path.substring(path.lastIndexOf("/") + 1);
    if (!file) file = "index.html";
    else if (file.indexOf(".") === -1) file += ".html";

    const params = new URLSearchParams(window.location.search || "");
    const activeSearch = document.getElementById("stdlib-search") || document.getElementById("examples-search");
    if (activeSearch && activeSearch.value.trim()) {
      params.set("q", activeSearch.value.trim());
    }
    const qs = params.toString();
    const search = qs ? ("?" + qs) : "";
    const hash = window.location.hash || "";
    const dest = (lang === "en" ? (IS_EN ? "" : "en/") : (IS_EN ? "../" : "")) + file + search + hash;
    window.location.replace(dest);
  }

  document.addEventListener("change", function (e) {
    const t = e.target;
    if (!t || !t.classList) return;
    if (t.classList.contains("theme-selector")) {
      applyThemeMode(t.value);
    } else if (t.classList.contains("lang-selector")) {
      switchLanguageTo(t.value);
    }
  });

  // === Sidebar collapse & Mobile menu & ScrollSpy ===
  function setupNavigation() {
    wireSmoothAnchorLinks(document);
    if (window.location.hash && window.location.hash.length > 1) {
      setTimeout(function () {
        focusAndHighlightTarget(decodeURIComponent(window.location.hash.slice(1)));
      }, 60);
    }
    document.querySelectorAll(".lang-selector").forEach(function (sel) {
      sel.value = LANG;
    });

    const sidebar = document.querySelector("div.sphinxsidebar");
    const sbBtn = document.getElementById("sidebarbutton");
    if (sidebar && sbBtn) {
      sbBtn.addEventListener("click", function () {
        const collapsed = sidebar.classList.toggle("collapsed");
        sbBtn.querySelector("span").textContent = collapsed ? "»" : "«";
        sbBtn.title = collapsed ? UI.expandSidebar : UI.collapseSidebar;
      });
    }

    const mobToggle = document.querySelector(".mobile-menu-toggle");
    const menuWrapper = document.querySelector(".menu-wrapper");
    if (mobToggle && menuWrapper) {
      mobToggle.addEventListener("click", function () {
        menuWrapper.classList.toggle("open");
      });
    }

    const links = document.querySelectorAll(".sphinxsidebar a[href^='#']");
    if (links.length) {
      const items = [];
      links.forEach(function (a) {
        const el = document.getElementById(a.getAttribute("href").slice(1));
        if (el) items.push({ a: a, el: el });
      });
      function onScroll() {
        const y = window.scrollY + 60;
        let cur = items[0];
        for (let i = 0; i < items.length; i++) {
          if (items[i].el.offsetTop <= y) cur = items[i];
        }
        links.forEach(function (l) { l.classList.remove("active"); });
        if (cur) cur.a.classList.add("active");
      }
      window.addEventListener("scroll", onScroll, { passive: true });
      onScroll();
    }
  }

  document.addEventListener("DOMContentLoaded", function () {
    applyThemeMode(localStorage.getItem("ulang-docs-theme-mode") || "auto");
    setupNavigation();
    enhanceCodeBlocks(document);
    setupInlineSearch();
    setupStdlib();
    setupExamples();
  });
})();
