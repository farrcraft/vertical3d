/**
 * Tests for scripts/prunefeed.ts, which deletes the versions in vcpkg's feed that no set uses.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { abiOf, installedAbis, isKept, isVersion, tripletOf, unused, type Version } from '../prunefeed.ts';

const ZLIB = 'a'.repeat(64);
const ZLIB_OLD = 'b'.repeat(64);
const USD = 'c'.repeat(64);
const DAY = 24 * 60 * 60 * 1000;
const NOW = Date.parse('2026-12-31T00:00:00Z');

/** A version vcpkg pushed for an ABI, last touched a number of days before NOW. */
function version(id: number, abi: string, age: number): Version {
    const when = new Date(NOW - age * DAY).toISOString();
    return { id, name: `1.3.1-vcpkg${abi}`, created_at: when, updated_at: when };
}

const STATUS = [
    'Package: zlib',
    'Version: 1.3.1',
    'Architecture: x64-windows',
    'Multi-Arch: same',
    `Abi: ${ZLIB_OLD}`,
    'Status: install ok installed',
    '',
    'Package: usd',
    'Version: 25.11',
    'Architecture: x64-windows',
    `Abi: ${USD.toUpperCase()}`,
    'Status: install ok installed',
    '',
    'Package: usd',
    'Feature: imaging',
    'Architecture: x64-windows',
    'Depends: usd',
    'Status: install ok installed',
    '',
].join('\n');

test('prunefeed takes the ABI of every installed package, and none from a feature', () => {
    assert.deepEqual([...installedAbis([STATUS])].toSorted(), [ZLIB_OLD, USD]);
});

test('prunefeed takes a later update over the status file, so a rebuilt package has its new ABI', () => {
    const update = [
        'Package: zlib',
        'Version: 1.3.1',
        'Architecture: x64-windows',
        `Abi: ${ZLIB}`,
        'Status: install ok installed',
        '',
    ].join('\n');
    assert.deepEqual([...installedAbis([STATUS, update])].toSorted(), [ZLIB, USD]);
});

test('prunefeed leaves out a package that was removed', () => {
    const removed = [
        'Package: usd',
        'Version: 25.11',
        'Architecture: x64-windows',
        `Abi: ${USD}`,
        'Status: purge ok not-installed',
        '',
    ].join('\r\n');
    assert.deepEqual([...installedAbis([STATUS, removed])], [ZLIB_OLD]);
});

test('prunefeed keeps one triplet of a package apart from another', () => {
    const linux = ['Package: zlib', 'Version: 1.3.1', 'Architecture: x64-linux', `Abi: ${ZLIB}`, 'Status: install ok installed', ''].join(
        '\n',
    );
    assert.deepEqual([...installedAbis([STATUS, linux])].toSorted(), [ZLIB, ZLIB_OLD, USD]);
});

test("prunefeed reads the ABI from a version vcpkg pushed, and nothing from another's", () => {
    assert.equal(abiOf(`1.3.1-vcpkg${ZLIB.toUpperCase()}`), ZLIB);
    assert.equal(abiOf('1.3.1'), undefined);
    assert.equal(abiOf('1.3.1-vcpkgabc'), undefined);
});

test('prunefeed deletes a version no set uses, and keeps one a set uses', () => {
    const versions = [version(1, ZLIB_OLD, 30), version(2, ZLIB, 30)];
    assert.deepEqual(
        unused(versions, new Set([ZLIB]), NOW, 14).map(({ id }) => id),
        [1],
    );
});

test('prunefeed keeps an unused version inside the grace period', () => {
    const versions = [version(1, ZLIB_OLD, 13), version(2, USD, 15)];
    assert.deepEqual(
        unused(versions, new Set([ZLIB]), NOW, 14).map(({ id }) => id),
        [2],
    );
});

test('prunefeed takes the age from the later of creation and update', () => {
    const touched: Version = { ...version(1, ZLIB_OLD, 30), updated_at: new Date(NOW - DAY).toISOString() };
    assert.deepEqual(unused([touched], new Set([ZLIB]), NOW, 14), []);
});

test('prunefeed never deletes a version vcpkg did not push', () => {
    const other: Version = { ...version(1, ZLIB_OLD, 30), name: '1.0.0' };
    assert.deepEqual(unused([other], new Set([ZLIB]), NOW, 14), []);
});

test('prunefeed reads the triplet from the name of a package', () => {
    assert.equal(tripletOf('zlib_arm64-osx'), 'arm64-osx');
    assert.equal(tripletOf('vcpkg-cmake-config_x64-windows-release'), 'x64-windows-release');
    assert.equal(tripletOf('zlib'), undefined);
});

test('prunefeed keeps every package on a kept triplet, and on no other', () => {
    const keep = new Set(['arm64-osx']);
    assert.ok(isKept('zlib_arm64-osx', keep));
    assert.ok(!isKept('zlib_arm64-osx-release', keep));
    assert.ok(!isKept('zlib_arm64-linux', keep));
    assert.ok(!isKept('zlib', keep));
    assert.ok(!isKept('zlib_arm64-osx', new Set()));
});

test('prunefeed reads only a whole version from the listing', () => {
    assert.ok(isVersion(version(1, ZLIB, 1)));
    assert.ok(!isVersion({ id: 1, name: 'x', created_at: 'y' }));
    assert.ok(!isVersion(null));
});
