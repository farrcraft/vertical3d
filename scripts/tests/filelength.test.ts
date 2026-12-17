/**
 * Tests for scripts/filelength.ts, the check that no C++ or TypeScript file is too long.
 *
 * Run them with node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { LIMIT, check, checked, lineCount } from '../filelength.ts';

test('filelength checks C++ and TypeScript, tests included, but not vendored files', () => {
    assert.equal(checked('vertical3d/src/Controller.cxx'), true);
    assert.equal(checked('api/ui/Immediate.h'), true);
    assert.equal(checked('api/ui/paint/ComponentRenderer.cpp'), true);
    assert.equal(checked('api/render/tests/device/lighting/LitSceneTest.cpp'), true);
    assert.equal(checked('vertical3d/tests/store/SceneTest.cxx'), true);
    assert.equal(checked('vendor/x/src/noise.cpp'), false);
    assert.equal(checked('scripts/filelength.ts'), true);
    assert.equal(checked('scripts/failsfirst/build.ts'), true);
    assert.equal(checked('scripts/tests/prose.test.ts'), true);
    assert.equal(checked('api/asset/tests/data/gltf_writer.ts'), true);
    assert.equal(checked('vendor/x/tests/noise.cpp'), false);
    assert.equal(checked('scripts/build.cmd'), false);
    assert.equal(checked('docs/README.md'), false);
});

test('filelength counts a line without a final line break, and not an empty one after one', () => {
    assert.equal(lineCount(''), 0);
    assert.equal(lineCount('one'), 1);
    assert.equal(lineCount('one\n'), 1);
    assert.equal(lineCount('one\ntwo'), 2);
    assert.equal(lineCount('one\n\n'), 2);
});

test('filelength allows a file of exactly the limit', () => {
    const text = 'x\n'.repeat(LIMIT);
    assert.equal(lineCount(text) > LIMIT, false);
    assert.equal(lineCount(text + 'x\n') > LIMIT, true);
});

test('filelength allows a file of the limit, and reports one over it', () => {
    assert.deepEqual(check(new Map([['api/a.cpp', 3]]), 3, new Map()), []);
    const findings = check(new Map([['api/a.cpp', 4]]), 3, new Map());
    assert.deepEqual(
        findings.map((f) => [f.path, f.rule, f.message]),
        [['api/a.cpp', 'too-long', '4 lines, over the limit of 3']],
    );
});

test('filelength allows a listed file over the limit', () => {
    assert.deepEqual(check(new Map([['api/tests/aTest.cpp', 9]]), 3, new Map([['api/tests/aTest.cpp', 'by what it checks']])), []);
});

test('filelength reports a listed file within the limit, or gone, as stale', () => {
    const findings = check(
        new Map([['api/tests/aTest.cpp', 3]]),
        3,
        new Map([
            ['api/tests/aTest.cpp', 'by what it checks'],
            ['api/tests/goneTest.cpp', 'by what it checks'],
        ]),
    );
    assert.deepEqual(
        findings.map((f) => [f.path, f.rule]),
        [
            ['api/tests/aTest.cpp', 'stale-listing'],
            ['api/tests/goneTest.cpp', 'stale-listing'],
        ],
    );
});
