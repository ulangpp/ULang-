'use strict';

const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const path = require('path');

const STDLIB = require('./stdlib_data.json');
const { SEMANTIC_LEGEND, getDocumentIndex, dropDocumentIndex } = require('./scope_index');
const { createVarColorizer } = require('./var_colors');

const KEYWORDS = [
  { name: 'func', doc: 'Declare a function or destructor (`func ~Type(self: Type)`).' },
  { name: 'fn', doc: 'Alias for `func`.' },
  { name: 'pub', doc: 'Export a declaration from the current module.' },
  { name: 'struct', doc: 'Declare a value/record structure.' },
  { name: 'class', doc: 'Declare a class (`class Child extends Base`).' },
  { name: 'extends', doc: 'Specify base class for single inheritance.' },
  { name: 'enum', doc: 'Declare an enumeration / algebraic data type.' },
  { name: 'interface', doc: 'Declare a static interface contract.' },
  { name: 'trait', doc: 'Alias for `interface`.' },
  { name: 'const', doc: 'Declare an immutable constant (reassignment rejected at typecheck).' },
  { name: 'constexpr', doc: 'Compile-time evaluated integer constant inlined into IR.' },
  { name: 'use', doc: 'Import a `std.*` or local `.upp` module.' },
  { name: 'as', doc: 'Alias an imported module (`use std.string as str`).' },
  { name: 'defer', doc: 'Schedule cleanup expression on every exit path of the current function.' },
  { name: 'match', doc: 'Pattern-match an expression against arms.' },
  { name: 'try', doc: 'Begin an exception-handling block.' },
  { name: 'catch', doc: 'Catch exceptions (`catch (e)` or typed `catch (e: Type)`).' },
  { name: 'finally', doc: 'Run cleanup block on both normal and exception paths.' },
  { name: 'throw', doc: 'Throw an error value and unwind destructors.' },
  { name: 'loop', doc: 'Infinite loop (`loop { ... }`).' },
  { name: 'for', doc: 'Iterate over a range (`0..n`, `0..=n`) or collection.' },
  { name: 'while', doc: 'Conditional loop.' },
  { name: 'if', doc: 'Conditional branch (condition must be `bool`).' },
  { name: 'elif', doc: 'Else-if conditional branch.' },
  { name: 'else', doc: 'Fallback branch.' },
  { name: 'return', doc: 'Return from the current function.' },
  { name: 'break', doc: 'Exit the nearest enclosing loop.' },
  { name: 'continue', doc: 'Skip to the next iteration of the nearest loop.' },
  { name: 'assert', doc: 'Runtime assertion checking a boolean condition.' },
  { name: 'async', doc: 'Asynchronous function modifier.' },
  { name: 'await', doc: 'Await an asynchronous task.' },
  { name: 'ba', doc: 'Background async task block.' },
  { name: 'threads', doc: 'Thread-pool concurrent block.' },
  { name: 'and', doc: 'Logical conjunction.' },
  { name: 'or', doc: 'Logical disjunction.' },
  { name: 'not', doc: 'Logical negation.' },
  { name: 'true', doc: 'Boolean true literal.' },
  { name: 'false', doc: 'Boolean false literal.' },
  { name: 'null', doc: 'Null literal.' }
];

const PRIMITIVE_TYPES = [
  'int', 'float', 'string', 'bool', 'list', 'map', 'blob', 'secret', 'json', 'void', 'any'
];

const KEYWORD_DOCS = new Map(KEYWORDS.map(k => [k.name, k.doc]));

/** @type {vscode.DiagnosticCollection} */
let diagnosticCollection;
/** @type {vscode.StatusBarItem} */
let statusBarItem;
/** @type {vscode.Terminal | undefined} */
let sharedTerminal;
/** @type {Map<string, NodeJS.Timeout>} */
const pendingChecks = new Map();
/** @type {Map<string, string>} */
const previewContents = new Map();

const previewEmitter = new vscode.EventEmitter();

function getConfig() {
  return vscode.workspace.getConfiguration('ulangpp');
}

function resolveCompilerPath(docUri) {
  const configured = (getConfig().get('compilerPath') || 'ulang++').trim();
  if (configured && configured !== 'ulang++') {
    return configured;
  }

  const folder = docUri
    ? vscode.workspace.getWorkspaceFolder(docUri)
    : (vscode.workspace.workspaceFolders && vscode.workspace.workspaceFolders[0]);

  if (folder) {
    const candidates = [
      path.join(folder.uri.fsPath, 'compiler', 'build', 'ulang++.exe'),
      path.join(folder.uri.fsPath, 'compiler', 'build', 'ulang++'),
      path.join(folder.uri.fsPath, 'result', 'ulang++.exe'),
      path.join(folder.uri.fsPath, 'result', 'ulang++')
    ];
    for (const candidate of candidates) {
      if (fs.existsSync(candidate)) {
        return candidate;
      }
    }
  }
  return 'ulang++';
}

