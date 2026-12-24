/**
 * Tests for scripts/lock.ts, which runs a command while holding the lock on the build trees.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import process from 'node:process';
import { test } from 'node:test';

import { acquire, cmdLine, isStale, type Machine, readOwner, UNRECORDED_GRACE_MS } from '../lock.ts';

/** A machine on which the given processes run, with a clock that a sleep moves on. */
function machine(live: readonly number[], tools = false): Machine {
    let clock = Date.now();
    return {
        running: (pid) => live.includes(pid),
        toolsRunning: () => tools,
        now: () => clock,
        sleep: (ms) => {
            clock += ms;
        },
    };
}

/** A lock path in a new temporary directory. */
function scratchLock(): string {
    return path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'v3d-lock-')), 'build.lock');
}

/** Makes a lock as another run left it, with an owner record when a pid is given. */
function heldBy(lock: string, pid: number | null): void {
    fs.mkdirSync(lock);
    if (pid !== null) {
        fs.writeFileSync(path.join(lock, 'owner'), JSON.stringify({ pid, command: 'ninja', started: 'then' }));
    }
}

test('lock takes a free lock, records its own process, and removes the lock on release', () => {
    const lock = scratchLock();
    const release = acquire(lock, 'scripts\\build.cmd pong', machine([process.pid]));
    assert.equal(readOwner(lock)?.pid, process.pid);
    assert.equal(readOwner(lock)?.command, 'scripts\\build.cmd pong');
    release();
    assert.equal(fs.existsSync(lock), false);
});

test('lock waits while the process that holds the lock runs', () => {
    const lock = scratchLock();
    heldBy(lock, 4242);
    assert.throws(() => acquire(lock, 'ninja', machine([4242]), 10_000), /held by process 4242/);
    assert.equal(readOwner(lock)?.pid, 4242);
});

test('lock takes over a lock whose process has ended', () => {
    const lock = scratchLock();
    heldBy(lock, 4242);
    const release = acquire(lock, 'ninja', machine([]), 10_000);
    assert.equal(readOwner(lock)?.pid, process.pid);
    release();
});

test('lock leaves a lock it no longer holds in place on release', () => {
    const lock = scratchLock();
    const release = acquire(lock, 'ninja', machine([]));
    fs.writeFileSync(path.join(lock, 'owner'), JSON.stringify({ pid: 4242, command: 'ninja', started: 'now' }));
    release();
    assert.equal(readOwner(lock)?.pid, 4242);
});

test('a lock with no record is held while a build tool runs, or while it is young', () => {
    const quiet = machine([]);
    const building = machine([], true);
    assert.equal(isStale(null, UNRECORDED_GRACE_MS, quiet), true);
    assert.equal(isStale(null, UNRECORDED_GRACE_MS, building), false);
    assert.equal(isStale(null, UNRECORDED_GRACE_MS - 1, quiet), false);
});

test('a lock with a record is held while its process runs, whatever its age', () => {
    const owner = { pid: 4242, command: 'ninja', started: 'then' };
    assert.equal(isStale(owner, 0, machine([4242])), false);
    assert.equal(isStale(owner, 10 * UNRECORDED_GRACE_MS, machine([4242])), false);
    assert.equal(isStale(owner, 0, machine([], true)), true);
});

test('lock takes over a lock made by hand once it is old and nothing builds', () => {
    const lock = scratchLock();
    heldBy(lock, null);
    const old = new Date(Date.now() - 2 * UNRECORDED_GRACE_MS);
    fs.utimesSync(lock, old, old);
    const release = acquire(lock, 'ninja', machine([]), 10_000);
    assert.equal(readOwner(lock)?.pid, process.pid);
    release();
});

test('cmd.exe is given backslashes in the command and quotes around an argument with a space', () => {
    assert.equal(cmdLine(['scripts/build.cmd', 'v3dtest_image']), 'scripts\\build.cmd v3dtest_image');
    assert.equal(cmdLine(['scripts/test.cmd', '-R', 'a b']), 'scripts\\test.cmd -R "a b"');
    assert.equal(cmdLine(['scripts/test.cmd', 'x&y', '']), 'scripts\\test.cmd "x&y" ""');
});
