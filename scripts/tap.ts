/**
 * Push a formula to a Homebrew tap, as the release workflow does once a release is published.
 *
 * The tap is cloned afresh, the formula is written to Formula/ in it, and a commit that holds that
 * file alone is pushed to its main branch. Other projects push to the same tap, so a push that
 * fails is tried again on a new clone, twice.
 *
 * Nothing is pushed when the tap holds the same formula already, or one that installs a later
 * version. A fix to an earlier release can be published after a later one, and would otherwise
 * take every user back to it.
 *
 * Usage: node scripts/tap.ts <formula> <repository>
 *
 * The repository is anything git clones from. git takes its credentials from the environment, such
 * as the key GIT_SSH_COMMAND names.
 *
 * The exit status is 2 when the formula installs a release candidate or no version, the tap's
 * formula names no version, the tap cannot be cloned or pushed to, or an argument is missing. It is
 * 0 otherwise.
 */

import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';

import { UsageError, options, runGate } from './lib/cli.ts';
import { GateError, git, gitOutcome } from './lib/git.ts';

const USAGE = 'usage: node scripts/tap.ts <formula> <repository>';

/** How often a push is tried. */
const ATTEMPTS = 3;

/** Who the commits are by: the account GitHub shows for a workflow. */
const AUTHOR = ['-c', 'user.name=github-actions[bot]', '-c', 'user.email=41898282+github-actions[bot]@users.noreply.github.com'];

/** The version a formula installs, by the release its URL names, or null when it names none. */
export function formulaVersion(text: string): string | null {
    return /^ {2}url "[^"]*\/releases\/download\/v([^/"]+)\//m.exec(text)?.[1] ?? null;
}

/** Whether version a, as X.Y.Z, is later than version b. */
export function later(a: string, b: string): boolean {
    const [left, right] = [a, b].map((version) => version.split('.').map(Number));
    for (let index = 0; index < 3; index++) {
        const difference = (left?.[index] ?? 0) - (right?.[index] ?? 0);
        if (difference !== 0) {
            return difference > 0;
        }
    }
    return false;
}

/**
 * Puts a formula into a fresh clone of the tap and pushes it. Returns what was done, or null when
 * the push failed, with git's reason in failure.
 */
function attempt(text: string, name: string, version: string, repository: string, failure: string[]): string | null {
    const clone = mkdtempSync(path.join(tmpdir(), 'v3d-tap-'));
    try {
        git(['clone', '--quiet', '--depth', '1', '--branch', 'main', '--', repository, clone], tmpdir());
        const file = path.join(clone, 'Formula', name);
        if (existsSync(file)) {
            const held = readFileSync(file, 'utf8');
            const other = formulaVersion(held);
            if (held === text) {
                return `The tap holds this formula for ${version} already`;
            }
            if (other === null) {
                throw new GateError(`the tap's Formula/${name} names no release, so its version cannot be compared with ${version}`);
            }
            if (later(other, version)) {
                return `The tap's formula installs ${other}, which is later than ${version}, and is left as it is`;
            }
        }
        mkdirSync(path.dirname(file), { recursive: true });
        writeFileSync(file, text);
        git(['add', '--', `Formula/${name}`], clone);
        git([...AUTHOR, 'commit', '--quiet', '--message', `${path.basename(name, '.rb')} ${version}`], clone);
        const pushed = gitOutcome(['push', '--quiet', 'origin', 'HEAD:main'], clone);
        if (pushed.code !== 0) {
            failure.push(pushed.stderr.trim());
            return null;
        }
        return `The tap's formula installs ${version}`;
    } finally {
        rmSync(clone, { recursive: true, force: true });
    }
}

function main(): number {
    const { positionals } = options(USAGE, {}, true);
    const [formula, repository] = positionals;
    if (formula === undefined || repository === undefined || positionals.length !== 2) {
        throw new UsageError(USAGE);
    }
    if (!existsSync(formula)) {
        throw new GateError(`there is no ${formula}`);
    }
    const text = readFileSync(formula, 'utf8');
    const version = formulaVersion(text);
    if (version === null || !/^\d+\.\d+\.\d+$/.test(version)) {
        throw new GateError(`${formula} installs ${version ?? 'no release'}, and a tap takes a formula of a release X.Y.Z alone`);
    }
    const failure: string[] = [];
    for (let tried = 0; tried < ATTEMPTS; tried++) {
        const done = attempt(text, path.basename(formula), version, repository, failure);
        if (done !== null) {
            process.stdout.write(`${done}\n`);
            return 0;
        }
    }
    throw new GateError(`the push to the tap failed ${ATTEMPTS} times: ${failure.at(-1) ?? ''}`);
}

runGate(import.meta.url, main);