function execCompiler(args, cwd, docUri) {
  const compiler = resolveCompilerPath(docUri);
  return new Promise((resolve) => {
    cp.execFile(
      compiler,
      args,
      { cwd: cwd || undefined, maxBuffer: 4 * 1024 * 1024, timeout: 10000 },
      (err, stdout, stderr) => {
        resolve({
          code: err && typeof err.code === 'number' ? err.code : (err ? 1 : 0),
          stdout: stdout || '',
          stderr: stderr || '',
          notFound: Boolean(err && err.code === 'ENOENT')
        });
      }
    );
  });
}

function parseCompilerDiagnostics(output, targetDoc) {
  const diagnostics = [];
  const lines = output.replace(/\r\n/g, '\n').split('\n');

  let current = null;
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];

    // Match: error[SyntaxError]: message
    const errMatch = /^error(?:\[[^\]]+\])?:\s*(.+)$/.exec(line);
    if (errMatch) {
      if (current) diagnostics.push(current);
      current = {
        message: errMatch[1].trim(),
        line: 0,
        col: 0,
        length: 1,
        help: ''
      };
      continue;
    }

    // Match: --> file:line:col
    const locMatch = /^\s*-->\s*(.+):(\d+):(\d+)\s*$/.exec(line);
    if (locMatch && current) {
      current.line = Math.max(0, parseInt(locMatch[2], 10) - 1);
      current.col = Math.max(0, parseInt(locMatch[3], 10) - 1);
      continue;
    }

    // Match caret line:   |   ^^^
    const caretMatch = /^\s*\|\s*(\^+)\s*$/.exec(line);
    if (caretMatch && current) {
      current.length = Math.max(1, caretMatch[1].length);
      continue;
    }

    // Match help line:   = help: suggestion
    const helpMatch = /^\s*=\s*help:\s*(.+)$/.exec(line);
    if (helpMatch && current) {
      current.help = helpMatch[1].trim();
      continue;
    }

    // Fallback format: file:line:col: message
    const plainMatch = /^(.+):(\d+):(\d+):\s*(.+)$/.exec(line);
    if (plainMatch && !current) {
      const l = Math.max(0, parseInt(plainMatch[2], 10) - 1);
      const c = Math.max(0, parseInt(plainMatch[3], 10) - 1);
      const range = new vscode.Range(l, c, l, c + 1);
      diagnostics.push({
        message: plainMatch[4].trim(),
        line: l,
        col: c,
        length: 1,
        help: ''
      });
    }
  }
  if (current) diagnostics.push(current);

  return diagnostics.map(d => {
    const lineIdx = Math.min(d.line, Math.max(0, targetDoc.lineCount - 1));
    const lineText = targetDoc.lineAt(lineIdx).text;
    const startCol = Math.min(d.col, lineText.length);
    const endCol = Math.min(startCol + d.length, Math.max(startCol + 1, lineText.length));
    const range = new vscode.Range(lineIdx, startCol, lineIdx, endCol);
    const fullMsg = d.help ? `${d.message}\nhelp: ${d.help}` : d.message;
    const diag = new vscode.Diagnostic(range, fullMsg, vscode.DiagnosticSeverity.Error);
    diag.source = 'ulang++';
    return diag;
  });
}

async function runDiagnostics(doc) {
  if (!doc || doc.languageId !== 'ulang' || doc.uri.scheme !== 'file') {
    return;
  }

  const fsPath = doc.uri.fsPath;
  const dir = path.dirname(fsPath);
  let checkTarget = fsPath;
  let tempFile = null;

  if (doc.isDirty) {
    tempFile = path.join(dir, `.ulang_tmp_check_${process.pid}.upp`);
    try {
      fs.writeFileSync(tempFile, doc.getText(), 'utf8');
      checkTarget = tempFile;
    } catch {
      tempFile = null;
      checkTarget = fsPath;
    }
  }

  try {
    const res = await execCompiler(['check', checkTarget], dir, doc.uri);
    if (res.notFound) {
      diagnosticCollection.delete(doc.uri);
      return;
    }
    if (res.code === 0) {
      diagnosticCollection.set(doc.uri, []);
    } else {
      const diags = parseCompilerDiagnostics(res.stderr + '\n' + res.stdout, doc);
      diagnosticCollection.set(doc.uri, diags);
    }
  } finally {
    if (tempFile && fs.existsSync(tempFile)) {
      try { fs.unlinkSync(tempFile); } catch {}
    }
  }
}

