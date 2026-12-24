#!/usr/bin/env node
'use strict';

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { fileURLToPath, pathToFileURL } = require('node:url');
const { spawnSync } = require('node:child_process');

const documents = new Map();
let rootPath = process.cwd();
let input = Buffer.alloc(0);
let expectedLength = -1;
let shutdown = false;
const compiler = process.env.HOSC_EXECUTABLE || (process.platform === 'win32' ? 'hosc.exe' : 'hosc');

function send(message) {
    const body = Buffer.from(JSON.stringify(message), 'utf8');
    process.stdout.write(`Content-Length: ${body.length}\r\n\r\n`);
    process.stdout.write(body);
}

function response(id, result) { send({ jsonrpc: '2.0', id, result }); }
function error(id, code, message) { send({ jsonrpc: '2.0', id, error: { code, message } }); }
function notify(method, params) { send({ jsonrpc: '2.0', method, params }); }

function uriPath(uri) {
    try { return fileURLToPath(uri); } catch { return uri; }
}

function positionAt(text, offset) {
    const before = text.slice(0, offset);
    const lines = before.split(/\r\n|\r|\n/);
    return { line: lines.length - 1, character: lines[lines.length - 1].length };
}

function offsetAt(text, position) {
    const lines = text.split(/\r\n|\r|\n/);
    let offset = 0;
    for (let i = 0; i < Math.min(position.line, lines.length); i++) offset += lines[i].length + 1;
    return offset + Math.min(position.character, (lines[position.line] || '').length);
}

function wordAt(text, position) {
    const offset = offsetAt(text, position);
    const left = text.slice(0, offset).match(/[A-Za-z_][A-Za-z0-9_]*$/);
    if (left) return { word: left[0], start: offset - left[0].length, end: offset };
    const right = text.slice(offset).match(/^[A-Za-z_][A-Za-z0-9_]*/);
    if (right) return { word: right[0], start: offset, end: offset + right[0].length };
    return null;
}

function range(text, start, end) { return { start: positionAt(text, start), end: positionAt(text, end) }; }

function filesUnder(dir, out = [], depth = 0) {
    if (out.length >= 500 || depth > 12) return out;
    let entries;
    try { entries = fs.readdirSync(dir, { withFileTypes: true }); } catch { return out; }
    for (const entry of entries) {
        if (entry.name === '.git' || entry.name === 'node_modules' || entry.name.startsWith('.hosc-lsp-')) continue;
        const full = path.join(dir, entry.name);
        if (entry.isDirectory()) filesUnder(full, out, depth + 1);
        else if (entry.isFile() && entry.name.endsWith('.hosc')) out.push(full);
        if (out.length >= 500) break;
    }
    return out;
}

function tempSource(uri, text) {
    const original = uriPath(uri);
    const dir = fs.existsSync(path.dirname(original)) ? path.dirname(original) : os.tmpdir();
    const file = path.join(dir, `.hosc-lsp-${process.pid}-${Date.now()}-${Math.random().toString(16).slice(2)}.hosc`);
    fs.writeFileSync(file, text, 'utf8');
    return file;
}

function diagnostics(uri, text) {
    const temp = tempSource(uri, text);
    try {
        const result = spawnSync(compiler, ['check', temp], { encoding: 'utf8', timeout: 15000, windowsHide: true });
        const output = `${result.stdout || ''}\n${result.stderr || ''}`;
        const items = [];
        for (const line of output.split(/\r?\n/)) {
            const match = line.match(/:(\d+):(\d+): (error|warning) (H\d+): (.*)$/);
            if (!match) continue;
            const row = Math.max(0, Number(match[1]) - 1);
            const col = Math.max(0, Number(match[2]) - 1);
            items.push({
                range: { start: { line: row, character: col }, end: { line: row, character: col + 1 } },
                severity: match[3] === 'error' ? 1 : 2,
                code: match[4],
                source: 'hosc',
                message: match[5]
            });
        }
        if (result.error && result.error.code === 'ENOENT') {
            items.push({ range: { start: { line: 0, character: 0 }, end: { line: 0, character: 1 } }, severity: 2, source: 'hosc', message: `Compiler not found: ${compiler}` });
        }
        return items;
    } finally {
        try { fs.unlinkSync(temp); } catch {}
    }
}

