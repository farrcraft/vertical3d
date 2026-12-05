/**
 * Tests for the runner of the gates a commit runs.
 */

import assert from 'node:assert/strict';
import { readdirSync } from 'node:fs';
import { join } from 'node:path';
import { test } from 'node:test';

import { COMMIT_GATES, NOT_COMMIT_GATES, describe, skipped } from '../precommit.ts';
import { ROOT } from '../lib/tree.ts';

test('every file in scripts/ is either run by a commit or listed as not run', () => {
    const scripts = readdirSync(join(ROOT, 'scripts')).filter((name) => name.endsWith('.ts'));
    for (const script of scripts) {
        assert.ok(COMMIT_GATES.includes(script) !== NOT_COMMIT_GATES.includes(script), script);
    }
    for (const gate of [...COMMIT_GATES, ...NOT_COMMIT_GATES]) {
        assert.ok(scripts.includes(gate), gate);
    }
});

test('a gate that passes quietly prints one line', () => {
    assert.equal(describe({ gate: 'prose.ts', code: 0, output: '', seconds: 3.94 }), 'prose.ts: passed in 3.9 s\n');
});

test('a gate that fails prints its line and then what it wrote, ending in a newline', () => {
    assert.equal(
        describe({ gate: 'prose.ts', code: 1, output: 'a.md:1: long-line', seconds: 1 }),
        'prose.ts: failed, exit 1 in 1.0 s\na.md:1: long-line\n',
    );
});

test('SKIP names gates without .ts, separated by commas', () => {
    assert.deepEqual(
        [...skipped('prose, linkrule')].filter((g) => COMMIT_GATES.includes(g)),
        ['prose.ts', 'linkrule.ts'],
    );
    assert.deepEqual(
        [...skipped(undefined)].filter((g) => COMMIT_GATES.includes(g)),
        [],
    );
    assert.deepEqual(
        [...skipped('cpplint')].filter((g) => COMMIT_GATES.includes(g)),
        [],
    );
});
