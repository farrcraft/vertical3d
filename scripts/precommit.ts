/**
 * Run the review gates a commit runs, all at once.
 *
 * Each gate runs as its own process, as CI starts it, and all of them start together. When the
 * last one ends, each prints its name, whether it passed and how long it took, and then what it
 * wrote, in the order of the list below. A gate that exits with a status other than 0 fails the
 * run.
 *
 * Every gate runs on every commit, whatever it changes. Each gate reads the whole tree, and
 * together they take as long as the slowest, so leaving one out would save nothing.
 *
 * The scripts left out need a build, the network or a pull request, or a workflow runs them on
 * its cache or its feed: failsfirst.ts, notices.ts, install.ts, flatpak.ts, commentsonly.ts,
 * docs.ts, pictures.ts, prunecache.ts and prunefeed.ts. Six more check nothing. lock.ts runs a
 * command under the build lock, and icns.ts writes the icon of a macOS app bundle. formula.ts
 * writes the Homebrew formula, and tap.ts pushes it. treepart.ts builds and tests a part of the
 * tree, and watchagent.ts waits for an agent to fall silent.
 *
 * Usage: node scripts/precommit.ts
 *
 * SKIP, as pre-commit reads it, leaves out each gate it names by its file name without .ts, such
 * as SKIP=prose,linkrule.
 *
 * The exit status is 1 when a gate fails, 2 when the command is given an argument, and 0
 * otherwise.
 */

import { spawn } from 'node:child_process';
import * as path from 'node:path';
import process from 'node:process';

import { UsageError, options } from './lib/cli.ts';
import { isEntryPoint } from './lib/entry.ts';
import { ROOT } from './lib/tree.ts';

const USAGE = 'usage: node scripts/precommit.ts';

/** The gates a commit runs, each a file in scripts/. */
export const COMMIT_GATES = [
    'linkrule.ts',
    'librarytable.ts',
    'readmes.ts',
    'summary.ts',
    'links.ts',
    'adr.ts',
    'filelocal.ts',
    'filelength.ts',
    'dirsize.ts',
    'namespaces.ts',
    'kernel.ts',
    'npm.ts',
    'threads.ts',
    'prose.ts',
    'boundary.ts',
    'failures.ts',
    'changelog.ts',
];

/**
 * The files in scripts/ a commit does not run: this runner, and those that need a build, the
 * network or a pull request. A workflow runs some on its cache or its feed, lock.ts holds the
 * build lock, the build runs icns.ts, a release runs formula.ts and tap.ts, ctest.yml runs
 * treepart.ts, and an orchestrator session runs watchagent.ts.
 */
export const NOT_COMMIT_GATES = [
    'commentsonly.ts',
    'docs.ts',
    'failsfirst.ts',
    'flatpak.ts',
    'formula.ts',
    'icns.ts',
    'install.ts',
    'lock.ts',
    'notices.ts',
    'pictures.ts',
    'precommit.ts',
    'prunecache.ts',
    'prunefeed.ts',
    'tap.ts',
    'treepart.ts',
    'watchagent.ts',
];

export interface Outcome {
    gate: string;
    code: number;
    output: string;
    seconds: number;
}

/** Runs one gate from the root, and keeps what it writes to either stream, interleaved. */
function run(gate: string): Promise<Outcome> {
    const started = performance.now();
    return new Promise((resolve) => {
        const child = spawn(process.execPath, [path.join(ROOT, 'scripts', gate)], { cwd: ROOT, stdio: ['ignore', 'pipe', 'pipe'] });
        const chunks: Buffer[] = [];
        child.stdout.on('data', (chunk: Buffer) => chunks.push(chunk));
        child.stderr.on('data', (chunk: Buffer) => chunks.push(chunk));
        const finish = (code: number) =>
            resolve({ gate, code, output: Buffer.concat(chunks).toString('utf8'), seconds: (performance.now() - started) / 1000 });
        child.on('error', (error) => {
            chunks.push(Buffer.from(`${error.message}\n`));
            finish(2);
        });
        child.on('close', (code) => finish(code ?? 2));
    });
}

/** The report of one gate: a line naming it, then anything it wrote. */
export function describe({ gate, code, output, seconds }: Outcome): string {
    const status = code === 0 ? 'passed' : `failed, exit ${code}`;
    const line = `${gate}: ${status} in ${seconds.toFixed(1)} s\n`;
    return output.trim() === '' ? line : line + output.replace(/\n?$/, '\n');
}

/** The gates SKIP names, each by its file name without .ts, as pre-commit reads it for a hook. */
export function skipped(skip: string | undefined): Set<string> {
    return new Set((skip ?? '').split(',').map((id) => `${id.trim()}.ts`));
}

async function main(): Promise<number> {
    options(USAGE, {});
    const skip = skipped(process.env['SKIP']);
    for (const gate of COMMIT_GATES.filter((g) => skip.has(g))) {
        process.stdout.write(`${gate}: skipped
`);
    }
    const outcomes = await Promise.all(COMMIT_GATES.filter((g) => !skip.has(g)).map(run));
    for (const outcome of outcomes) {
        process.stdout.write(describe(outcome));
    }
    const failed = outcomes.filter((o) => o.code !== 0).map((o) => o.gate);
    if (failed.length > 0) {
        process.stdout.write(`failed: ${failed.join(', ')}\n`);
        return 1;
    }
    return 0;
}

// an option it does not take ends the run with its usage and status 2, as a gate's does
if (isEntryPoint(import.meta.url)) {
    try {
        process.exitCode = await main();
    } catch (error) {
        if (!(error instanceof UsageError)) {
            throw error;
        }
        process.stderr.write(`${error.message}\n`);
        process.exitCode = 2;
    }
}