function scheduleDiagnostics(doc) {
  if (!doc || doc.languageId !== 'ulang') return;
  const key = doc.uri.toString();
  if (pendingChecks.has(key)) {
    clearTimeout(pendingChecks.get(key));
  }
  const delay = Math.max(150, Number(getConfig().get('checkDelayMs')) || 450);
  pendingChecks.set(
    key,
    setTimeout(() => {
      pendingChecks.delete(key);
      runDiagnostics(doc);
    }, delay)
  );
}

/**
 * Parse declarations and imports from a ULang++ source document.
 */
function parseDocumentInfo(doc) {
  const symbols = [];
  const imports = new Map(); // alias -> modulePath
  const lineCount = doc.lineCount;

  for (let i = 0; i < lineCount; i++) {
    const line = doc.lineAt(i).text;
    const trimmed = line.trim();
    if (!trimmed || trimmed.startsWith('//')) continue;

    // use std.cpu [as alias]
    const useMatch = /^\s*(?:use|import)\s+([A-Za-z_][A-Za-z0-9_.]*|"[^"]+")(?:\s+as\s+([A-Za-z_][A-Za-z0-9_]*))?/.exec(line);
    if (useMatch) {
      const modPath = useMatch[1].replace(/^"|"$/g, '');
      let alias = useMatch[2];
      if (!alias) {
        const clean = modPath.replace(/\.upp$|\.al$/i, '');
        const parts = clean.split(/[./\\]/).filter(Boolean);
        alias = parts[parts.length - 1] || clean;
      }
      imports.set(alias, { modulePath: modPath, line: i });
      continue;
    }

    // [pub] func|fn [~]name([params]) [-> ret]
    const fnMatch = /^\s*(?:pub\s+)?(?:async\s+)?(?:func|fn)\s+(~?[A-Za-z_][A-Za-z0-9_]*|\+\+|--|==|!=|<=|>=|<<|>>|\*\*|[+\-*/%<>])\s*(?:\[([^\]]+)\])?\s*\(([^)]*)\)\s*(?:->\s*([^\s{:]+))?/.exec(line);
    if (fnMatch) {
      const name = fnMatch[1];
      const generics = fnMatch[2] ? `[${fnMatch[2]}]` : '';
      const params = fnMatch[3].trim();
      const ret = fnMatch[4] ? fnMatch[4].trim() : 'void';
      const col = line.indexOf(name);
      symbols.push({
        name,
        kind: name.startsWith('~') ? vscode.SymbolKind.Method : vscode.SymbolKind.Function,
        detail: `(${params}) -> ${ret}`,
        signature: `${name}${generics}(${params}) -> ${ret}`,
        line: i,
        col: Math.max(0, col),
        range: new vscode.Range(i, 0, i, line.length),
        selectionRange: new vscode.Range(i, Math.max(0, col), i, Math.max(0, col) + name.length)
      });
      continue;
    }
    // #include
    const incMatch = /^\s*#include\s*<([A-Za-z_][A-Za-z0-9_.]*)>/.exec(line);
    if (incMatch) {
      const modPath = incMatch[1];
      const parts = modPath.split('.').filter(Boolean);
      imports.set(parts[parts.length - 1] || modPath, { modulePath: modPath, line: i });
      continue;
    }

    // struct / class / enum / interface / trait
    const typeMatch = /^\s*(?:pub\s+)?(struct|class|enum|interface|trait)\s+([A-Za-z_][A-Za-z0-9_]*)/.exec(line);
    if (typeMatch) {
      const kw = typeMatch[1];
      const name = typeMatch[2];
      const col = line.indexOf(name);
      const kindMap = {
        struct: vscode.SymbolKind.Struct,
        class: vscode.SymbolKind.Class,
        enum: vscode.SymbolKind.Enum,
        interface: vscode.SymbolKind.Interface,
        trait: vscode.SymbolKind.Interface
      };
      symbols.push({
        name,
        kind: kindMap[kw] || vscode.SymbolKind.Struct,
        detail: kw,
        signature: `${kw} ${name}`,
        line: i,
        col: Math.max(0, col),
        range: new vscode.Range(i, 0, i, line.length),
        selectionRange: new vscode.Range(i, Math.max(0, col), i, Math.max(0, col) + name.length)
      });
      continue;
    }

    // const / constexpr
    const constMatch = /^\s*(?:pub\s+)?(constexpr|const)\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?::\s*([^=]+))?:?=\s*(.+)$/.exec(line);
    if (constMatch) {
      const kw = constMatch[1];
      const name = constMatch[2];
      const col = line.indexOf(name);
      symbols.push({
        name,
        kind: vscode.SymbolKind.Constant,
        detail: kw,
        signature: `${kw} ${name} := ${constMatch[4].trim()}`,
        line: i,
        col: Math.max(0, col),
        range: new vscode.Range(i, 0, i, line.length),
        selectionRange: new vscode.Range(i, Math.max(0, col), i, Math.max(0, col) + name.length)
      });
      continue;
    }

    // variable declaration: name := expr or name: Type = expr
    const varMatch = /^\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?::=|:\s*([A-Za-z_][A-Za-z0-9_\[\],\s]*)\s*=)/.exec(line);
    if (varMatch) {
      const name = varMatch[1];
      const vtype = varMatch[2] ? varMatch[2].trim() : 'inferred';
      const col = line.indexOf(name);
      symbols.push({
        name,
        kind: vscode.SymbolKind.Variable,
        detail: vtype,
        signature: `${name}: ${vtype}`,
        line: i,
        col: Math.max(0, col),
        range: new vscode.Range(i, 0, i, line.length),
        selectionRange: new vscode.Range(i, Math.max(0, col), i, Math.max(0, col) + name.length)
      });
    }
  }

  return { symbols, imports };
}

