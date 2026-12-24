/**
 * Run a command while holding the lock on the build trees, so that agents sharing one working
 * tree take turns at ninja and ctest.
 *
 * Two ninja runs in one build directory corrupt it, and two builds at once slow each other down.
 * Every build, test run and analysis run in a shared tree goes through this script.
 *
 *     node scripts/lock.ts -- scripts\build.cmd v3dtest_image
 *     node scripts/lock.ts -- scripts\test.cmd -R image
 *     node scripts/lock.ts --status
 *
 * The lock is the directory out/build/build.lock. Creating a directory either succeeds or fails
 * as one step, so two runs cannot both take it. The directory holds a file named owner that
 * records the process holding the lock, the command it runs and when it took the lock. --status
 * prints that record, or says that the lock is free.
 *
 * A run that finds the lock held waits, and checks again every two seconds. It takes the lock
 * over when the lock is stale:
 *
 * - A lock with an owner record is stale once that process has ended.
 * - A lock with no record is stale once it is a minute old and no ninja, compiler, linker or
 *   ctest process is running. A lock made by hand with mkdir has no record.
 *
 * The command runs with the lock held, in the current directory, and its exit status becomes this
 * script's. On Windows it runs through cmd.exe, so a .cmd script runs, and the slashes of its first
 * word are turned into backslashes. The lock is released when the command ends.
 *
 * The exit status is the command's, 2 when the script is used wrongly or the command cannot start,
 * and 0 for --status.
 *
 * Node runs this file directly, with its types stripped. It uses only Node's built-in modules and
 * the gates' modules in scripts/lib.
 */

import { spawnSync } from 'node:child_process';
import * as fs from 'node:fs';
import * as path from 'node:path';
import process from 'node:process';

import { options, runGate, UsageError } from './lib/cli.ts';
import { GateError } from './lib/git.ts';
import { ROOT } from './lib/tree.ts';

const USAGE = 'usage: node scripts/lock.ts -- <command> [<argument>...] | --status';

/** The lock every build tree under out/build shares. */
export const LOCK = path.join(ROOT, 'out', 'build', 'build.lock');

/** How often a waiting run checks the lock, and how often it says it is still waiting. */
const POLL_MS = 2000;
const REMIND_MS = 5 * 60 * 1000;

/** How old a lock with no owner record must be before it can be stale. */
export const UNRECORDED_GRACE_MS = 60 * 1000;

/** The processes that show a build or a test run is going on, by image name without .exe. */
const TOOLS = new Set(['ninja', 'cl', 'link', 'lib', 'ctest', 'cmake', 'clang-cl', 'lld-link']);

/** The record a lock holds of the run that took it. */
export interface Owner {
    pid: number;
    command: string;
    started: string;
}

/** What the waiting run needs to know about the machine, so a test can supply it. */
export interface Machine {
    running(pid: number): boolean;
    toolsRunning(): boolean;
    now(): number;
    sleep(ms: number): void;
}

/** The code of a system error, such as EEXIST, or null for anything else thrown. */
function errorCode(error: unknown): string | null {
    return error instanceof Error && 'code' in error && typeof error.code === 'string' ? error.code : null;
}

/** True when a process with this id is running. */
function pidRunning(pid: number): boolean {
    try {
        process.kill(pid, 0);
        return true;
    } catch (error) {
        // EPERM means the process exists and belongs to someone else
        return errorCode(error) === 'EPERM';
    }
}