function publish(uri) {
    const doc = documents.get(uri);
    if (doc) notify('textDocument/publishDiagnostics', { uri, diagnostics: diagnostics(uri, doc.text), version: doc.version });
}

const symbols = [
    ['len', 'len(value)', 'Return the number of array items, map entries, or string code points.'],
    ['push', 'push(array, value)', 'Append a value to an array.'],
    ['pop', 'pop(array)', 'Remove and return the last array item.'],
    ['json.parse', 'json.parse(text)', 'Parse JSON text.'],
    ['json.stringify', 'json.stringify(value)', 'Encode a HOSC value as JSON.'],
    ['http.get', 'http.get(url)', 'HTTP GET. Requires host network opt-in.'],
    ['http.post', 'http.post(url, body, content_type)', 'HTTP POST. Requires host network opt-in.'],
    ['audio.play', 'audio.play(path)', 'Play an audio file.']
];
const keywords = ['package', 'import', 'func', 'return', 'let', 'var', 'const', 'if', 'else', 'while', 'for', 'break', 'continue', 'switch', 'case', 'default', 'print', 'prints', 'window', 'text', 'true', 'false', 'try', 'catch', 'throw', 'spawn', 'nil'];

function locationsFor(word, includeDeclaration) {
    const docs = new Map(documents);
    for (const file of filesUnder(rootPath)) {
        const uri = pathToFileURL(path.resolve(file)).href;
        if (!docs.has(uri)) {
            try { docs.set(uri, { text: fs.readFileSync(file, 'utf8'), version: 0 }); } catch {}
        }
    }
    const found = [];
    const re = new RegExp(`\\b${word.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\b`, 'g');
    for (const [uri, doc] of docs) {
        let match;
        while ((match = re.exec(doc.text))) {
            const before = doc.text.slice(Math.max(0, match.index - 20), match.index);
            const declaration = /\bfunc\s*$/.test(before);
            if (!includeDeclaration && declaration) continue;
            found.push({ uri, range: range(doc.text, match.index, match.index + word.length) });
        }
    }
    return found;
}

function format(uri, text) {
    const temp = tempSource(uri, text);
    try {
        const result = spawnSync(compiler, ['fmt', temp], { encoding: 'utf8', timeout: 15000, windowsHide: true });
        return !result.error && result.status === 0 ? fs.readFileSync(temp, 'utf8') : text;
    } finally {
        try { fs.unlinkSync(temp); } catch {}
    }
}

