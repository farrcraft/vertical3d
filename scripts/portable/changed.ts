/**
 * Lists the C++ files a change touches, for scripts/portable.cmd's syntax stage to check.
 *
 * The change is what the working tree differs in from where HEAD left a branch, files git does
 * not track included. The branch is the one named, or origin/main, or main when there is no
 * origin/main.
 * Deleted files and third-party code are left out.
 *
 * Usage: node scripts/portable/changed.ts [branch or commit]
 *
 * Each file is one line, relative to the root of the tree. A base that is not a commit exits with
 * status 2 and lists nothing.
 */

import process from 'node:process';

import { UsageError, options, runGate } from '../lib/cli.ts';
import { type Change, changeSince } from '../lib/diff.ts';
import { mergeBase } from '../lib/git.ts';
import { isGenerated, isThirdParty } from '../lib/tree.ts';

const USAGE = 'usage: node scripts/portable/changed.ts [branch or commit]';

/** The C++ files of a change, sorted. */
export function sources(change: Change): string[] {
    return [...change.added.keys()].filter((file) => /\.(h|cxx|cpp)$/.test(file) && !isThirdParty(file) && !isGenerated(file)).toSorted();
}

function main(): number {
    const { positionals } = options(USAGE, {}, true);
    if (positionals.length > 1) {
        throw new UsageError(USAGE);
    }
    process.stdout.write(
        sources(changeSince(mergeBase(positionals[0])))
            .map((file) => `${file}\n`)
            .join(''),
    );
    return 0;
}

runGate(import.meta.url, main);
