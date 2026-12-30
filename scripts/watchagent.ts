/**
 * Wait until an agent falls silent, then say so and end.
 *
 * An orchestrator session acts only when something notifies it, and an agent that waits for
 * something that never comes notifies nobody. The orchestrator runs this script in the
 * background beside each agent it starts. The script's end is the notification.
 *
 *     node scripts/watchagent.ts <agent id>
 *     node scripts/watchagent.ts <agent id> --minutes 45
 *
 * Claude Code writes what an agent does to a transcript,
 * ~/.claude/projects/<project>/<session>/subagents/agent-<agent id>.jsonl. An agent is silent when
 * its transcript has not been written for 15 minutes, or for as many as --minutes gives. The time
 * counts from the start of the watch at the earliest, so a new watch on an agent that is already
 * silent gives it the whole time again. CLAUDE_CONFIG_DIR, where it is set, replaces ~/.claude.
 *
 * One command of an agent runs for 10 minutes at most, so a working agent writes more often than
 * that. An agent waiting for its own background command is silent too, and so is one that has
 * finished. The script cannot tell these apart, so it says when the agent last did something, and
 * the orchestrator looks.
 *
 * The exit status is 0 when the agent falls silent, and 2 when the script is used wrongly or the
 * agent has no transcript by then.
 *
 * Node runs this file directly, with its types stripped. It uses only Node's built-in modules and
 * the gates' modules in scripts/lib.
 */

import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import process from 'node:process';

import { options, runGate, UsageError } from './lib/cli.ts';
import { GateError } from './lib/git.ts';

const USAGE = 'usage: node scripts/watchagent.ts <agent id> [--minutes <count>]';

/** How long an agent may be silent, in minutes, when --minutes is not given. */
const MINUTES = 15;

const MINUTE_MS = 60 * 1000;

/** How often the transcript is looked at. */
const POLL_MS = 30 * 1000;

/** The time and the waiting, so a test can supply them. */
export interface Clock {
    now(): number;
    sleep(ms: number): void;
}

const CLOCK: Clock = {
    now: () => Date.now(),
    sleep: (ms) => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms),
};

/** The names in a directory, or none when it cannot be read. */
function names(directory: string): string[] {
    try {
        return fs.readdirSync(directory);
    } catch {
        return [];
    }
}

/** An agent's transcript under Claude Code's projects directory, or null when it has none. */
export function transcript(projects: string, agent: string): string | null {
    for (const project of names(projects)) {
        for (const session of names(path.join(projects, project))) {
            const file = path.join(projects, project, session, 'subagents', `agent-${agent}.jsonl`);
            if (fs.existsSync(file)) {
                return file;
            }
        }
    }
    return null;
}

/** When a file was last written, or null when there is no file. */
function written(file: string | null): number | null {
    try {
        return file === null ? null : fs.statSync(file).mtimeMs;
    } catch {
        return null;
    }
}

/**
 * Waits until an agent has been silent for a time, and returns when it last wrote its transcript.
 * An agent that has no transcript by then throws.
 */
export function silence(projects: string, agent: string, limitMs: number, clock: Clock = CLOCK): number {
    const began = clock.now();
    let file: string | null = null;
    for (;;) {
        file ??= transcript(projects, agent);
        const last = written(file);
        if (clock.now() - Math.max(began, last ?? began) >= limitMs) {
            if (last === null) {
                throw new GateError(`agent ${agent} has no transcript under ${projects}`);
            }
            return last;
        }
        clock.sleep(POLL_MS);
    }
}

function main(): number {
    const { values, positionals } = options(USAGE, { minutes: { type: 'string' } }, true);
    const [agent, ...rest] = positionals;
    const minutes = values.minutes === undefined ? MINUTES : Number(values.minutes);
    if (agent === undefined || !/^[\w-]+$/.test(agent) || rest.length > 0 || !Number.isFinite(minutes) || minutes <= 0) {
        throw new UsageError(USAGE);
    }
    const home = process.env['CLAUDE_CONFIG_DIR'] ?? path.join(os.homedir(), '.claude');
    const last = silence(path.join(home, 'projects'), agent, minutes * MINUTE_MS);
    process.stdout.write(
        `agent ${agent} has written nothing for ${minutes} minutes or more, last at ${new Date(last).toLocaleTimeString()}. ` +
            'It has finished, waits for a background command, or is stuck.\n',
    );
    return 0;
}

runGate(import.meta.url, main);