function handle(message) {
    const { id, method, params = {} } = message;
    if (method === 'initialize') {
        const rootUri = params.rootUri || params.workspaceFolders?.[0]?.uri;
        if (rootUri) rootPath = uriPath(rootUri);
        return response(id, { capabilities: {
            textDocumentSync: 1,
            completionProvider: { triggerCharacters: ['.', '('] },
            hoverProvider: true,
            definitionProvider: true,
            referencesProvider: true,
            documentSymbolProvider: true,
            documentFormattingProvider: true
        }, serverInfo: { name: 'hosc-language-server', version: '0.1.0' } });
    }
    if (method === 'initialized') return;
    if (method === 'shutdown') { shutdown = true; return response(id, null); }
    if (method === 'exit') { process.exit(shutdown ? 0 : 1); }
    if (method === 'textDocument/didOpen') {
        const d = params.textDocument; documents.set(d.uri, { text: d.text, version: d.version }); publish(d.uri); return;
    }
    if (method === 'textDocument/didChange') {
        const uri = params.textDocument.uri;
        const change = params.contentChanges?.[params.contentChanges.length - 1];
        if (change) documents.set(uri, { text: change.text, version: params.textDocument.version });
        publish(uri); return;
    }
    if (method === 'textDocument/didSave') { publish(params.textDocument.uri); return; }
    if (method === 'textDocument/didClose') {
        documents.delete(params.textDocument.uri);
        notify('textDocument/publishDiagnostics', { uri: params.textDocument.uri, diagnostics: [] }); return;
    }
    if (!message.hasOwnProperty('id')) return;
    const uri = params.textDocument?.uri;
    const doc = documents.get(uri);
    if (method.startsWith('textDocument/') && !doc) return response(id, null);
    const pos = params.position;
    if (method === 'textDocument/completion') {
        const items = keywords.map(label => ({ label, kind: 14 }));
        for (const [name, detail, documentation] of symbols) items.push({ label: name, kind: 3, detail, documentation });
        const decl = /\bfunc\s+([A-Za-z_][A-Za-z0-9_]*)/g;
        let match;
        while ((match = decl.exec(doc.text))) items.push({ label: match[1], kind: 3, detail: `func ${match[1]}` });
        return response(id, { isIncomplete: false, items });
    }
    if (method === 'textDocument/hover') {
        const word = wordAt(doc.text, pos);
        if (!word) return response(id, null);
        const item = symbols.find(s => s[0] === word.word);
        const f = doc.text.match(new RegExp(`\\bfunc\\s+${word.word}\\s*\\(([^)]*)\\)`));
        return response(id, item ? { contents: { kind: 'markdown', value: `\`\`\`${item[1]}\n\`\`\`\n${item[2]}` }, range: range(doc.text, word.start, word.end) }
            : f ? { contents: { kind: 'markdown', value: `\`\`\`hosc\nfunc ${word.word}(${f[1]})\n\`\`\`` }, range: range(doc.text, word.start, word.end) } : null);
    }
    if (method === 'textDocument/definition') {
        const word = wordAt(doc.text, pos);
        if (!word) return response(id, null);
        const candidates = new Map(documents);
        for (const file of filesUnder(rootPath)) {
            const targetUri = pathToFileURL(path.resolve(file)).href;
            if (candidates.has(targetUri)) continue;
            try { candidates.set(targetUri, { text: fs.readFileSync(file, 'utf8'), version: 0 }); } catch {}
        }
        for (const [targetUri, target] of candidates) {
            const re = new RegExp(`\\bfunc\\s+${word.word}\\b`);
            const found = re.exec(target.text);
            if (found) {
                const start = found.index + found[0].lastIndexOf(word.word);
                return response(id, { uri: targetUri, range: range(target.text, start, start + word.word.length) });
            }
        }
        return response(id, null);
    }
    if (method === 'textDocument/references') {
        const word = wordAt(doc.text, pos);
        return response(id, word ? locationsFor(word.word, params.context?.includeDeclaration !== false) : []);
    }
    if (method === 'textDocument/documentSymbol') {
        const result = [];
        const re = /\bfunc\s+([A-Za-z_][A-Za-z0-9_]*)/g;
        let match;
        while ((match = re.exec(doc.text))) {
            const start = match.index, end = doc.text.indexOf('\n}', re.lastIndex);
            result.push({ name: match[1], kind: 12, range: range(doc.text, start, end < 0 ? re.lastIndex : end + 2), selectionRange: range(doc.text, start + match[0].lastIndexOf(match[1]), start + match[0].lastIndexOf(match[1]) + match[1].length) });
        }
        return response(id, result);
    }
    if (method === 'textDocument/formatting') {
        return response(id, [{ range: range(doc.text, 0, doc.text.length), newText: format(uri, doc.text) }]);
    }
    return response(id, null);
}

function consume() {
    for (;;) {
        if (expectedLength < 0) {
            const marker = input.indexOf('\r\n\r\n');
            if (marker < 0) return;
            const header = input.slice(0, marker).toString('ascii');
            const match = header.match(/Content-Length:\s*(\d+)/i);
            input = input.slice(marker + 4);
            if (!match) { input = Buffer.alloc(0); return; }
            expectedLength = Number(match[1]);
        }
        if (input.length < expectedLength) return;
        const body = input.slice(0, expectedLength).toString('utf8');
        input = input.slice(expectedLength);
        expectedLength = -1;
        try { handle(JSON.parse(body)); } catch (e) {
            const parsed = (() => { try { return JSON.parse(body); } catch { return null; } })();
            if (parsed && Object.prototype.hasOwnProperty.call(parsed, 'id')) error(parsed.id, -32603, String(e));
        }
    }
}

process.stdin.on('data', chunk => { input = Buffer.concat([input, chunk]); consume(); });
