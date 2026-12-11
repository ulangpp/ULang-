'use strict';

const vscode = require('vscode');
const { getDocumentIndex } = require('./scope_index');

const DELTAS = [-10, 0, 10];

function clampByte(n) {
  return Math.max(0, Math.min(255, n));
}

function toHex(r, g, b) {
  return (
    '#' +
    [r, g, b]
      .map(v => clampByte(v).toString(16).padStart(2, '0'))
      .join('')
  );
}

function buildPalette([br, bg, bb], step = 10) {
  const deltas = [-step, 0, step];
  const out = [];
  for (const dr of deltas) {
    for (const dg of deltas) {
      for (const db of deltas) {
        out.push(toHex(br + dr, bg + dg, bb + db));
      }
    }
  }
  return out;
}

function hashKey(str) {
  let h = 2166136261;
  for (let i = 0; i < str.length; i++) {
    h ^= str.charCodeAt(i);
    h = Math.imul(h, 16777619);
  }
  return h >>> 0;
}

function isLightTheme() {
  const kind = vscode.window.activeColorTheme.kind;
  return (
    kind === vscode.ColorThemeKind.Light ||
    kind === vscode.ColorThemeKind.HighContrastLight
  );
}

function createVarColorizer(context) {
  let decorations = [];

  function rebuildDecorations() {
    for (const d of decorations) d.dispose();
    const step = Math.max(
      0,
      Math.min(30, Number(vscode.workspace.getConfiguration('ulangpp').get('variableColorStep')) || 10)
    );
    // База: холодный светло-голубой для тёмной темы, глубокий сине-серый для светлой
    const base = isLightTheme() ? [38, 76, 115] : [173, 216, 230];
    const palette = buildPalette(base, step);

    decorations = palette.map(color =>
      vscode.window.createTextEditorDecorationType({
        color,
        rangeBehavior: vscode.DecorationRangeBehavior.ClosedClosed
      })
    );
  }

  function apply(editor) {
    if (!editor || editor.document.languageId !== 'ulang') return;
    const enabled =
      vscode.workspace.getConfiguration('ulangpp').get('semanticVariableColors') !== false;

    if (!enabled) {
      for (const d of decorations) editor.setDecorations(d, []);
      return;
    }

    const idx = getDocumentIndex(editor.document);
    const buckets = decorations.map(() => []);

    for (const sym of idx.symbols) {
      if (sym.semanticType !== 'variable' && sym.semanticType !== 'parameter') {
        continue;
      }
      if (sym.readonly) continue; // const / constexpr не трогаем
      const slot = hashKey(`${sym.scopeId}:${sym.name}`) % decorations.length;
      for (const range of idx.findReferences(sym)) {
        buckets[slot].push(range);
      }
    }

    for (let i = 0; i < decorations.length; i++) {
      editor.setDecorations(decorations[i], buckets[i]);
    }
  }

  function applyAllVisible() {
    for (const editor of vscode.window.visibleTextEditors) {
      apply(editor);
    }
  }

  rebuildDecorations();

  context.subscriptions.push(
    { dispose: () => decorations.forEach(d => d.dispose()) },
    vscode.window.onDidChangeActiveColorTheme(() => {
      rebuildDecorations();
      applyAllVisible();
    }),
    vscode.window.onDidChangeVisibleTextEditors(() => applyAllVisible()),
    vscode.workspace.onDidChangeTextDocument(ev => {
      if (ev.document.languageId !== 'ulang') return;
      for (const editor of vscode.window.visibleTextEditors) {
        if (editor.document === ev.document) apply(editor);
      }
    }),
    vscode.workspace.onDidChangeConfiguration(ev => {
      if (
        ev.affectsConfiguration('ulangpp.semanticVariableColors') ||
        ev.affectsConfiguration('ulangpp.variableColorStep')
      ) {
        rebuildDecorations();
        applyAllVisible();
      }
    })
  );

  applyAllVisible();
}

module.exports = { createVarColorizer };
