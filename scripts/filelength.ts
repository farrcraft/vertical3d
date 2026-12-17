/**
 * Check that no C++ or TypeScript file is longer than the limit in
 * docs/contributing/Conventions.md, under "Size", unless UNSPLIT lists it.
 *
 * The script reads every tracked .h, .cpp, .cxx and .ts file but the vendored ones, tests included.
 * A line is a line of the file, whatever it holds, so comments and blank lines count. It reports:
 *
 *   too-long       a file with more lines than LIMIT that UNSPLIT does not list. Split it into
 *                  classes or modules with one job each, or a test into files by what they check.
 *   stale-listing  a file UNSPLIT lists that is within the limit or gone, so the listing no longer
 *                  says anything.
 *
 * Usage: node scripts/filelength.ts
 */

import { readFileSync } from 'node:fs';
import * as path from 'node:path';

import { type Finding, options, report, runGate } from './lib/cli.ts';
import { tracked } from './lib/git.ts';
import { ROOT, isThirdParty } from './lib/tree.ts';

/** The most lines a file may have. */
export const LIMIT = 1000;

/**
 * The test files over LIMIT that are still to be split, each with what its cases split by. A file
 * leaves this list when it is split, and the check reports one that is listed after it is within
 * the limit. Nothing is added here: a new file is split before it grows past the limit.
 */
export const UNSPLIT: ReadonlyMap<string, string> = new Map([
    ['api/engine/tests/EngineTest.cpp', 'start-up and configuration, the bindings and held keys, and the loop and its captures'],
    ['api/render/tests/device/LitSceneTest.cpp', 'the lit pass, its shadows, and its world quads and effects'],
    ['api/rib/tests/ReaderTest.cxx', 'the kinds of request read, and the malformed input refused'],
    ['api/ui/tests/MenuBarTest.cpp', 'the pointer, the keyboard, and how the bar is drawn'],
    ['moya/hydra/tests/DelegateTest.cxx', 'what the delegate reads: geometry, motion, materials, lights, volumes, cameras and settings'],
    [
        'moya/tests/renders/lights/LightsTest.cxx',
        'the kind of light: shaped lights, mesh lights and emission, domes, the light tree, links and IES profiles',
    ],
    ['moya/tests/stages/StagesTest.cxx', 'the group of scenes each case holds to their RIB files, and the helpers that compare them'],
    ['moya/tests/tools/CommandLineTest.cxx', 'the options refused, a render of RIB, and a render of a USD stage against its RIB file'],
    ['vertical3d/tests/store/SceneTest.cxx', 'what the store writes and reads, and the failures it reports'],
]);

/** Whether a path is checked: C++ or TypeScript, and not third-party code. */
export function checked(file: string): boolean {
    return /\.(h|cpp|cxx|ts)$/.test(file) && !isThirdParty(file);
}

/** How many lines a text has. A final line break ends the last line rather than starting one. */
export function lineCount(text: string): number {
    if (text === '') {
        return 0;
    }
    const breaks = text.split('\n').length - 1;
    return text.endsWith('\n') ? breaks : breaks + 1;
}

/** The findings for the line counts of files, against a limit and the files listed over it. */
export function check(lengths: ReadonlyMap<string, number>, limit: number, listed: ReadonlyMap<string, string>): Finding[] {
    const findings: Finding[] = [];
    for (const [file, lines] of [...lengths].toSorted(([a], [b]) => a.localeCompare(b))) {
        if (lines > limit && !listed.has(file)) {
            findings.push({ path: file, line: null, rule: 'too-long', message: `${lines} lines, over the limit of ${limit}` });
        }
    }
    for (const file of [...listed.keys()].toSorted()) {
        const lines = lengths.get(file) ?? 0;
        if (lines <= limit) {
            findings.push({
                path: file,
                line: null,
                rule: 'stale-listing',
                message: `listed as over the limit, but has ${lines} lines, within the limit of ${limit}`,
            });
        }
    }
    return findings;
}

function main(): number {
    // the check takes no arguments, so an option meant for it is refused rather than ignored
    options('usage: node scripts/filelength.ts', {});
    const lengths = new Map<string, number>();
    for (const file of tracked('*.h', '*.cpp', '*.cxx', '*.ts').filter(checked)) {
        lengths.set(file, lineCount(readFileSync(path.join(ROOT, file), 'utf8')));
    }
    return report(
        check(lengths, LIMIT, UNSPLIT),
        'breaks "Size" in docs/contributing/Conventions.md. Split each file into classes with one job each, or a test file into files by what its cases check.',
    );
}

runGate(import.meta.url, main);
