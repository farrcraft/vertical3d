/**
 * Tests for scripts/links.ts, the check that each relative link names a file and a heading.
 *
 * Each test gives the check one document of a small tree. Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { formatFinding } from '../../lib/cli.ts';
import { anchors } from '../../lib/markdown.ts';
import { directories, documents, problems } from '../../links.ts';

const FILES: Readonly<Record<string, string>> = {
    'README.md': '# Root\n',
    'docs/api/README.md': '# The api\n\n## Libraries\n',
    'docs/api/Grid.md': '# Grid\n\n## Paths\n\n## Paths\n',
    'docs/images/grid.png': '',
    'docs/plans/completed/Old.md': '# Old\n\n## Outcome\n',
    'api/grid/Grid.h': '',
};

/** The problems with docs/Page.md, when it holds the text, as the lines the gate prints. */
function check(text: string): string[] {
    const files = new Map(Object.entries({ ...FILES, 'docs/Page.md': text }));
    const parents = directories(files.keys());
    return problems('docs/Page.md', text, {
        kind: (file) => (files.has(file) ? 'file' : parents.has(file) ? 'directory' : null),
        anchors: (file) => anchors(files.get(file) ?? ''),
    }).map(formatFinding);
}

test('links reads every Markdown file but those under completed/', () => {
    const files = ['docs/plans/completed/Old.md', 'docs/Page.md', 'README.md', 'README.md', 'api/grid/Grid.h'];
    assert.deepEqual(documents(files), ['README.md', 'docs/Page.md']);
});

test('links accepts files, directories, images, headings and web addresses', () => {
    const text = [
        '# Page',
        '[a](api/Grid.md) [b](api/) [c](../api/grid/Grid.h#L10) [d](..) ![e](images/grid.png)',
        '[f](#page) [g](api/Grid.md#paths) [h](api/#libraries) [i](https://example.com/gone#x)',
        '[j](plans/completed/Old.md#outcome) [k][ref]',
        '',
        '[ref]: api/README.md#libraries',
    ].join('\n');
    assert.deepEqual(check(text), []);
});

test('links reports a file that does not exist, with the line of the link', () => {
    assert.deepEqual(check('# Page\n\nSee [a](api/Gone.md#top).\n'), [
        'docs/Page.md:3: no-file: api/Gone.md#top names no file of the tree',
    ]);
});

test('links reports a path in another case, and one outside the repository', () => {
    assert.deepEqual(check('[a](api/grid.md) [b](../../README.md)'), [
        'docs/Page.md:1: no-file: api/grid.md names no file of the tree',
        'docs/Page.md:1: no-file: ../../README.md names no file of the tree',
    ]);
});

test('links reports a heading the document itself does not have', () => {
    assert.deepEqual(check('# Page\n[a](#pages)'), ['docs/Page.md:2: no-heading: #pages names no heading of docs/Page.md']);
});

test('links reports a heading another file does not have', () => {
    assert.deepEqual(check('[a](api/Grid.md#sight)\n[b](api/#sight)\n[c](plans/completed/Old.md#gone)\n[d](images/#x)'), [
        'docs/Page.md:1: no-heading: api/Grid.md#sight names no heading of docs/api/Grid.md',
        'docs/Page.md:2: no-heading: api/#sight names no heading of docs/api/README.md',
        'docs/Page.md:3: no-heading: plans/completed/Old.md#gone names no heading of docs/plans/completed/Old.md',
        'docs/Page.md:4: no-heading: images/#x names no heading of docs/images/README.md',
    ]);
});

test('links numbers a repeated heading, and reports a number past the last', () => {
    assert.deepEqual(check('[a](api/Grid.md#paths-1) [b](api/Grid.md#paths-2)'), [
        'docs/Page.md:1: no-heading: api/Grid.md#paths-2 names no heading of docs/api/Grid.md',
    ]);
});

test('links leaves out a link in a code block or a code span', () => {
    assert.deepEqual(check('```\n[a](Gone.md)\n```\n`[b](Gone.md)`\n'), []);
});

test('links reports the definition of a reference that names nothing, and a label nothing defines', () => {
    assert.deepEqual(check('[a][ref] [b][none]\n\n[ref]: Gone.md\n'), [
        'docs/Page.md:1: no-reference: no line defines [none]',
        'docs/Page.md:3: no-file: Gone.md names no file of the tree',
    ]);
});

test('links reports an image that does not exist', () => {
    assert.deepEqual(check('![a](images/gone.png)'), ['docs/Page.md:1: no-file: images/gone.png names no file of the tree']);
});
