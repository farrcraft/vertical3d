/**
 * Tests for scripts/vcpkgdelta.ts, which keeps a cache entry of the vcpkg archives one job adds
 * to another job's entry.
 *
 * Run them with node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { archives, delta, installed, same } from '../vcpkgdelta.ts';

const SCRIPT = fileURLToPath(new URL('../vcpkgdelta.ts', import.meta.url));

const STATUS = [
    'Package: oidn\nVersion: 2.5.1\nAbi: aa11\nStatus: install ok installed',
    'Package: hiprt\nVersion: 3.2\nAbi: bb22\nStatus: install ok installed',
    'Package: tbb\nVersion: 2023\nAbi: cc33\nStatus: install ok installed',
    'Package: gone\nVersion: 1\nAbi: dd44\nStatus: purge ok not-installed',
].join('\n\n');

/** A binary cache directory holding an empty archive for each ABI, laid out as vcpkg lays it. */
function cacheOf(root: string, name: string, abis: readonly string[]): string {
    const directory = path.join(root, name);
    for (const abi of abis) {
        fs.mkdirSync(path.join(directory, abi.slice(0, 2)), { recursive: true });
        fs.writeFileSync(path.join(directory, abi.slice(0, 2), `${abi}.zip`), abi);
    }
    fs.mkdirSync(directory, { recursive: true });
    return directory;
}

/** Runs the script and returns its exit status and what it wrote to GITHUB_OUTPUT. */
function run(root: string, args: readonly string[]): { status: number | null; output: string } {
    const output = path.join(root, 'github-output');
    fs.writeFileSync(output, '');
    const result = spawnSync(process.execPath, [SCRIPT, ...args], { env: { ...process.env, GITHUB_OUTPUT: output }, encoding: 'utf8' });
    return { status: result.status, output: fs.readFileSync(output, 'utf8') };
}

test('vcpkgdelta reads as installed only the packages whose status says so', () => {
    assert.deepEqual([...installed(STATUS)].toSorted(), ['aa11', 'bb22', 'cc33']);
    assert.deepEqual([...installed(STATUS.replaceAll('\n', '\r\n'))].toSorted(), ['aa11', 'bb22', 'cc33']);
});

test('vcpkgdelta keeps in the delta what was used and present, and not in the base', () => {
    const used = new Set(['aa11', 'bb22', 'cc33']);
    assert.deepEqual([...delta(used, new Set(['aa11', 'bb22', 'cc33', 'ee55']), new Set(['cc33', 'ee55']))].toSorted(), ['aa11', 'bb22']);
    assert.deepEqual([...delta(used, new Set(['aa11', 'cc33']), new Set())].toSorted(), ['aa11', 'cc33']);
});

test('vcpkgdelta compares sets by their members', () => {
    assert.ok(same(new Set(['a', 'b']), new Set(['b', 'a'])));
    assert.ok(!same(new Set(['a']), new Set(['a', 'b'])));
    assert.ok(!same(new Set(['a', 'c']), new Set(['a', 'b'])));
});

test('vcpkgdelta merges the delta into the cache and lists what the base brought', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    const cache = cacheOf(root, 'cache', ['cc33', 'ee55']);
    const own = cacheOf(root, 'delta', ['aa11']);
    const list = path.join(root, 'base.txt');
    assert.equal(run(root, ['merge', '--cache', cache, '--delta', own, '--list', list]).status, 0);
    assert.equal(fs.readFileSync(list, 'utf8'), 'cc33\nee55\n');
    assert.deepEqual([...archives(cache).keys()].toSorted(), ['aa11', 'cc33', 'ee55']);
});

test('vcpkgdelta makes the binary cache directory when neither restore brought one', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    const cache = path.join(root, 'cache');
    const list = path.join(root, 'base.txt');
    assert.equal(run(root, ['merge', '--cache', cache, '--delta', path.join(root, 'delta'), '--list', list]).status, 0);
    assert.ok(fs.statSync(cache).isDirectory());
    assert.equal(fs.readFileSync(list, 'utf8'), '');
});

test('vcpkgdelta stages only what the base lacks, and says when the delta changed', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    const cache = cacheOf(root, 'cache', ['aa11', 'bb22', 'cc33', 'ee55', 'ff66']);
    // the delta a run restored: a stale archive, and one still used
    const own = cacheOf(root, 'delta', ['aa11', 'ff66']);
    const list = path.join(root, 'base.txt');
    fs.writeFileSync(list, 'cc33\nee55\n');
    const status = path.join(root, 'status');
    fs.writeFileSync(status, STATUS);
    const args = ['stage', '--cache', cache, '--delta', own, '--list', list, '--status', status];

    const first = run(root, args);
    assert.equal(first.status, 0);
    assert.equal(first.output, 'changed=true\n');
    assert.deepEqual([...archives(own).keys()].toSorted(), ['aa11', 'bb22']);

    const second = run(root, args);
    assert.equal(second.status, 0);
    assert.equal(second.output, 'changed=false\n');
});

test('vcpkgdelta refuses a status file that names no installed package', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    const cache = cacheOf(root, 'cache', ['aa11']);
    const own = cacheOf(root, 'delta', []);
    const list = path.join(root, 'base.txt');
    fs.writeFileSync(list, '');
    const status = path.join(root, 'status');
    fs.writeFileSync(status, 'Package: gone\nAbi: dd44\nStatus: purge ok not-installed');
    assert.notEqual(run(root, ['stage', '--cache', cache, '--delta', own, '--list', list, '--status', status]).status, 0);
});

test('vcpkgdelta keeps only the archives the install used', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    // dd44 is named by the status file but not installed, and ee55 is not named at all
    const cache = cacheOf(root, 'cache', ['aa11', 'bb22', 'cc33', 'dd44', 'ee55']);
    const status = path.join(root, 'status');
    fs.writeFileSync(status, STATUS);
    assert.equal(run(root, ['keep', '--cache', cache, '--status', status]).status, 0);
    assert.deepEqual([...archives(cache).keys()].toSorted(), ['aa11', 'bb22', 'cc33']);
});

test('vcpkgdelta keeps every archive when the status file names no installed package', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    const cache = cacheOf(root, 'cache', ['aa11', 'dd44']);
    const status = path.join(root, 'status');
    fs.writeFileSync(status, 'Package: gone\nAbi: dd44\nStatus: purge ok not-installed');
    assert.notEqual(run(root, ['keep', '--cache', cache, '--status', status]).status, 0);
    assert.deepEqual([...archives(cache).keys()].toSorted(), ['aa11', 'dd44']);
});

test('vcpkgdelta ends with its usage and status 2 when a command lacks an option', () => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vcpkgdelta-'));
    assert.equal(run(root, ['stage', '--cache', root]).status, 2);
    assert.equal(run(root, ['keep', '--cache', root]).status, 2);
    assert.equal(run(root, ['clear']).status, 2);
});
