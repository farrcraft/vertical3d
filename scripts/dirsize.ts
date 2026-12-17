/**
 * Check that no directory of C++ code or tests holds more files than the limit in
 * docs/contributing/Conventions.md, under "Directories", unless COHESIVE or UNSPLIT lists it.
 *
 * The script counts the tracked files directly in each directory, not in its subdirectories, and
 * leaves out the vendored ones. Outside a tests directory it counts headers, because each class
 * has one header and may have no source of its own. Under a tests directory it counts sources
 * (.h, .cpp, .cxx and .ts), because a test file is a unit of its own and needs no header. It
 * reports:
 *
 *   over-limit     a directory with more files than LIMIT that neither list names. Split it by
 *                  purpose, or list it in COHESIVE with the family its files belong to.
 *   stale-listing  a directory a list names that is within the limit or holds no counted files, so
 *                  the listing no longer says anything.
 *
 * Usage: node scripts/dirsize.ts
 */

import { options, report, runGate } from './lib/cli.ts';
import { tracked } from './lib/git.ts';
import { isTestPath, isThirdParty } from './lib/tree.ts';

/** The most files a directory may hold before it has to be split or listed. */
export const LIMIT = 15;

/**
 * The directories allowed more than LIMIT headers, each with the family every header in it
 * belongs to. A directory belongs here only when no split by purpose exists, because each header
 * is one member of a family that is used together.
 */
export const COHESIVE: ReadonlyMap<string, string> = new Map([
    ['api/rib/requests', 'the arguments of the RIB requests, one header per request'],
    ['api/ui/component', 'the widgets, one header per widget, and the parts and types they share'],
    ['vertical3d/src/command', 'the editor commands, one header per command family'],
]);

/**
 * The test directories over LIMIT that are still to be split, each with the directories its files
 * move to. A directory leaves this list when it is split, and the check reports one that is listed
 * after it is within the limit. Nothing is added here: a new directory is split before it grows.
 */
export const UNSPLIT: ReadonlyMap<string, string> = new Map([
    ['api/render/tests', 'subdirectories that mirror api/render/realtime'],
    ['api/render/tests/device', 'subdirectories that mirror api/render/realtime and its vulkan directories, and one for the helpers'],
    ['api/ui/tests', 'subdirectories that mirror api/ui'],
    ['moya/tests', 'subdirectories that mirror moya/libmoya, one for each kind of rendered case, and one for the helpers'],
    ['moya/tests/cuda', 'subdirectories that mirror moya/libmoya/device/cuda and the OSL library'],
    ['moya/tests/hip', 'subdirectories that mirror moya/libmoya/device/hip'],
    ['moya/tests/osl', 'subdirectories that mirror moya/libmoya/osl and kernel/osl'],
    ['scripts/tests', 'subdirectories that mirror scripts'],
    ['vertical3d/tests/control', 'subdirectories that mirror vertical3d/src/control'],
]);

export type Rule = 'over-limit' | 'stale-listing';

/** One report, and the directory it is about. */
export interface Finding {
    directory: string;
    rule: Rule;
    message: string;
}

/** Whether a path is counted: a header, or a source under a tests directory, but not vendored. */
export function counted(file: string): boolean {
    if (isThirdParty(file)) {
        return false;
    }
    return isTestPath(file) ? /\.(h|cpp|cxx|ts)$/.test(file) : file.endsWith('.h');
}

/** How many counted files are directly in each directory. A file at the root is in ".". */
export function fileCounts(files: readonly string[]): Map<string, number> {
    const counts = new Map<string, number>();
    for (const file of files) {
        if (!counted(file)) {
            continue;
        }
        const at = file.lastIndexOf('/');
        const directory = at < 0 ? '.' : file.slice(0, at);
        counts.set(directory, (counts.get(directory) ?? 0) + 1);
    }
    return counts;
}

/** What a directory's count counts: sources under a tests directory, and headers elsewhere. */
function noun(directory: string): string {
    return isTestPath(`${directory}/`) ? 'sources' : 'headers';
}

/** The findings for a set of file counts, against a limit and the directories listed over it. */
export function check(counts: ReadonlyMap<string, number>, limit: number, listed: ReadonlyMap<string, string>): Finding[] {
    const findings: Finding[] = [];
    for (const [directory, count] of [...counts].toSorted(([a], [b]) => a.localeCompare(b))) {
        if (count > limit && !listed.has(directory)) {
            findings.push({ directory, rule: 'over-limit', message: `${count} ${noun(directory)}, over the limit of ${limit}` });
        }
    }
    for (const directory of [...listed.keys()].toSorted()) {
        const count = counts.get(directory) ?? 0;
        if (count <= limit) {
            findings.push({
                directory,
                rule: 'stale-listing',
                message: `listed as over the limit, but holds ${count} ${noun(directory)}, within the limit of ${limit}`,
            });
        }
    }
    return findings;
}

function main(): number {
    // the check takes no arguments, so an option meant for it is refused rather than ignored
    options('usage: node scripts/dirsize.ts', {});
    const listed = new Map([...COHESIVE, ...UNSPLIT]);
    const findings = check(fileCounts(tracked('*.h', '*.cpp', '*.cxx', '*.ts')), LIMIT, listed).map(({ directory, rule, message }) => ({
        path: directory,
        line: null,
        rule,
        message,
    }));
    return report(
        findings,
        'breaks "Directories" in docs/contributing/Conventions.md. Split a directory by purpose, or list it in COHESIVE in scripts/dirsize.ts with the family its files belong to.',
    );
}

runGate(import.meta.url, main);