function resolveModuleFile(modulePath, fromFile) {
  const fromDir = path.dirname(fromFile);
  let rel = modulePath;
  if (!rel.endsWith('.upp') && !rel.endsWith('.al')) {
    if (rel.includes('/') || rel.includes('\\') || rel.startsWith('.')) {
      rel = `${rel}.upp`;
    } else {
      rel = `${rel.replace(/\./g, path.sep)}.upp`;
    }
  }

  const candidates = [
    path.resolve(fromDir, rel),
    path.resolve(fromDir, '..', rel)
  ];

  const folder = vscode.workspace.getWorkspaceFolder(vscode.Uri.file(fromFile));
  if (folder) {
    candidates.push(path.join(folder.uri.fsPath, rel));
    candidates.push(path.join(folder.uri.fsPath, 'std', path.basename(rel)));
  }

  const compilerDir = path.dirname(resolveCompilerPath(vscode.Uri.file(fromFile)));
  candidates.push(path.join(compilerDir, 'std', path.basename(rel)));
  candidates.push(path.join(compilerDir, '..', 'std', path.basename(rel)));
  candidates.push(path.join('C:\\ProgramData\\ULangLibs\\std', path.basename(rel)));
  candidates.push(path.join('C:\\ProgramData\\ULangLibs\\libs', rel));

  for (const c of candidates) {
    if (fs.existsSync(c) && fs.statSync(c).isFile()) {
      return c;
    }
  }
  return null;
}

function buildCallSnippet(name, sig) {
  const m = /\(([^)]*)\)/.exec(sig || '');
  if (!m || !m[1].trim()) {
    return new vscode.SnippetString(`${name}()`);
  }
  const params = m[1].split(',').map(p => p.trim()).filter(Boolean);
  if (params.length === 0) {
    return new vscode.SnippetString(`${name}()`);
  }
  const placeholders = params.map((p, idx) => `\${${idx + 1}:${p.replace(/\$/g, '')}}`);
  return new vscode.SnippetString(`${name}(${placeholders.join(', ')})`);
}

function formatModuleCompletion(modName, fnName, sig) {
  const item = new vscode.CompletionItem(fnName, vscode.CompletionItemKind.Function);
  item.detail = `${modName}.${fnName}${sig}`;
  item.documentation = new vscode.MarkdownString(`\`\`\`ulang\n${modName}.${fnName}${sig}\n\`\`\``);
  item.insertText = buildCallSnippet(fnName, sig);
  return item;
}

