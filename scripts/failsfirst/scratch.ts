/**
 * The scratch directory that holds the worktree and its build between runs, and the lock that
 * keeps two runs out of one directory.
 */

import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import process from 'node:process';

import { GateError } from '../lib/git.ts';

// The directory a run keeps its worktree and build in when no --scratch is given. Each main
// build has its own, because the worktree build reuses that build's packages and settings.
export function defaultScratch(build: string): string {
    return path.join(os.tmpdir(), 'v3d-failsfirst', path.basename(build));
}

// The code of a system error, such as EEXIST, or null for anything else thrown.
function errorCode(error: unknown): string | null {
    return error instanceof Error && 'code' in error && typeof error.code === 'string' ? error.code : null;
}

// True when a process with this id is running.
function running(pid: number): boolean {
    try {
        process.kill(pid, 0);
        return true;
    } catch (error) {
        // EPERM means the process exists and belongs to someone else
        return errorCode(error) === 'EPERM';
    }
}

// Takes the lock on the scratch directory, and returns the function that releases it. A lock
// left by a run that has ended is taken over.
export function lockScratch(scratch: string): () => void {
    fs.mkdirSync(path.dirname(scratch), { recursive: true });
    const lock = scratch + '.lock';
    for (let attempt = 0; attempt < 2; attempt++) {
        try {
            fs.writeFileSync(lock, String(process.pid), { flag: 'wx' });
            return () => fs.rmSync(lock, { force: true });
        } catch (error) {
            if (errorCode(error) !== 'EEXIST') {
                throw error;
            }
        }
        const holder = Number(fs.readFileSync(lock, 'utf8').trim());
        if (Number.isInteger(holder) && holder > 0 && running(holder)) {
            throw new GateError(`another run (process ${holder}) is using ${scratch}; wait for it, or pass --scratch`);
        }
        console.log(`taking over ${lock}: process ${holder} is not running`);
        fs.rmSync(lock, { force: true });
    }
    throw new GateError(`could not take ${lock}`);
}
