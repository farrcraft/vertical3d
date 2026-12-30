/**
 * Tests for scripts/lib/markdown.ts, which reads the links and headings of a Markdown file.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { anchors, destination, links, slug, undefinedReferences } from '../../lib/markdown.ts';

/** The targets of a text's links, in order. */
function targets(text: string): string[] {
    return links(text).map((link) => link.target);
}

test('markdown reads links, images and an image inside a link, with their lines and offsets', () => {
    const text = 'See [a](a.md) and\n![b](b.png), then [![c](c.png)](c.md).\n';
    const found = links(text);
    assert.deepEqual(
        found.map(({ target, line }) => [target, line]),
        [
            ['a.md', 1],
            ['b.png', 2],
            ['c.png', 2],
            ['c.md', 2],
        ],
    );
    for (const { target, start } of found) {
        assert.equal(text.slice(start, start + target.length), target);
    }
});

test('markdown reads a target with a title, in angle brackets, with parentheses or on the next line', () => {
    const text = '[a](a.md "A") [b](<b c.md>) [c](c_(d).md) [e\nf](\ne.md)';
    assert.deepEqual(targets(text), ['a.md', 'b c.md', 'c_(d).md', 'e.md']);
});

test('markdown reads the target of a reference definition, and no footnote', () => {
    assert.deepEqual(targets('[a][x] and [^1]\n\n[x]: a.md#top "A"\n[y]: <b.md>\r\n[^1]: note.md\n'), ['a.md#top', 'b.md']);
});

test('markdown leaves out links in fenced blocks', () => {
    assert.deepEqual(targets('```md\n[a](a.md)\n```\n[b](b.md)\n~~~\n[c](c.md)\n```\n[d](d.md)\n~~~\n[e](e.md)'), ['b.md', 'e.md']);
    assert.deepEqual(targets('````\n```\n[a](a.md)\n```\n````\n[b](b.md)'), ['b.md']);
    assert.deepEqual(targets('- ```\n  [a](a.md)\n  ```\n- [b](b.md)'), ['b.md']);
});

test('markdown leaves out links in code spans, on one line or over two', () => {
    assert.deepEqual(targets('`[a](a.md)` ``[b](b.md) ` `` `x\n[c](c.md)` [d](d.md) `y`'), ['d.md']);
});

test('markdown ends a code span with its block, and starts none at an escaped backtick', () => {
    assert.deepEqual(targets('- a ` tick [a](a.md)\n- [b](b.md) and ` one'), ['a.md', 'b.md']);
    assert.deepEqual(targets('a ` tick\n\n[a](a.md) ` one'), ['a.md']);
    assert.deepEqual(targets('\\` [a](a.md) `'), ['a.md']);
});

test('markdown leaves out an HTML comment and an escaped bracket', () => {
    assert.deepEqual(targets('<!-- [a](a.md)\n[b](b.md) -->\n[c\\](c.md) [d](d.md)'), ['d.md']);
});

test('markdown finds a reference whose label nothing defines', () => {
    const text = '[a][One  two] [`b`][]\n[c][gone] and `d[i][j]`\n\n[one TWO]: a.md\n[`b`]: b.md\n';
    assert.deepEqual(undefinedReferences(text), [{ label: 'gone', line: 2 }]);
});

test('markdown makes the anchor of a heading as GitHub does', () => {
    assert.equal(slug('The "tick" & the step'), 'the-tick--the-step');
    assert.equal(slug('`Engine::quit()` and `run<T>`'), 'enginequit-and-runt');
    assert.equal(slug('The [`Grid`](Grid.md) of *all* and _some_ snake_case'), 'the-grid-of-all-and-some-snake_case');
    assert.equal(slug('4. Größe — v1.2'), '4-größe--v12');
    assert.equal(slug('A <b>bold</b> word &amp; `run<T>`'), 'a-bold-word--runt');
});

test('markdown numbers the anchors of repeated headings', () => {
    assert.deepEqual([...anchors('# A\n## B\n### B ##\n## B\n## B-1\n')], ['a', 'b', 'b-1', 'b-2', 'b-1-1']);
});

test('markdown reads no heading in a fenced block, and reads the id of an HTML element', () => {
    assert.deepEqual([...anchors('# A\n```sh\n# comment\n```\n#hash\n<a id="here"></a>\n')], ['a', 'here']);
});

test('markdown resolves a target against its document', () => {
    assert.deepEqual(destination('docs/api/Grid.md', '../a%20b.md#Top'), { file: 'docs/a b.md', anchor: 'Top' });
    assert.deepEqual(destination('docs/api/Grid.md', '#top'), { file: 'docs/api/Grid.md', anchor: 'top' });
    assert.deepEqual(destination('README.md', 'docs/'), { file: 'docs', anchor: '' });
    assert.deepEqual(destination('docs/README.md', '..'), { file: '.', anchor: '' });
    assert.deepEqual(destination('README.md', '50%.md'), { file: '50%.md', anchor: '' });
    for (const target of ['https://example.com/a.md#b', 'mailto:a@b.c', '//example.com']) {
        assert.equal(destination('README.md', target), null);
    }
});
