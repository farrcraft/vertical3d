/**
 * Tests for scripts/portable/changed.ts, which lists the C++ files a change touches.
 */

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import * as path from 'node:path';
import process from 'node:process';
import { test } from 'node:test';

import type { Added } from '../../lib/diff.ts';
import { ROOT } from '../../lib/tree.ts';
import { sources } from '../../portable/changed.ts';

/** Starts the script from the root with the given arguments. */
function start(...args: string[]) {
    return spawnSync(process.execPath, [path.join(ROOT, 'scripts/portable/changed.ts'), ...args], { cwd: ROOT, encoding: 'utf8' });
}

test('changed lists the C++ files of a change, and no third-party or generated one', () => {
    const files = ['moya/B.cpp', 'api/a/A.h', 'api/a/A.cxx', 'docs/A.md', 'scripts/a.ts', 'vendor/a/A.h', 'ports/a/A.cpp', 'out/A.cxx'];
    const added = new Map(files.map((file): [string, Added] => [file, null]));
    assert.deepEqual(sources({ added, newFiles: new Set() }), ['api/a/A.cxx', 'api/a/A.h', 'moya/B.cpp']);
});

test('changed stops with exit 2 and lists nothing for a base that is not a commit, or two bases', () => {
    const unknown = start('no-such-ref');
    assert.equal(unknown.status, 2);
    assert.equal(unknown.stdout, '');
    assert.match(unknown.stderr, /no-such-ref: not a commit/);
    assert.equal(start('HEAD', 'HEAD').status, 2);
});