function registerProviders(context) {
  // 1. Outline / Document Symbols
  context.subscriptions.push(
    vscode.languages.registerDocumentSymbolProvider('ulang', {
      provideDocumentSymbols(doc) {
        const { symbols } = parseDocumentInfo(doc);
        return symbols.map(
          s => new vscode.DocumentSymbol(s.name, s.detail, s.kind, s.range, s.selectionRange)
        );
      }
    })
  );

  // 2. Go to Definition
  context.subscriptions.push(
    vscode.languages.registerDefinitionProvider('ulang', {
      provideDefinition(doc, position) {
        const lineText = doc.lineAt(position.line).text;
        const incLine = /^\s*#include\s*<([A-Za-z_][A-Za-z0-9_.]*)>/.exec(lineText);
        if (incLine) {
          const target = resolveModuleFile(incLine[1], doc.uri.fsPath);
          if (target) {
            return new vscode.Location(vscode.Uri.file(target), new vscode.Position(0, 0));
          }
        }

        // Jump from `use std.foo` or `use "./foo.upp"`
        const useLine = /^\s*(?:use|import)\s+([A-Za-z_][A-Za-z0-9_.]*|"[^"]+")/.exec(lineText);
        if (useLine) {
          const target = resolveModuleFile(useLine[1].replace(/^"|"$/g, ''), doc.uri.fsPath);
          if (target) {
            return new vscode.Location(vscode.Uri.file(target), new vscode.Position(0, 0));
          }
        }

        const wordRange = doc.getWordRangeAtPosition(position, /~?[A-Za-z_][A-Za-z0-9_]*/);
        if (!wordRange) return null;
        const word = doc.getText(wordRange);
        const { imports } = parseDocumentInfo(doc);
        const idx = getDocumentIndex(doc);
        const offset = doc.offsetAt(position);

        // Check `mod.member`
        const prefix = lineText.slice(0, wordRange.start.character);
        const dotMatch = /([A-Za-z_][A-Za-z0-9_]*)\.$/.exec(prefix);
        if (dotMatch) {
          const memberSym = idx.resolveMember(dotMatch[1], word, offset);
          if (memberSym) {
            return new vscode.Location(doc.uri, memberSym.selectionRange.start);
          }
          const modAlias = dotMatch[1];
          const imp = imports.get(modAlias);
          if (imp) {
            const modFile = resolveModuleFile(imp.modulePath, doc.uri.fsPath);
            if (modFile) {
              const modSrc = fs.readFileSync(modFile, 'utf8').split(/\r?\n/);
              const fnRegex = new RegExp(`^\\s*(?:pub\\s+)?(?:func|fn)\\s+${word}\\b`);
              for (let idx = 0; idx < modSrc.length; idx++) {
                if (fnRegex.test(modSrc[idx])) {
                  const c = modSrc[idx].indexOf(word);
                  return new vscode.Location(
                    vscode.Uri.file(modFile),
                    new vscode.Position(idx, Math.max(0, c))
                  );
                }
              }
              return new vscode.Location(vscode.Uri.file(modFile), new vscode.Position(0, 0));
            }
          }
        }

        const local = idx.resolve(word, offset);
        if (local) {
          return new vscode.Location(doc.uri, local.selectionRange.start);
        }
        return null;
      }
    })
  );

  // 3. Hover Provider
  context.subscriptions.push(
    vscode.languages.registerHoverProvider('ulang', {
      provideHover(doc, position) {
        const wordRange = doc.getWordRangeAtPosition(position, /~?[A-Za-z_][A-Za-z0-9_]*/);
        if (!wordRange) return null;
        const word = doc.getText(wordRange);
        const lineText = doc.lineAt(position.line).text;
        const prefix = lineText.slice(0, wordRange.start.character);

        // Module member hover: `cpu.out8`
        const dotMatch = /([A-Za-z_][A-Za-z0-9_]*)\.$/.exec(prefix);
        if (dotMatch) {
          const modAlias = dotMatch[1];
          const { imports } = parseDocumentInfo(doc);
          const imp = imports.get(modAlias);
          const lookupMod = imp ? imp.modulePath.replace(/^std\./, '') : modAlias;
          const members = STDLIB.modules[lookupMod];
          if (members && members[word]) {
            const md = new vscode.MarkdownString();
            md.appendCodeblock(`${modAlias}.${word}${members[word]}`, 'ulang');
            md.appendMarkdown(`\nStandard library module \`std.${lookupMod}\``);
            return new vscode.Hover(md, wordRange);
          }
        }

        // Local symbol hover
        const idx = getDocumentIndex(doc);
        const offset = doc.offsetAt(position);
        const sym = dotMatch
          ? idx.resolveMember(dotMatch[1], word, offset)
          : idx.resolve(word, offset);
        if (sym) {
          const md = new vscode.MarkdownString();
          md.appendCodeblock(sym.signature, 'ulang');
          return new vscode.Hover(md, wordRange);
        }

        // Global builtin or dunder hover
        if (STDLIB.globals[word]) {
          const md = new vscode.MarkdownString();
          md.appendCodeblock(`${word}: ${STDLIB.globals[word]}`, 'ulang');
          md.appendMarkdown('\nBuilt-in ULang++ symbol');
          return new vscode.Hover(md, wordRange);
        }

        // Keyword hover
        if (KEYWORD_DOCS.has(word)) {
          const md = new vscode.MarkdownString();
          md.appendCodeblock(word, 'ulang');
          md.appendMarkdown(`\n${KEYWORD_DOCS.get(word)}`);
          return new vscode.Hover(md, wordRange);
        }

        return null;
      }
    })
  );

  // 4. Completion Provider
  context.subscriptions.push(
    vscode.languages.registerCompletionItemProvider(
      'ulang',
      {
        provideCompletionItems(doc, position) {
          const linePrefix = doc.lineAt(position).text.slice(0, position.character);

          // `use std.`
          if (
  /^\s*(?:use|import)\s+std\.[A-Za-z0-9_]*$/.test(linePrefix) || /^\s*#include\s*<std\.[A-Za-z0-9_]*$/.test(linePrefix)) {
            return Object.keys(STDLIB.modules).sort().map(modName => {
              const item = new vscode.CompletionItem(modName, vscode.CompletionItemKind.Module);
              item.detail = `std.${modName}`;
              return item;
            });
          }

          // `<mod>.`
          const memberMatch = /\b([A-Za-z_][A-Za-z0-9_]*)\.[A-Za-z0-9_]*$/.exec(linePrefix);
          if (memberMatch) {
            const modAlias = memberMatch[1];
            const { imports } = parseDocumentInfo(doc);
            const imp = imports.get(modAlias);
            const lookupMod = imp ? imp.modulePath.replace(/^std\./, '') : modAlias;
            const members = STDLIB.modules[lookupMod];
            if (members) {
              return Object.entries(members).map(([fnName, sig]) =>
                formatModuleCompletion(modAlias, fnName, sig)
              );
            }
            return [];
          }

          const items = [];
          const { imports } = parseDocumentInfo(doc);
          const visible = getDocumentIndex(doc).visibleSymbols(doc.offsetAt(position));

          for (const s of visible) {
            const itemKind =
              s.semanticType === 'function'
                ? vscode.CompletionItemKind.Function
                : s.semanticType === 'type'
                ? vscode.CompletionItemKind.Struct
                : s.readonly
                ? vscode.CompletionItemKind.Constant
                : vscode.CompletionItemKind.Variable;
            const item = new vscode.CompletionItem(s.name, itemKind);
            item.detail = s.signature;
            items.push(item);
          }

          for (const alias of imports.keys()) {
            const item = new vscode.CompletionItem(alias, vscode.CompletionItemKind.Module);
            item.detail = `imported module (${imports.get(alias).modulePath})`;
            items.push(item);
          }

          for (const [gName, gSig] of Object.entries(STDLIB.globals)) {
            const isFunc = gSig.startsWith('(');
            const item = new vscode.CompletionItem(
              gName,
              isFunc ? vscode.CompletionItemKind.Function : vscode.CompletionItemKind.Variable
            );
            item.detail = gSig;
            if (isFunc) {
              item.insertText = buildCallSnippet(gName, gSig);
            }
            items.push(item);
          }

          for (const t of PRIMITIVE_TYPES) {
            items.push(new vscode.CompletionItem(t, vscode.CompletionItemKind.TypeParameter));
          }

          for (const kw of KEYWORDS) {
            const item = new vscode.CompletionItem(kw.name, vscode.CompletionItemKind.Keyword);
            item.documentation = kw.doc;
            items.push(item);
          }

          return items;
        }
      },
      '.'
    )
  );

  // 5. Signature Help Provider
  context.subscriptions.push(
    vscode.languages.registerSignatureHelpProvider(
      'ulang',
      {
        provideSignatureHelp(doc, position) {
          const linePrefix = doc.lineAt(position).text.slice(0, position.character);
          const callMatch = /([A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)?)\s*\(([^()]*)$/.exec(linePrefix);
          if (!callMatch) return null;

          const target = callMatch[1];
          const argsText = callMatch[2];
          const activeParam = argsText.trim() === '' ? 0 : argsText.split(',').length - 1;

          let sigStr = null;
          let labelPrefix = target;

          if (target.includes('.')) {
            const [modAlias, fnName] = target.split('.');
            const { imports } = parseDocumentInfo(doc);
            const imp = imports.get(modAlias);
            const lookupMod = imp ? imp.modulePath.replace(/^std\./, '') : modAlias;
            sigStr = STDLIB.modules[lookupMod] && STDLIB.modules[lookupMod][fnName];
          } else {
            const { symbols } = parseDocumentInfo(doc);
            const local = symbols.find(s => s.name === target && (s.kind === vscode.SymbolKind.Function || s.kind === vscode.SymbolKind.Method));
            if (local) {
              sigStr = local.detail;
            } else if (STDLIB.globals[target] && STDLIB.globals[target].startsWith('(')) {
              sigStr = STDLIB.globals[target];
            }
          }

          if (!sigStr) return null;

          const firstOverload = sigStr.split(';')[0];
          const paramMatch = /\(([^)]*)\)/.exec(firstOverload);
          const rawParams = paramMatch && paramMatch[1].trim()
            ? paramMatch[1].split(',').map(p => p.trim())
            : [];

          const sigInfo = new vscode.SignatureInformation(`${labelPrefix}${firstOverload}`);
          sigInfo.parameters = rawParams.map(p => new vscode.ParameterInformation(p));

          const help = new vscode.SignatureHelp();
          help.signatures = [sigInfo];
          help.activeSignature = 0;
          help.activeParameter = Math.min(activeParam, Math.max(0, rawParams.length - 1));
          return help;
        }
      },
      '(',
      ','
    )
  );
    context.subscriptions.push(
    vscode.languages.registerDocumentHighlightProvider('ulang', {
      provideDocumentHighlights(doc, position) {
        const wordRange = doc.getWordRangeAtPosition(position, /~?[A-Za-z_][A-Za-z0-9_]*/);
        if (!wordRange) return [];
        const prefix = doc.lineAt(position.line).text.slice(0, wordRange.start.character);
        if (/\.$/.test(prefix)) return [];

        const idx = getDocumentIndex(doc);
        const sym = idx.resolve(doc.getText(wordRange), doc.offsetAt(position));
        if (!sym) return [];

        return idx.findReferences(sym).map(r =>
          new vscode.DocumentHighlight(
            r,
            r.isEqual(sym.selectionRange)
              ? vscode.DocumentHighlightKind.Write
              : vscode.DocumentHighlightKind.Read
          )
        );
      }
    }),

    vscode.languages.registerDocumentSemanticTokensProvider(
      'ulang',
      {
        provideDocumentSemanticTokens(doc) {
          const idx = getDocumentIndex(doc);
          const builder = new vscode.SemanticTokensBuilder(SEMANTIC_LEGEND);
          const seen = new Set();

          for (const sym of idx.symbols) {
            for (const r of idx.findReferences(sym)) {
              const key = `${r.start.line}:${r.start.character}`;
              if (seen.has(key)) continue;
              seen.add(key);

              const mods = [];
              if (r.isEqual(sym.selectionRange)) mods.push('declaration');
              if (sym.readonly) mods.push('readonly');
              builder.push(r, sym.semanticType, mods);
            }
          }
          return builder.build();
        }
      },
      SEMANTIC_LEGEND
    ),

    vscode.languages.registerRenameProvider('ulang', {
      provideRenameEdits(doc, position, newName) {
        const wordRange = doc.getWordRangeAtPosition(position, /[A-Za-z_][A-Za-z0-9_]*/);
        if (!wordRange) return null;
        const idx = getDocumentIndex(doc);
        const sym = idx.resolve(doc.getText(wordRange), doc.offsetAt(position));
        if (!sym || sym.semanticType === 'property') return null;

        const edit = new vscode.WorkspaceEdit();
        for (const r of idx.findReferences(sym)) {
          edit.replace(doc.uri, r, newName);
        }
        return edit;
      }
    })
  );
}

