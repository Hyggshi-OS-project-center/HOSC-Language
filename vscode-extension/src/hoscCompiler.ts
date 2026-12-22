import * as vscode from 'vscode';
import * as path from 'path';
import { execFile } from 'child_process';
import { findTool } from './findTool';

/**
 * Real diagnostics come from the actual `hosc` compiler's `check`
 * subcommand (`hosc check <file.hosc>` — "Implemented", per docs/api.md),
 * not from a client-side regex guesser. The repo already has an official
 * `lsp/` that works this way (`lsp/src/diagnostics.ts`:
 * parseHoscDiagnosticsLine / parseHoscDiagnosticsOutput /
 * toLanguageServerDiagnostics, shelling out to hosc.exe) — this mirrors
 * that approach so this extension doesn't drift from the real grammar
 * the way an invented linter inevitably will.
 *
 * Output format (docs/api.md):
 *   <file>:<line>:<col>: <severity> <code>:
 *   <message>
 *
 *   <source_line>
 *   ^~~~~
 */

export interface HoscDiagnostic {
    line: number; // 1-based, as printed by the compiler
    col: number; // 1-based
    severity: 'error' | 'warning';
    code: string;
    message: string;
}

const HEADER_RE = /^(.*):(\d+):(\d+):\s+(error|warning)\s+(H\d+):\s*$/;

export function parseHoscDiagnosticsOutput(output: string): HoscDiagnostic[] {
    const lines = output.split(/\r\n|\r|\n/);
    const diagnostics: HoscDiagnostic[] = [];

    for (let i = 0; i < lines.length; i++) {
        const m = HEADER_RE.exec(lines[i].trim());
        if (!m) continue;
        const [, , lineStr, colStr, severity, code] = m;

        // The message is the next non-empty line after the header.
        let j = i + 1;
        while (j < lines.length && lines[j].trim().length === 0) j++;
        const message = j < lines.length ? lines[j].trim() : '';

        diagnostics.push({
            line: parseInt(lineStr, 10),
            col: parseInt(colStr, 10),
            severity: severity as 'error' | 'warning',
            code,
            message,
        });
    }

    return diagnostics;
}

export function toVsCodeDiagnostics(document: vscode.TextDocument, hoscDiags: HoscDiagnostic[]): vscode.Diagnostic[] {
    // H003 only says "run me with hosc_framework"; it is not a mistake in the file.
    return hoscDiags.filter(d => d.code !== 'H003').map(d => {
        const line = Math.max(d.line - 1, 0);
        const col = Math.max(d.col - 1, 0);
        const lineText = line < document.lineCount ? document.lineAt(line).text : '';
        const endCol = Math.max(col + 1, Math.min(col + 1, lineText.length || col + 1));
        const range = new vscode.Range(line, col, line, Math.max(endCol, col + 1));
        const diag = new vscode.Diagnostic(
            range,
            d.message || `${d.code}`,
            d.severity === 'warning' ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Error
        );
        diag.code = d.code;
        diag.source = 'hosc';
        return diag;
    });
}

/** Path to the `hosc` executable used for diagnostics. */
export function resolveHoscExecutable(document: vscode.TextDocument): string | undefined {
    const folder = vscode.workspace.getWorkspaceFolder(document.uri);
    const folderPath = folder?.uri.fsPath;

    const config = vscode.workspace.getConfiguration('hosc', document.uri);
    const root = folderPath || path.dirname(document.uri.fsPath);
    return findTool('hosc', root, config.get<string>('executablePath'));
}

export function runHoscCheck(executable: string, filePath: string, cwd: string | undefined): Promise<{ output: string; failed: boolean }> {
    return new Promise(resolve => {
        execFile(executable, ['check', filePath], { cwd, timeout: 10000 }, (error, stdout, stderr) => {
            if (error && (error as NodeJS.ErrnoException).code === 'ENOENT') {
                resolve({ output: '', failed: true });
                return;
            }
            resolve({ output: `${stdout}\n${stderr}`, failed: false });
        });
    });
}
