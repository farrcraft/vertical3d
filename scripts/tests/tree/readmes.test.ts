/**
 * Tests for scripts/readmes.ts, the check that each component of the tree has a sound README.
 *
 * Each test gives the check a list of files, or one README.
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { formatFinding } from '../../lib/cli.ts';
import { components, firstParagraph, problems } from '../../readmes.ts';

const LIBRARIES = [
    { name: 'grid', directory: 'grid' },
    { name: 'asset_media', directory: 'asset/media' },
];

/** The problems with one README, as the lines the gate prints. */
function check(directory: string, text: string | null, description?: string): string[] {
    return problems(directory, text, description).map(formatFinding);
}

test('readmes finds the root directories, the demos and examples with a CMakeLists, and the libraries', () => {
    const files = [
        'README.md',
        '.github/workflows/ctest.yml',
        'moya/moya.cxx',
        'demos/CMakeLists.txt',
        'demos/pong/CMakeLists.txt',
        'demos/pong/src/Game.cxx',
        'examples/starter/CMakeLists.txt',
        'examples/notes/plan.txt',
    ];
    assert.deepEqual(components(files, LIBRARIES), [
        'api/asset/media',
        'api/grid',
        'demos',
        'demos/pong',
        'examples',
        'examples/starter',
        'moya',
    ]);
});

test('readmes reports a component with no README', () => {
    assert.deepEqual(check('moya', null), ['moya/README.md: missing: moya has no README.md']);
});

test('readmes accepts a README with a heading', () => {
    assert.deepEqual(check('moya', '# moya\n\nThe renderer.\n'), []);
});

test('readmes reports a README whose first line is not a heading', () => {
    assert.deepEqual(check('moya', 'The renderer.\n'), ['moya/README.md:1: no-heading: the first line is not a "# " heading']);
});

test('readmes reads the first paragraph after the heading as one line of text', () => {
    assert.deepEqual(firstParagraph('# grid\n\nTile boards: paths and\n[sight](x.md).\n\nMore.\n'), 'Tile boards: paths and sight.');
});

test('readmes accepts a library README whose first paragraph is its description', () => {
    const text = '# grid\n\nTile boards and\nline of sight.\n\nIts target is `v3dlib_grid`.\n';
    assert.deepEqual(check('api/grid', text, 'Tile boards and line of sight.'), []);
});

test('readmes compares a description with each link read as its text', () => {
    const text = '# curve\n\nCurves. See [Curves.md](../../docs/api/Curves.md).\n';
    assert.deepEqual(check('api/curve', text, 'Curves. See [Curves.md](Curves.md).'), []);
});

test('readmes reports a library README whose first paragraph differs from its description', () => {
    const text = '# grid\n\nTile boards.\n';
    assert.deepEqual(check('api/grid', text, 'Tile boards and line of sight.'), [
        'api/grid/README.md: stale-description: the first paragraph is not the description in docs/api/README.md: ' +
            '"Tile boards and line of sight."',
    ]);
});
