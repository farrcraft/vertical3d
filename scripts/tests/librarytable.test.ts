/**
 * Tests for scripts/librarytable.ts, the check that the table of libraries in docs/api/README.md
 * matches the manifest.
 *
 * Each test gives the check a small manifest and a small table. Run them with
 * node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { formatFinding } from '../lib/cli.ts';
import { dependencyProblems, dependencyRows, manifestLibraries, problems, tableRows } from '../librarytable.ts';

const MANIFEST = [
    '# Every api library',
    'set(V3D_API_LIBRARIES',
    '\tasset asset_media log)',
    '',
    'set(V3D_API_asset_PATH "asset")',
    '# under api/asset but a library of its own',
    'set(V3D_API_asset_media_PATH "asset/media")',
    'set(V3D_API_asset_REQUIRES log)',
    'set(V3D_API_asset_PACKAGES)',
    'set(V3D_API_asset_media_REQUIRES log asset)',
    'set(V3D_API_asset_media_PACKAGES PNG glm)',
    'set(V3D_API_log_PATH "log")',
    'set(V3D_API_log_REQUIRES)',
    'set(V3D_API_log_PACKAGES spdlog)',
].join('\n');

/** A README whose library table has the given rows, between other sections. */
function readme(rows: string[]): string {
    return [
        '# The api',
        '',
        '| Not | This table |',
        '| [`log`](../../api/log/) | before the heading |',
        '',
        '## The libraries',
        '',
        '| Library | What it is for |',
        '|---|---|',
        ...rows,
        '',
        '## How they depend on each other',
        '',
        '| [`log`](../../api/log/) | after the next heading |',
    ].join('\n');
}

/** A README whose dependency table has the given rows, between other sections. */
function dependencies(rows: string[]): string {
    return [
        '## The libraries',
        '',
        '| `log` | none | before the heading |',
        '',
        '## How they depend on each other',
        '',
        '| Library | Api libraries it links | Third-party packages |',
        '|---|---|---|',
        ...rows,
        '',
        '## Where to read next',
        '',
        '| `log` | none | after the next heading |',
    ].join('\n');
}

const LOG_LINKS = '| `log` | none | spdlog |';
const ASSET_LINKS = '| `asset` | log | (Boost only) |';
const MEDIA_LINKS = '| `asset_media` | log, asset | libpng, **glm** |';

/** The problems with a dependency table of the given rows, as the lines the gate prints. */
function checkDependencies(rows: string[], manifest = MANIFEST): string[] {
    return dependencyProblems(manifestLibraries(manifest), dependencyRows(dependencies(rows))).map(formatFinding);
}

const ASSET = '| [`asset`](../../api/asset/) | Files. |';
const MEDIA = '| [`asset_media`](../../api/asset/media/) | Pictures. |';
const LOG = '| [`log`](../../api/log/) | The log. |';

/** The problems with a table of the given rows, as the lines the gate prints. */
function check(rows: string[]): string[] {
    return problems(manifestLibraries(MANIFEST), tableRows(readme(rows))).map(formatFinding);
}

test('librarytable reads the libraries over several lines, each with its directory', () => {
    assert.deepEqual(manifestLibraries(MANIFEST), [
        { name: 'asset', directory: 'asset', requires: ['log'], packages: [] },
        { name: 'asset_media', directory: 'asset/media', requires: ['log', 'asset'], packages: ['PNG', 'glm'] },
        { name: 'log', directory: 'log', requires: [], packages: ['spdlog'] },
    ]);
});

test('librarytable reads only the rows under its heading', () => {
    assert.deepEqual(
        tableRows(readme([ASSET, LOG])).map((row) => row.name),
        ['asset', 'log'],
    );
});

test('librarytable reads the second cell of a row as its text', () => {
    assert.deepEqual(
        tableRows(readme([MEDIA])).map((row) => row.text),
        ['Pictures.'],
    );
});

test('librarytable accepts a row for each library in the manifest order', () => {
    assert.deepEqual(check([ASSET, MEDIA, LOG]), []);
});

