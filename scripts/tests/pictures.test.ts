/**
 * Tests for scripts/pictures.ts, the script that renders the pictures the documents show.
 *
 * The tests check the list of pictures, that a page shows each render beside a link to its scene,
 * and the search path and data paths a scene is given. They render nothing. Run them with
 * node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import * as path from 'node:path';
import { test } from 'node:test';

import { ROOT } from '../lib/tree.ts';
import { type Capture, captureArguments, PICTURES, withData, withShaders } from '../pictures.ts';

test('pictures makes each picture from files in the tree, into docs/', () => {
    for (const picture of PICTURES) {
        assert.ok(picture.image.startsWith('docs/') && picture.image.endsWith('.png'), picture.image);
        const sources = picture.kind === 'render' ? [picture.scene, picture.shaders, picture.data] : [picture.script];
        for (const source of sources) {
            if (source !== undefined) {
                assert.ok(existsSync(path.join(ROOT, source)), source);
            }
        }
    }
});

test('pictures starts an app with its script, then the capture and its frame', () => {
    const picture: Capture = { kind: 'capture', image: 'docs/images/x.png', app: 'demos/x/x', after: 30, script: 'docs/x.ts' };
    assert.deepEqual(captureArguments(picture), [
        '--script',
        path.join(ROOT, 'docs/x.ts'),
        '--capture',
        path.join(ROOT, 'docs/images/x.png'),
        '--capture-after',
        '30',
    ]);
    const { script: _script, ...unscripted } = picture;
    assert.deepEqual(captureArguments(unscripted).slice(0, 1), ['--capture']);
});

test('pictures writes each image to a path of its own', () => {
    const images = PICTURES.map((picture) => picture.image);
    assert.equal(new Set(images).size, images.length);
});

test('pictures puts the shaders first on the search path, before the scene', () => {
    assert.equal(
        withShaders('version 3.03\n', path.join('C:', 'repo', 'shaders')).split('\n')[0],
        `Option "searchpath" "shader" ["${path.join('C:', 'repo', 'shaders').split(path.sep).join('/')}:&"]`,
    );
    assert.ok(withShaders('version 3.03\n', 'shaders').endsWith('version 3.03\n'));
});

test('pictures names each data file by its path, and leaves every other string', () => {
    const directory = path.join('C:', 'repo', 'data');
    const forward = directory.split(path.sep).join('/');
    const scene = 'Light "PxrSphereLight" "lamp" "string iesProfile" ["lamp.ies"]\nAttribute "user" "string note" ["data/lamp.ies"]\n';
    assert.equal(
        withData(scene, directory, ['lamp.ies', 'sky.exr']),
        `Light "PxrSphereLight" "lamp" "string iesProfile" ["${forward}/lamp.ies"]\nAttribute "user" "string note" ["data/lamp.ies"]\n`,
    );
    assert.equal(withData(scene, directory, []), scene);
});

/**
 * The files each page under docs/ links to, from the root and without a fragment. Frozen records
 * are left out.
 */
function pageLinks(): Set<string>[] {
    const pages: Set<string>[] = [];
    const docs = path.join(ROOT, 'docs');
    for (const entry of readdirSync(docs, { recursive: true, encoding: 'utf8' })) {
        const parts = entry.split(path.sep);
        if (!entry.endsWith('.md') || parts.includes('completed')) {
            continue;
        }
        const page = path.posix.join('docs', ...parts);
        const links = new Set<string>();
        for (const match of readFileSync(path.join(docs, entry), 'utf8').matchAll(/\]\((?<target>[^)\s#]+)(?:#[^)]*)?\)/g)) {
            links.add(path.posix.normalize(path.posix.join(path.posix.dirname(page), match.groups?.target ?? '')));
        }
        pages.push(links);
    }
    return pages;
}

test('pictures shows each render on a page that links its scene', () => {
    const pages = pageLinks();
    for (const picture of PICTURES) {
        if (picture.kind === 'render') {
            assert.ok(
                pages.some((links) => links.has(picture.image) && links.has(picture.scene)),
                `no page under docs/ shows ${picture.image} and links ${picture.scene}`,
            );
        }
    }
});
