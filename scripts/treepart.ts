/**
 * Build one part of a configured tree, or run its suites, so that two CI jobs share the work of
 * one.
 *
 * The parts are:
 *
 *   whole   everything.
 *   editor  what is in vertical3d/, with all it needs from the rest of the tree.
 *   rest    everything else.
 *
 * The parts editor and rest together are the whole. Both are read from the configured tree, and
 * rest is what editor leaves. A directory or a suite added to the tree is therefore in one of them,
 * with no list to change. Each suite is in one part alone. A library that both parts need is built
 * in each.
 *
 * Usage: node scripts/treepart.ts build|test --tree <dir> --part <part> [-- <argument>...]
 *
 *   build   builds the part with cmake --build
 *   test    runs the part's suites with ctest
 *   --tree  the build directory, configured with Ninja
 *   --part  whole, editor or rest
 *
 * What follows -- is passed to cmake or to ctest. Both have to be on the PATH, with the compiler.
 *
 * The exit status is that of cmake or ctest, and 2 when the script is used wrongly or cannot read
 * the tree.
 *
 * Node runs this file directly, with its types stripped. It uses only Node's built-in modules and
 * the gates' modules in scripts/lib.
 */

import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';

import { options, runGate, UsageError } from './lib/cli.ts';
import { GateError } from './lib/git.ts';

const USAGE = 'usage: node scripts/treepart.ts build|test --tree <dir> --part whole|editor|rest [-- <argument>...]';

/** The parts that together are the whole tree. */
export const SPLIT = ['editor', 'rest'] as const;

export type Part = (typeof SPLIT)[number] | 'whole';

/** The editor's directory, in the source and in the build tree. */
const EDITOR = 'vertical3d';

/** The Ninja target of everything in the editor's directory. */
const EDITOR_TARGET = `${EDITOR}/all`;

/** The targets a whole build builds: the inputs of the target all in the text of a build.ninja. */
export function wholeTargets(ninja: string): string[] {
    // a dollar at the end of a line continues it
    const text = ninja.replaceAll(/\$\r?\n[ ]*/g, '');
    const inputs = /^build all: phony\b(.*)$/m.exec(text)?.[1];
    if (inputs === undefined) {
        throw new GateError('build.ninja has no target all');
    }
    return inputs
        .trim()
        .split(/\s+/)
        .filter((input) => input !== '')
        .map((input) => input.replaceAll('\\', '/'));
}

/** The targets of one part, from those of a whole build. */
export function partTargets(part: Part, whole: readonly string[]): string[] {
    if (!whole.includes(EDITOR_TARGET)) {
        throw new GateError(`a whole build has no target ${EDITOR_TARGET}`);
    }
    if (part === 'whole') {
        return [...whole];
    }
    return whole.filter((target) => (target === EDITOR_TARGET) === (part === 'editor'));
}

/** The names of the suites in what ctest --show-only=json-v1 prints. */
export function suiteNames(json: string): string[] {
    const shown: unknown = JSON.parse(json);
    if (typeof shown !== 'object' || shown === null || !('tests' in shown) || !Array.isArray(shown.tests)) {
        throw new GateError('ctest listed no suites');
    }
    return shown.tests.map((suite: unknown) => {
        if (typeof suite !== 'object' || suite === null || !('name' in suite) || typeof suite.name !== 'string') {
            throw new GateError('ctest listed a suite with no name');
        }
        return suite.name;
    });
}

/**
 * The arguments that make ctest run one part's suites, given a file that holds the name of each
 * suite of the editor's. ctest matches a whole name from a file, not a pattern.
 */
export function suiteArguments(part: Part, editorSuites: string): string[] {
    if (part === 'whole') {
        return [];
    }
    return [part === 'editor' ? '--tests-from-file' : '--exclude-from-file', editorSuites];
}

/** Runs a program with this script's own output, and returns its exit status. */
function run(program: string, args: readonly string[]): number {
    const ran = spawnSync(program, args, { stdio: 'inherit' });
    if (ran.error !== undefined) {
        throw new GateError(`${program}: ${ran.error.message}`);
    }
    return ran.status ?? 1;
}

function build(tree: string, part: Part, extra: readonly string[]): number {
    let ninja: string;
    try {
        ninja = readFileSync(path.join(tree, 'build.ninja'), 'utf8');
    } catch {
        throw new GateError(`${tree} is not configured with Ninja`);
    }
    return run('cmake', ['--build', tree, '--target', ...partTargets(part, wholeTargets(ninja)), ...extra]);
}

function runSuites(tree: string, part: Part, extra: readonly string[]): number {
    const listed = spawnSync('ctest', ['--test-dir', path.join(tree, EDITOR), '--show-only=json-v1'], { encoding: 'utf8' });
    if (listed.error !== undefined || listed.status !== 0) {
        throw new GateError(`ctest could not list the suites: ${listed.error?.message ?? listed.stderr}`);
    }
    const suites = suiteNames(listed.stdout);
    if (suites.length === 0) {
        throw new GateError(`ctest lists no suite in ${EDITOR}/`);
    }
    const scratch = mkdtempSync(path.join(tmpdir(), 'v3d-treepart-'));
    try {
        const file = path.join(scratch, 'suites.txt');
        writeFileSync(file, suites.join('\n') + '\n');
        return run('ctest', ['--test-dir', tree, '--no-tests=error', ...suiteArguments(part, file), ...extra]);
    } finally {
        rmSync(scratch, { recursive: true, force: true });
    }
}

/** The part a name names. */
function partNamed(name: string | undefined): Part {
    const part = (['whole', ...SPLIT] as const).find((known) => known === name);
    if (part === undefined) {
        throw new UsageError(USAGE);
    }
    return part;
}

function main(): number {
    const { values, positionals } = options(USAGE, { tree: { type: 'string' }, part: { type: 'string' } }, true);
    const [action, ...extra] = positionals;
    const part = partNamed(values.part);
    if (values.tree === undefined) {
        throw new UsageError(USAGE);
    }
    switch (action) {
        case 'build':
            return build(values.tree, part, extra);
        case 'test':
            return runSuites(values.tree, part, extra);
        default:
            throw new UsageError(USAGE);
    }
}

runGate(import.meta.url, main);
