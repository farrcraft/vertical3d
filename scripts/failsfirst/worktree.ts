/**
 * The worktree the change is built in: the head revision with everything outside tests/ at
 * the base.
 */

import * as fs from 'node:fs';
import * as path from 'node:path';

import { ROOT, isTestPath } from '../lib/tree.ts';
import { dropSource, listedSources } from './cmake.ts';
import { git } from './repo.ts';
import type { Change, Drop } from './types.ts';

// True when the directory is a worktree that is still registered with the repository.
function isWorktree(worktree: string): boolean {
    return fs.existsSync(path.join(worktree, '.git')) && git(['rev-parse', '--git-dir'], worktree, false).code === 0;
}

type Kept = { bytes: Buffer; atime: Date; mtime: Date };

// Splits git's -z output into paths. A rename or copy in a status entry is followed by its old
// path, which is skipped.
export function zPaths(output: string, status: boolean): string[] {
    const fields = output.split('\0').filter((f) => f.length > 0);
    const paths: string[] = [];
    for (let i = 0; i < fields.length; i++) {
        const field = fields[i] ?? '';
        if (!status) {
            paths.push(field);
            continue;
        }
        paths.push(field.slice(3));
        if (field[0] === 'R' || field[0] === 'C') {
            i++;
        }
    }
    return paths;
}

// The bytes and times of every file that setting up the worktree may rewrite. These are the
// files an earlier run changed, the files that differ between the worktree's revision and the
// head, and the files the changeset touched.
function keepTimes(worktree: string, head: string, changes: Change[]): Map<string, Kept> {
    const files = new Set(changes.map((c) => c.file));
    for (const file of zPaths(git(['status', '--porcelain=v1', '-z', '--untracked-files=all'], worktree).stdout, true)) {
        files.add(file);
    }
    for (const file of zPaths(git(['diff', '--name-only', '-z', 'HEAD', head], worktree).stdout, false)) {
        files.add(file);
    }
    const kept = new Map<string, Kept>();
    for (const file of files) {
        const full = path.join(worktree, ...file.split('/'));
        const stat = fs.statSync(full, { throwIfNoEntry: false });
        if (stat?.isFile()) {
            kept.set(full, { bytes: fs.readFileSync(full), atime: stat.atime, mtime: stat.mtime });
        }
    }
    return kept;
}

// Gives each file whose bytes came back unchanged its earlier times, so the build does not
// compile it or what includes it again. A file whose bytes changed keeps its new time.
function restoreTimes(kept: Map<string, Kept>): number {
    let restored = 0;
    for (const [full, before] of kept) {
        if (fs.existsSync(full) && fs.readFileSync(full).equals(before.bytes)) {
            fs.utimesSync(full, before.atime, before.mtime);
            restored++;
        }
    }
    return restored;
}

// Makes the worktree: the head revision with every file outside tests/ at its base version.
// A worktree left by an earlier run is reset to the head. Each file that comes back with the
// bytes it had keeps its time, so the build compiles only what differs from the last run.
// Returns, for each suite, the sources dropped from its list because the change added them.
export function makeWorktree(head: string, base: string, changes: Change[], worktree: string): Map<string, Drop[]> {
    console.log(`worktree: ${worktree}`);
    let kept = new Map<string, Kept>();
    if (isWorktree(worktree)) {
        kept = keepTimes(worktree, head, changes);
        git(['reset', '-q', '--hard', head], worktree);
        git(['clean', '-q', '-f', '-d', '-x'], worktree);
    } else {
        fs.rmSync(worktree, { recursive: true, force: true });
        git(['worktree', 'prune'], ROOT, false);
        git(['worktree', 'add', '--detach', worktree, head]);
    }
    // a deleted file comes back even under tests/, because a base CMakeLists.txt may add the
    // test directory it was in. A head list does not name it, so it builds into nothing
    const restore = changes.filter((c) => c.status === 'D' || (!isTestPath(c.file) && c.status !== 'A')).map((c) => c.file);
    const remove = changes.filter((c) => !isTestPath(c.file) && c.status === 'A').map((c) => c.file);
    for (let i = 0; i < restore.length; i += 100) {
        git(['checkout', base, '--', ...restore.slice(i, i + 100)], worktree);
    }
    for (let i = 0; i < remove.length; i += 100) {
        git(['rm', '-q', '--', ...remove.slice(i, i + 100)], worktree);
    }
    console.log(`restored ${restore.length} files to ${base.slice(0, 9)}, removed ${remove.length} non-test files it added`);

    // a head list that names a source the change added would stop the configure
    const removed = new Set(remove);
    const dropped = new Map<string, Drop[]>();
    for (const { suite, directory, source } of listedSources(head)) {
        if (removed.has(source) && dropSource(worktree, directory, suite, source)) {
            console.log(`dropped ${source} from v3dtest_${suite}: the change added it`);
            dropped.set(suite, [...(dropped.get(suite) ?? []), { source, added: true }]);
        }
    }
    if (kept.size > 0) {
        console.log(`kept the times of ${restoreTimes(kept)} of ${kept.size} files whose bytes are unchanged`);
    }
    return dropped;
}

export function removeWorktree(worktree: string): void {
    if (git(['worktree', 'remove', '--force', worktree], ROOT, false).code !== 0) {
        fs.rmSync(worktree, { recursive: true, force: true });
        git(['worktree', 'prune'], ROOT, false);
    }
}