function getTerminal(cwd) {
  if (!sharedTerminal || sharedTerminal.exitStatus !== undefined) {
    sharedTerminal = vscode.window.createTerminal({ name: 'ULang++', cwd });
  }
  return sharedTerminal;
}

function quoteArg(value) {
  return `"${value}"`;
}

async function ensureSavedUlangEditor() {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'ulang') {
    vscode.window.showWarningMessage('Open a .upp file first.');
    return null;
  }
  if (editor.document.isDirty) {
    await editor.document.save();
  }
  return editor;
}

async function runInTerminal(subArgs, docUri) {
  const compiler = resolveCompilerPath(docUri);
  const cwd = path.dirname(docUri.fsPath);
  const term = getTerminal(cwd);
  term.show(true);
  const cmd = [compiler, ...subArgs].map(a => (a.includes(' ') ? quoteArg(a) : a)).join(' ');
  term.sendText(cmd, true);
}

async function openPreview(title, content, docKey) {
  const uri = vscode.Uri.parse(`ulang-preview://${docKey}/${encodeURIComponent(title)}`);
  previewContents.set(uri.toString(), content);
  previewEmitter.fire(uri);
  const doc = await vscode.workspace.openTextDocument(uri);
  await vscode.window.showTextDocument(doc, {
    viewColumn: vscode.ViewColumn.Beside,
    preview: true,
    preserveFocus: true
  });
}

