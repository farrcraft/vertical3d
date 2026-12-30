/**
 * Tests for scripts/watchagent.ts, which waits until an agent falls silent.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import process from 'node:process';
import { test } from 'node:test';

import { ROOT } from '../lib/tree.ts';
import { type Clock, silence, transcript } from '../watchagent.ts';

const MINUTE = 60 * 1000;
const START = Date.UTC(2026, 0, 1);

/** A projects directory with one agent's transcript in it, last written at START. */
function scratch(agent: string): { projects: string; file: string } {
    const projects = fs.mkdtempSync(path.join(os.tmpdir(), 'v3d-watch-'));
    const directory = path.join(projects, 'project', 'session', 'subagents');
    fs.mkdirSync(directory, { recursive: true });
    fs.writeFileSync(path.join(projects, 'project', 'other.jsonl'), '');
    const file = path.join(directory, `agent-${agent}.jsonl`);
    fs.writeFileSync(file, '');
    fs.utimesSync(file, START / 1000, START / 1000);
    return { projects, file };
}

/** A clock that a sleep moves on, and that calls back with the minutes gone since it began. */
function clock(began: number, each: (minutes: number) => void = () => {}): Clock {
    let time = began;
    return {
        now: () => time,
        sleep: (ms) => {
            time += ms;
            each((time - began) / MINUTE);
        },
    };
}

test('watchagent finds an agent among the sessions, and none for another id', () => {
    const { projects, file } = scratch('a1');
    assert.equal(transcript(projects, 'a1'), file);
    assert.equal(transcript(projects, 'a2'), null);
    assert.equal(transcript(path.join(projects, 'missing'), 'a1'), null);
});

test('watchagent ends once the agent has written nothing for the time', () => {
    const { projects } = scratch('a1');
    const time = clock(START);
    assert.equal(silence(projects, 'a1', 15 * MINUTE, time), START);
    assert.equal(time.now() - START, 15 * MINUTE);
});

test('watchagent goes on while the agent writes', () => {
    const { projects, file } = scratch('a1');
    const time = clock(START, (minutes) => {
        if (minutes === 10 || minutes === 20) {
            const now = (START + minutes * MINUTE) / 1000;
            fs.utimesSync(file, now, now);
        }
    });
    assert.equal(silence(projects, 'a1', 15 * MINUTE, time), START + 20 * MINUTE);
    assert.equal(time.now() - START, 35 * MINUTE);
});

test('watchagent gives an agent that is already silent the whole time again', () => {
    const { projects } = scratch('a1');
    const began = START + 60 * MINUTE;
    const time = clock(began);
    silence(projects, 'a1', 15 * MINUTE, time);
    assert.equal(time.now() - began, 15 * MINUTE);
});

test('watchagent says so when the agent never has a transcript', () => {
    const { projects } = scratch('a1');
    assert.throws(() => silence(projects, 'a2', 15 * MINUTE, clock(START)), /agent a2 has no transcript/);
});

test('watchagent refuses a missing id, a path for an id, and a time that is not a positive number', () => {
    for (const args of [[], ['../a1'], ['a1', 'a2'], ['a1', '--minutes', '0'], ['a1', '--minutes', 'soon']]) {
        const run = spawnSync(process.execPath, [path.join(ROOT, 'scripts', 'watchagent.ts'), ...args], { encoding: 'utf8' });
        assert.equal(run.status, 2, args.join(' '));
        assert.match(run.stderr, /^usage: /);
    }
});