/** The image names of the running processes, in lower case and without .exe. */
function processNames(): string[] {
    const windows = process.platform === 'win32';
    const listing = windows
        ? spawnSync('tasklist', ['/fo', 'csv', '/nh'], { encoding: 'utf8' })
        : spawnSync('ps', ['-A', '-o', 'comm='], { encoding: 'utf8' });
    if (listing.status !== 0 || typeof listing.stdout !== 'string') {
        return [];
    }
    return listing.stdout
        .split(/\r?\n/)
        .map((line) => (windows ? (line.split('","')[0] ?? '').replace(/^"/, '') : path.basename(line.trim())))
        .map((name) => name.toLowerCase().replace(/\.exe$/, ''))
        .filter((name) => name !== '');
}

/** The machine this script runs on. */
export const MACHINE: Machine = {
    running: pidRunning,
    toolsRunning: () => processNames().some((name) => TOOLS.has(name)),
    now: () => Date.now(),
    sleep: (ms) => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms),
};

/** The owner record of a lock directory, or null when it has none or it cannot be read. */
export function readOwner(lock: string): Owner | null {
    try {
        const value: unknown = JSON.parse(fs.readFileSync(path.join(lock, 'owner'), 'utf8'));
        if (typeof value === 'object' && value !== null && 'pid' in value && typeof value.pid === 'number' && Number.isInteger(value.pid)) {
            const command = 'command' in value && typeof value.command === 'string' ? value.command : '';
            const started = 'started' in value && typeof value.started === 'string' ? value.started : '';
            return { pid: value.pid, command, started };
        }
    } catch {
        // a lock with no record, or one whose record is still being written
    }
    return null;
}

/** The age of a lock directory in milliseconds, or null when it is gone. */
function lockAge(lock: string, machine: Machine): number | null {
    try {
        return machine.now() - fs.statSync(lock).mtimeMs;
    } catch {
        return null;
    }
}

/** Whether a held lock is stale, by its owner record and its age. */
export function isStale(owner: Owner | null, ageMs: number, machine: Machine): boolean {
    if (owner !== null) {
        return !machine.running(owner.pid);
    }
    return ageMs >= UNRECORDED_GRACE_MS && !machine.toolsRunning();
}

/**
 * Removes a stale lock, unless another run has replaced it since it was judged stale. The lock is
 * moved aside first, so that two runs that judge it stale cannot both remove it.
 */
function removeStale(lock: string, seen: Owner | null): void {
    const aside = `${lock}.stale-${process.pid}`;
    try {
        fs.renameSync(lock, aside);
    } catch {
        // another run moved it first
        return;
    }
    const moved = readOwner(aside);
    if ((moved?.pid ?? null) !== (seen?.pid ?? null)) {
        try {
            fs.renameSync(aside, lock);
        } catch {
            // the lock was taken again meanwhile; the moved one is that run's and is lost
        }
        return;
    }
    fs.rmSync(aside, { recursive: true, force: true });
}

/** Describes who holds a lock, for a waiting run and for --status. */
export function describeOwner(owner: Owner | null): string {
    return owner === null ? 'a run that left no record' : `process ${owner.pid} since ${owner.started}: ${owner.command}`;
}

/**
 * Takes the lock, waiting while another run holds it, and returns the function that releases it.
 * With a timeout, a run that waits that long throws instead.
 */
export function acquire(lock: string, command: string, machine: Machine = MACHINE, timeoutMs = Infinity): () => void {
    fs.mkdirSync(path.dirname(lock), { recursive: true });
    const began = machine.now();
    let reminded = -Infinity;
    for (;;) {
        try {
            fs.mkdirSync(lock);
            const owner: Owner = { pid: process.pid, command, started: new Date(machine.now()).toISOString() };
            fs.writeFileSync(path.join(lock, 'owner'), JSON.stringify(owner));
            return () => {
                if (readOwner(lock)?.pid === process.pid) {
                    fs.rmSync(lock, { recursive: true, force: true });
                }
            };
        } catch (error) {
            if (errorCode(error) !== 'EEXIST') {
                throw error;
            }
        }
        const owner = readOwner(lock);
        const age = lockAge(lock, machine);
        if (age === null) {
            continue;
        }
        if (isStale(owner, age, machine)) {
            process.stderr.write(`lock.ts: taking over a stale lock held by ${describeOwner(owner)}\n`);
            removeStale(lock, owner);
            continue;
        }
        if (machine.now() - began >= timeoutMs) {
            throw new GateError(`the lock is held by ${describeOwner(owner)}`);
        }
        if (machine.now() - reminded >= REMIND_MS) {
            process.stderr.write(`lock.ts: waiting for the lock held by ${describeOwner(owner)}\n`);
            reminded = machine.now();
        }
        machine.sleep(POLL_MS);
    }
}

/** Quotes one argument for cmd.exe when it holds a space or a character cmd.exe reads. */
function quoteForCmd(arg: string): string {
    return /[\s&|<>^()"]/.test(arg) || arg === '' ? `"${arg.replaceAll('"', '""')}"` : arg;
}

/** The line cmd.exe runs for a command: its first word with backslashes, then its arguments. */
export function cmdLine(args: readonly string[]): string {
    const [first = '', ...rest] = args;
    return [first.replaceAll('/', '\\'), ...rest].map(quoteForCmd).join(' ');
}

/** Runs a command, and returns its exit status. */
function runCommand(args: readonly string[]): number {
    const [first, ...rest] = args;
    if (first === undefined) {
        throw new UsageError(USAGE);
    }
    const run =
        process.platform === 'win32'
            ? spawnSync('cmd.exe', ['/d', '/s', '/c', `"${cmdLine(args)}"`], { stdio: 'inherit', windowsVerbatimArguments: true })
            : spawnSync(first, rest, { stdio: 'inherit' });
    if (run.error !== undefined) {
        throw new GateError(`${first}: ${run.error.message}`);
    }
    return run.status ?? 1;
}

function main(): number {
    const { values, positionals } = options(USAGE, { status: { type: 'boolean' } }, true);
    if (values.status === true) {
        if (positionals.length > 0) {
            throw new UsageError(USAGE);
        }
        const held = fs.existsSync(LOCK);
        process.stdout.write(held ? `held by ${describeOwner(readOwner(LOCK))}\n` : 'free\n');
        return 0;
    }
    if (positionals.length === 0) {
        throw new UsageError(USAGE);
    }
    const release = acquire(LOCK, positionals.join(' '));
    process.on('exit', release);
    try {
        return runCommand(positionals);
    } finally {
        release();
    }
}

runGate(import.meta.url, main);