function registerCommands(context) {
  context.subscriptions.push(
    vscode.workspace.registerTextDocumentContentProvider('ulang-preview', {
      onDidChange: previewEmitter.event,
      provideTextDocumentContent(uri) {
        return previewContents.get(uri.toString()) || '';
      }
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.runFile', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      await runInTerminal(['run', editor.document.uri.fsPath], editor.document.uri);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.buildFile', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      const fsPath = editor.document.uri.fsPath;
      const target = getConfig().get('defaultTarget') || 'native';
      const args = ['build'];
      if (target && target !== 'native') {
        args.push('--target', target);
      }
      args.push(fsPath);
      await runInTerminal(args, editor.document.uri);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.buildKernel', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      const fsPath = editor.document.uri.fsPath;
      const outElf = fsPath.replace(/\.(upp|al)$/i, '.elf');
      await runInTerminal(['build', '--target', 'freestanding-elf', '-o', outElf, fsPath], editor.document.uri);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.buildEfi', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      const fsPath = editor.document.uri.fsPath;
      const outEfi = fsPath.replace(/\.(upp|al)$/i, '.efi');
      await runInTerminal(['build', '--target', 'efi-app', '-o', outEfi, fsPath], editor.document.uri);
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.checkFile', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      await runDiagnostics(editor.document);
      const count = (diagnosticCollection.get(editor.document.uri) || []).length;
      if (count === 0) {
        vscode.window.showInformationMessage('ULang++: check passed (0 errors).');
      } else {
        vscode.window.showWarningMessage(`ULang++: found ${count} error(s).`);
      }
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.showIR', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      const fsPath = editor.document.uri.fsPath;
      const res = await execCompiler(['ir', fsPath], path.dirname(fsPath), editor.document.uri);
      const text = res.code === 0 ? res.stdout : (res.stderr || res.stdout || 'Failed to emit IR.');
      await openPreview(`${path.basename(fsPath)}.ir`, text, 'ir');
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.showAST', async () => {
      const editor = await ensureSavedUlangEditor();
      if (!editor) return;
      const fsPath = editor.document.uri.fsPath;
      const res = await execCompiler(['parse', fsPath], path.dirname(fsPath), editor.document.uri);
      const text = res.code === 0 ? res.stdout : (res.stderr || res.stdout || 'Failed to parse AST.');
      await openPreview(`${path.basename(fsPath)}.ast`, text, 'ast');
    })
  );

  context.subscriptions.push(
    vscode.commands.registerCommand('ulangpp.quickMenu', async () => {
      const picks = [
        { label: '$(play) Run Current File', cmd: 'ulangpp.runFile' },
        { label: '$(tools) Build Executable', cmd: 'ulangpp.buildFile' },
        { label: '$(chip) Build Freestanding Kernel (Multiboot ELF)', cmd: 'ulangpp.buildKernel' },
        { label: '$(device-desktop) Build UEFI Application (.efi)', cmd: 'ulangpp.buildEfi' },
        { label: '$(check) Check Syntax & Types', cmd: 'ulangpp.checkFile' },
        { label: '$(file-code) Show Intermediate Representation (IR)', cmd: 'ulangpp.showIR' },
        { label: '$(list-tree) Show Parsed AST', cmd: 'ulangpp.showAST' }
      ];
      const choice = await vscode.window.showQuickPick(picks, { placeHolder: 'ULang++ 2.4.4 Actions' });
      if (choice) {
        await vscode.commands.executeCommand(choice.cmd);
      }
    })
  );
}

