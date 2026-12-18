/**
 * Check that no C++ or TypeScript file is longer than the limit in
 * docs/contributing/Conventions.md, under "Size".
 *
 * The script reads every tracked .h, .cpp, .cxx and .ts file but the vendored ones, tests included.
 * A line is a line of the file, whatever it holds, so comments and blank lines count. It reports:
 *
 *   too-long  a file with more lines than LIMIT. Split it into classes or modules with one job
 *             each, or a test into files by what its cases check.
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

/** The findings for the line counts of files, against a limit. */
export function check(lengths: ReadonlyMap<string, number>, limit: number): Finding[] {
    const findings: Finding[] = [];
    for (const [file, lines] of [...lengths].toSorted(([a], [b]) => a.localeCompare(b))) {
        if (lines > limit) {
            findings.push({ path: file, line: null, rule: 'too-long', message: `${lines} lines, over the limit of ${limit}` });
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
        check(lengths, LIMIT),
        'breaks "Size" in docs/contributing/Conventions.md. Split each file into classes with one job each, or a test file into files by what its cases check.',
    );
}

runGate(import.meta.url, main);
