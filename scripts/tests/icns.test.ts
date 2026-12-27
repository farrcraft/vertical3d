/**
 * Tests for scripts/icns.ts, which writes a macOS icon from an .ico.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';
import process from 'node:process';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { icns, largestImage } from '../icns.ts';

const SCRIPT = fileURLToPath(new URL('../icns.ts', import.meta.url));

/** Bytes that begin as a PNG does, and end in the given text. */
function png(text: string): Buffer {
    return Buffer.concat([Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), Buffer.from(text)]);
}

/** An .ico of the given images, each with its size in pixels. */
function ico(images: ReadonlyArray<{ size: number; image: Buffer }>): Buffer {
    const header = Buffer.alloc(6 + images.length * 16);
    header.writeUInt16LE(1, 2);
    header.writeUInt16LE(images.length, 4);
    let offset = header.length;
    for (const [index, { size, image }] of images.entries()) {
        const entry = 6 + index * 16;
        header.writeUInt8(size % 256, entry);
        header.writeUInt8(size % 256, entry + 1);
        header.writeUInt32LE(image.length, entry + 8);
        header.writeUInt32LE(offset, entry + 12);
        offset += image.length;
    }
    return Buffer.concat([header, ...images.map(({ image }) => image)]);
}

test('icns takes the 256-pixel PNG of an .ico, wherever it is in the file', () => {
    const file = ico([
        { size: 16, image: png('small') },
        { size: 256, image: png('large') },
        { size: 32, image: png('middle') },
    ]);
    assert.deepEqual(largestImage(file), png('large'));
});

test('icns finds no image in a file that is not an .ico, or that holds no 256-pixel PNG', () => {
    assert.equal(largestImage(Buffer.from('')), null);
    assert.equal(largestImage(png('a picture')), null);
    assert.equal(largestImage(ico([{ size: 48, image: png('small') }])), null);
    assert.equal(largestImage(ico([{ size: 256, image: Buffer.from('a bitmap') }])), null);
    assert.equal(largestImage(ico([{ size: 256, image: png('large') }]).subarray(0, 10)), null);
});

test('icns writes the image under both types of its size, with the lengths of each', () => {
    const image = png('large');
    const file = icns(image);
    assert.equal(file.toString('latin1', 0, 4), 'icns');
    assert.equal(file.readUInt32BE(4), file.length);
    let offset = 8;
    for (const type of ['ic08', 'ic13']) {
        assert.equal(file.toString('latin1', offset, offset + 4), type);
        const length = file.readUInt32BE(offset + 4);
        assert.deepEqual(file.subarray(offset + 8, offset + length), image);
        offset += length;
    }
    assert.equal(offset, file.length);
});

test('icns run on files writes the icon, and exits with status 2 for an .ico it cannot use', () => {
    const directory = mkdtempSync(path.join(tmpdir(), 'v3d-icns-'));
    try {
        const from = path.join(directory, 'app.ico');
        const to = path.join(directory, 'app.icns');
        const run = (...args: string[]) => spawnSync(process.execPath, [SCRIPT, ...args], { encoding: 'utf8' });

        writeFileSync(from, ico([{ size: 256, image: png('large') }]));
        assert.equal(run(from, to).status, 0);
        assert.deepEqual(readFileSync(to), icns(png('large')));

        writeFileSync(from, 'nothing');
        const refused = run(from, to);
        assert.equal(refused.status, 2);
        assert.match(refused.stderr, /holds a 256-pixel PNG/);
        assert.equal(run(from).status, 2);
    } finally {
        rmSync(directory, { recursive: true, force: true });
    }
});
