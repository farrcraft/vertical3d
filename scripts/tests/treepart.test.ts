/**
 * Tests for scripts/treepart.ts, which builds and tests one part of the tree, and for the parts
 * that ctest.yml runs.
 */

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import * as path from 'node:path';
import { test } from 'node:test';

import { ROOT } from '../lib/tree.ts';
import { partTargets, SPLIT, suiteArguments, suiteNames, wholeTargets } from '../treepart.ts';

const WHOLE = ['api/all', 'moya/all', 'demos/all', 'vertical3d/all', 'imagetool/all'];

test('the whole targets are the inputs of all, with forward slashes', () => {
    const ninja = [
        'build vertical3d\\all: phony vertical3d\\vertical3d.exe',
        'build all: phony api\\all moya\\all demos\\all vertical3d\\all imagetool\\all',
        'default all',
    ];
    assert.deepEqual(wholeTargets(ninja.join('\n')), WHOLE);
    assert.deepEqual(wholeTargets(ninja.join('\r\n')), WHOLE);
});

test('a list of targets continued on a second line is read whole', () => {
    assert.deepEqual(wholeTargets('build all: phony api/all $\n    vertical3d/all\n'), ['api/all', 'vertical3d/all']);
});

test('a build.ninja with no target all is refused', () => {
    assert.throws(() => wholeTargets('build api/all: phony\n'), /no target all/);
});

test('the split parts hold each target of a whole build once', () => {
    // a target outside every directory goes to the rest
    const whole = [...WHOLE, 'tools/all', 'notices'];
    assert.deepEqual(SPLIT.flatMap((part) => partTargets(part, whole)).toSorted(), whole.toSorted());
    assert.deepEqual(partTargets('editor', whole), ['vertical3d/all']);
    assert.deepEqual(partTargets('whole', whole), whole);
});

test('a tree without the editor has no parts', () => {
    assert.throws(() => partTargets('rest', ['api/all']), /no target vertical3d\/all/);
});

test('the editor runs the suites that the rest leaves out', () => {
    assert.deepEqual(suiteArguments('editor', 'suites.txt'), ['--tests-from-file', 'suites.txt']);
    assert.deepEqual(suiteArguments('rest', 'suites.txt'), ['--exclude-from-file', 'suites.txt']);
    assert.deepEqual(suiteArguments('whole', 'suites.txt'), []);
});

test('the suites are the names ctest lists', () => {
    assert.deepEqual(suiteNames('{"kind":"ctestInfo","tests":[{"name":"vertical3d"},{"name":"vertical3d_device"}]}'), [
        'vertical3d',
        'vertical3d_device',
    ]);
    assert.throws(() => suiteNames('{"kind":"ctestInfo"}'), /listed no suites/);
    assert.throws(() => suiteNames('{"tests":[{}]}'), /no name/);
});

/** The value of each key of each entry in the matrix of ctest.yml's job test. */
function matrix(workflow: string): Map<string, string>[] {
    const block = /^        include:\n((?: {10,}.*\n)+)/m.exec(workflow)?.[1] ?? '';
    return block
        .split(/^ {10}- /m)
        .slice(1)
        .map((entry) => new Map([...entry.matchAll(/^\s*(\w+): (.+)$/gm)].map((found) => [found[1] ?? '', found[2] ?? ''])));
}

test('ctest.yml runs every part of the tree once for each build type', () => {
    const jobs = matrix(readFileSync(path.join(ROOT, '.github/workflows/ctest.yml'), 'utf8').replaceAll('\r\n', '\n'));
    for (const preset of ['ci', 'ci-release']) {
        const trees = jobs
            .filter((job) => job.get('preset') === preset)
            .flatMap((job) => job.get('tree') ?? [])
            .toSorted();
        assert.ok(trees.join() === 'whole' || trees.join() === SPLIT.toSorted().join(), `${preset} runs ${trees.join(' and ')}`);
    }
});
