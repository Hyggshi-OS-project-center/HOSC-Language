import * as fs from 'fs';
import * as path from 'path';

/**
 * Locate a HOSC tool: the configured path, else the shallowest file with that
 * name inside the workspace, else the bare name (resolved through PATH).
 */
export function findTool(name: string, root: string, configured?: string): string {
    if (configured?.trim()) {
        return path.resolve(root, configured);
    }
    const file = process.platform === 'win32' ? `${name}.exe` : name;
    let level = [root];
    for (let depth = 0; depth <= 4 && level.length; depth++) {
        const next: string[] = [];
        for (const dir of level) {
            let entries: fs.Dirent[];
            try { entries = fs.readdirSync(dir, { withFileTypes: true }); } catch { continue; }
            for (const e of entries) {
                if (e.isFile() && e.name === file) { return path.join(dir, e.name); }
                if (e.isDirectory() && !e.name.startsWith('.') && e.name !== 'node_modules') {
                    next.push(path.join(dir, e.name));
                }
            }
        }
        level = next;
    }
    return file;
}