test('librarytable reports a library with no row, and a row for no library', () => {
    const found = check([ASSET, MEDIA, '| [`audio`](../../api/audio/) | Sound. |']);
    assert.equal(found.length, 2);
    assert.match(found[0] ?? '', /audio is not a library/);
    assert.match(found[1] ?? '', /log has no row/);
});

test('librarytable reports a second row for one library', () => {
    const found = check([ASSET, MEDIA, LOG, LOG]);
    assert.equal(found.length, 1);
    assert.match(found[0] ?? '', /log has a row already/);
});

test('librarytable reports a row that links another directory', () => {
    const found = check([ASSET, '| [`asset_media`](../../api/media/) | Pictures. |', LOG]);
    assert.equal(found.length, 1);
    assert.match(found[0] ?? '', /asset_media links \.\.\/\.\.\/api\/media\/, and its directory is \.\.\/\.\.\/api\/asset\/media\//);
});

test('librarytable reports rows out of the manifest order', () => {
    const found = check([MEDIA, ASSET, LOG]);
    assert.equal(found.length, 2);
    assert.match(found[0] ?? '', /asset_media is out of order, and the manifest has asset here/);
});

test('librarytable reports a manifest that names no libraries', () => {
    assert.deepEqual(problems(manifestLibraries('set(V3D_API_log_PATH "log")'), []).map(formatFinding), [
        'cmake/v3dApiLibraries.cmake: no-libraries: names no libraries in V3D_API_LIBRARIES',
    ]);
});

test('librarytable reads only the rows under the dependency heading, with none and bold dropped', () => {
    assert.deepEqual(dependencyRows(dependencies([LOG_LINKS, MEDIA_LINKS])), [
        { name: 'log', requires: [], packages: ['spdlog'], line: 9 },
        { name: 'asset_media', requires: ['log', 'asset'], packages: ['libpng', 'glm'], line: 10 },
    ]);
});

test('librarytable accepts a dependency row for each library below what it links, its names in any order', () => {
    assert.deepEqual(checkDependencies([LOG_LINKS, ASSET_LINKS, '| `asset_media` | asset, log | glm, libpng |']), []);
});

test('librarytable reports a dependency row that misses a library the manifest links, and a row for no library', () => {
    assert.deepEqual(checkDependencies([LOG_LINKS, ASSET_LINKS, '| `asset_media` | log | libpng, glm |', '| `extra` | none | glm |']), [
        'docs/api/README.md:11: wrong-links: asset_media links log, asset in the manifest, and the row says log',
        'docs/api/README.md:12: unknown-dependency-row: extra is not a library cmake/v3dApiLibraries.cmake names',
    ]);
});

test('librarytable reports a dependency row whose packages differ from the manifest', () => {
    assert.deepEqual(checkDependencies([LOG_LINKS, '| `asset` | log | glm |', '| `asset_media` | log, asset | glm |']), [
        'docs/api/README.md:10: wrong-packages: asset names (Boost only) in the manifest, and the row says glm',
        'docs/api/README.md:11: wrong-packages: asset_media names libpng, glm in the manifest, and the row says glm',
    ]);
});

test('librarytable reports a dependency row above a library it links', () => {
    assert.deepEqual(checkDependencies([LOG_LINKS, MEDIA_LINKS, ASSET_LINKS]), [
        'docs/api/README.md:10: linked-below: asset_media links asset, whose row is not above it',
    ]);
});

test('librarytable reports a library with no dependency row, and one with two', () => {
    assert.deepEqual(checkDependencies([LOG_LINKS, ASSET_LINKS, LOG_LINKS]), [
        'docs/api/README.md:11: second-dependency-row: log has a row already',
        'docs/api/README.md: missing-dependency-row: asset_media has no row in the dependency table',
    ]);
});

test('librarytable reports a package it has no name for', () => {
    const manifest = MANIFEST.replace('PACKAGES PNG glm', 'PACKAGES PNG zlib');
    assert.deepEqual(checkDependencies([LOG_LINKS, ASSET_LINKS, '| `asset_media` | log, asset | libpng, zlib |'], manifest), [
        'scripts/librarytable.ts: unnamed-package: PACKAGE_NAMES has no name for zlib, which asset_media names',
    ]);
});