async function updateStatusBar() {
  if (!statusBarItem) return;
  const editor = vscode.window.activeTextEditor;
  const show = getConfig().get('showStatusBar') !== false;
  if (!show || !editor || editor.document.languageId !== 'ulang') {
    statusBarItem.hide();
    return;
  }
  const res = await execCompiler(['version'], undefined, editor.document.uri);
  const ver = res.code === 0 && res.stdout.trim() ? res.stdout.trim() : 'ULang++';
  statusBarItem.text = `$(flame) ${ver}`;
  statusBarItem.tooltip = `Compiler: ${resolveCompilerPath(editor.document.uri)}\nClick for ULang++ actions`;
  statusBarItem.show();
}

function activate(context) {
  diagnosticCollection = vscode.languages.createDiagnosticCollection('ulangpp');
  context.subscriptions.push(diagnosticCollection);

  statusBarItem = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Right, 100);
  statusBarItem.command = 'ulangpp.quickMenu';
  context.subscriptions.push(statusBarItem);

  registerProviders(context);
  registerCommands(context);
  createVarColorizer(context);

  context.subscriptions.push(
    vscode.workspace.onDidOpenTextDocument(doc => {
      if (doc.languageId === 'ulang') runDiagnostics(doc);
    })
  );

  context.subscriptions.push(
    vscode.workspace.onDidSaveTextDocument(doc => {
      if (doc.languageId === 'ulang' && getConfig().get('autoCheckOnSave') !== false) {
        runDiagnostics(doc);
      }
    })
  );

  context.subscriptions.push(
    vscode.workspace.onDidChangeTextDocument(ev => {
      if (ev.document.languageId === 'ulang' && getConfig().get('autoCheckOnType') !== false) {
        scheduleDiagnostics(ev.document);
      }
    })
  );

  context.subscriptions.push(
    vscode.workspace.onDidCloseTextDocument(doc => {
      diagnosticCollection.delete(doc.uri);
      dropDocumentIndex(doc);
    })
  );

  context.subscriptions.push(
    vscode.window.onDidChangeActiveTextEditor(() => {
      updateStatusBar();
    })
  );

  if (vscode.window.activeTextEditor && vscode.window.activeTextEditor.document.languageId === 'ulang') {
    runDiagnostics(vscode.window.activeTextEditor.document);
  }
  updateStatusBar();
}

function deactivate() {
  for (const timer of pendingChecks.values()) {
    clearTimeout(timer);
  }
  pendingChecks.clear();
}

module.exports = {
  activate,
  deactivate
};
