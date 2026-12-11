'use strict';

const vscode = require('vscode');

const KEYWORDS = new Set([
  'if', 'elif', 'else', 'while', 'for', 'foreach', 'in', 'loop',
  'break', 'continue', 'return', 'match', 'case', 'try', 'catch',
  'finally', 'throw', 'defer', 'assert', 'wait', 'watch',
  'func', 'fn', 'struct', 'class', 'enum', 'interface', 'trait',
  'pub', 'public', 'private', 'const', 'constexpr', 'extends',
  'async', 'await', 'ba', 'threads', 'tx', 'mock', 'test', 'err',
  'use', 'import', 'as', 'and', 'or', 'not', 'true', 'false', 'null'
]);

const SEMANTIC_TOKEN_TYPES = ['variable', 'parameter', 'property', 'function', 'type'];
const SEMANTIC_TOKEN_MODS = ['declaration', 'readonly'];
const SEMANTIC_LEGEND = new vscode.SemanticTokensLegend(SEMANTIC_TOKEN_TYPES, SEMANTIC_TOKEN_MODS);

/** @type {Map<string, { version: number, index: ReturnType<typeof buildIndex> }>} */
const cache = new Map();

function stripStringsAndComments(src) {
  return src.replace(
    /\/\*[\s\S]*?\*\/|\/\/[^\n]*|"""[\s\S]*?"""|`[^`]*`|f?"(?:\\.|[^"\\])*"/g,
    m => m.replace(/[^\n]/g, ' ')
  );
}

function escapeRegex(s) {
  return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
}

function buildIndex(doc) {
  const clean = stripStringsAndComments(doc.getText());
  const scopes = [{ id: 0, parent: -1, start: 0, end: clean.length, owner: null }];
  const stack = new Array(1);
  stack[0] = 0;

  for (let i = 0; i < clean.length; i++) {
    if (clean[i] === '{') {
      const id = scopes.length;
      scopes.push({ id, parent: stack[stack.length - 1], start: i, end: clean.length, owner: null });
      stack.push(id);
    } else if (clean[i] === '}' && stack.length > 1) {
      const id = stack.pop();
      scopes[id].end = i + 1;
    }
  }

  function findScope(offset) {
    let best = 0;
    for (const s of scopes) {
      if (
        offset >= s.start &&
        offset < s.end &&
        s.end - s.start <= scopes[best].end - scopes[best].start
      ) {
        best = s.id;
      }
    }
    return best;
  }

  function nextBraceScope(afterOffset) {
    const brace = clean.indexOf('{', afterOffset);
    return brace === -1 ? findScope(afterOffset) : findScope(brace + 1);
  }

  const symbols = [];
  const typeFields = new Map();

  function addSymbol(name, semanticType, offset, scopeId, opts = {}) {
    if (!name || KEYWORDS.has(name)) return null;
    const startPos = doc.positionAt(offset);
    const endPos = doc.positionAt(offset + name.length);
    const sym = {
      name,
      semanticType,
      readonly: Boolean(opts.readonly),
      detail: opts.detail || semanticType,
      signature: opts.signature || name,
      scopeId,
      offset,
      selectionRange: new vscode.Range(startPos, endPos)
    };
    symbols.push(sym);
    return sym;
  }

  for (const m of clean.matchAll(/\b(?:pub\s+)?(struct|class|enum|interface|trait)\s+([A-Za-z_]\w*)/g)) {
    const kind = m[1];
    const typeName = m[2];
    const nameOffset = m.index + m[0].lastIndexOf(typeName);
    addSymbol(typeName, 'type', nameOffset, findScope(m.index), {
      readonly: true,
      detail: kind,
      signature: `${kind} ${typeName}`
    });

    const braceIdx = clean.indexOf('{', m.index + m[0].length);
    if (braceIdx === -1) continue;
    const bodyScopeId = findScope(braceIdx + 1);
    const bodyScope = scopes[bodyScopeId];
    bodyScope.owner = typeName;

    if (kind === 'struct' || kind === 'class') {
      const fields = [];
      const bodyText = clean.slice(bodyScope.start + 1, Math.max(bodyScope.start + 1, bodyScope.end - 1));
      const baseOffset = bodyScope.start + 1;
      for (const fm of bodyText.matchAll(/(?:^|[;\n])\s*(?:pub\s+)?([A-Za-z_]\w*)\s*:\s*([^=\n;{}]+)/gm)) {
        const fieldName = fm[1];
        const fieldType = fm[2].trim();
        const fieldOffset = baseOffset + fm.index + fm[0].indexOf(fieldName);
        const sym = addSymbol(fieldName, 'property', fieldOffset, bodyScopeId, {
          detail: fieldType,
          signature: `${typeName}.${fieldName}: ${fieldType}`
        });
        if (sym) fields.push(sym);
      }
      typeFields.set(typeName, fields);
    }
  }

  for (const m of clean.matchAll(/\b(?:pub\s+)?(?:async\s+)?(?:func|fn)\s+(~?[A-Za-z_]\w*)\s*(?:\[([^\]]+)\])?\s*\(([^)]*)\)(?:\s*->\s*([^\s{:]+))?/g)) {
    const fnName = m[1];
    const generics = m[2] ? `[${m[2]}]` : '';
    const paramsRaw = m[3].trim();
    const ret = m[4] ? m[4].trim() : 'void';
    const fnOffset = m.index + m[0].indexOf(fnName);
    const declScope = findScope(m.index);

    addSymbol(fnName, 'function', fnOffset, declScope, {
      readonly: true,
      detail: `(${paramsRaw}) -> ${ret}`,
      signature: `${fnName}${generics}(${paramsRaw}) -> ${ret}`
    });

    const bodyScopeId = nextBraceScope(m.index + m[0].length);
    const paramsStart = m.index + m[0].indexOf('(') + 1;
    for (const pm of m[3].matchAll(/\b([A-Za-z_]\w*)\s*:\s*([^,)]+)/g)) {
      const pName = pm[1];
      const pType = pm[2].trim();
      const pOffset = paramsStart + pm.index;
      addSymbol(pName, 'parameter', pOffset, bodyScopeId, {
        detail: pType,
        signature: `${pName}: ${pType}`
      });
    }
  }

  for (const m of clean.matchAll(/\b(constexpr|const)\s+([A-Za-z_]\w*)(?:\s*:\s*([^=\n]+))?/g)) {
    const kw = m[1];
    const name = m[2];
    const cType = m[3] ? m[3].trim() : kw;
    const off = m.index + m[0].indexOf(name, kw.length);
    addSymbol(name, 'variable', off, findScope(m.index), {
      readonly: true,
      detail: cType,
      signature: `${kw} ${name}: ${cType}`
    });
  }

  for (const m of clean.matchAll(/\b([A-Za-z_]\w*)\s*:=/g)) {
    const name = m[1];
    const scopeId = findScope(m.index);
    if (scopes[scopeId].owner) continue;
    const exists = symbols.some(s => s.scopeId === scopeId && s.name === name);
    if (!exists) {
      addSymbol(name, 'variable', m.index, scopeId, {
        detail: 'inferred',
        signature: `${name}: inferred`
      });
    }
  }

  for (const m of clean.matchAll(/(?:^|[;\n])\s*([A-Za-z_]\w*)\s*:\s*([^=\n;{}]+)=/gm)) {
    const name = m[1];
    const vType = m[2].trim();
    const off = m.index + m[0].indexOf(name);
    const scopeId = findScope(off);
    if (scopes[scopeId].owner) continue;
    const exists = symbols.some(s => s.scopeId === scopeId && s.name === name);
    if (!exists) {
      addSymbol(name, 'variable', off, scopeId, {
        detail: vType,
        signature: `${name}: ${vType}`
      });
    }
  }

  for (const m of clean.matchAll(/\bfor\s+([A-Za-z_]\w*)\s+in\b/g)) {
    const name = m[1];
    const off = m.index + m[0].indexOf(name, 3);
    addSymbol(name, 'variable', off, nextBraceScope(m.index), {
      detail: 'loop var',
      signature: `${name}: loop var`
    });
  }

  for (const m of clean.matchAll(/\bcatch\s*\(\s*([A-Za-z_]\w*)(?:\s*:\s*([^)]+))?/g)) {
    const name = m[1];
    const eType = m[2] ? m[2].trim() : 'error';
    const off = m.index + m[0].indexOf(name, 5);
    addSymbol(name, 'variable', off, nextBraceScope(m.index), {
      detail: eType,
      signature: `${name}: ${eType}`
    });
  }

  function resolve(name, offset) {
    let cur = findScope(offset);
    while (cur !== -1) {
      const candidates = symbols.filter(
        s => s.scopeId === cur && s.name === name && s.semanticType !== 'property'
      );
      if (candidates.length > 0) {
        const declaredBefore = candidates.filter(s => s.offset <= offset);
        if (declaredBefore.length > 0) {
          return declaredBefore[declaredBefore.length - 1];
        }
        const hoisted = candidates.find(s => s.semanticType === 'function' || s.semanticType === 'type');
        if (hoisted) return hoisted;
      }
      cur = scopes[cur].parent;
    }
    return null;
  }

  function resolveMember(receiverName, memberName, offset) {
    const recv = resolve(receiverName, offset);
    if (!recv) return null;
    const typeName = recv.detail.split(/[|\[\s]/)[0];
    const fields = typeFields.get(typeName);
    return fields ? fields.find(f => f.name === memberName) || null : null;
  }

  function findReferences(sym) {
    if (sym.semanticType === 'property') {
      return [sym.selectionRange];
    }
    const ranges = [];
    const rx = new RegExp(`\\b${escapeRegex(sym.name)}\\b`, 'g');
    for (const m of clean.matchAll(rx)) {
      const off = m.index;
      if (off > 0 && clean[off - 1] === '.') continue;
      const target = resolve(sym.name, off);
      if (target && target.offset === sym.offset) {
        ranges.push(new vscode.Range(doc.positionAt(off), doc.positionAt(off + sym.name.length)));
      }
    }
    return ranges;
  }

  function visibleSymbols(offset) {
    const seen = new Set();
    const out = [];
    let cur = findScope(offset);
    while (cur !== -1) {
      for (const s of symbols) {
        if (s.scopeId !== cur || s.semanticType === 'property') continue;
        if (s.offset > offset && s.semanticType !== 'function' && s.semanticType !== 'type') continue;
        if (!seen.has(s.name)) {
          seen.add(s.name);
          out.push(s);
        }
      }
      cur = scopes[cur].parent;
    }
    return out;
  }

  return { symbols, resolve, resolveMember, findReferences, visibleSymbols };
}

function getDocumentIndex(doc) {
  const key = doc.uri.toString();
  const hit = cache.get(key);
  if (hit && hit.version === doc.version) {
    return hit.index;
  }
  const index = buildIndex(doc);
  cache.set(key, { version: doc.version, index });
  return index;
}

function dropDocumentIndex(doc) {
  cache.delete(doc.uri.toString());
}

module.exports = {
  SEMANTIC_LEGEND,
  getDocumentIndex,
  dropDocumentIndex
};
