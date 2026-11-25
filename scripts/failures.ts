/**
 * Checks the lines a changeset adds for a failure reported outside the value a call returns.
 *
 * A call that fails on good use returns std::expected<T, v3d::type::Failure>, and the log only
 * describes. This script reports the two shapes that carry a failure another way, on added lines
 * only:
 *
 *   problem-out      a parameter that is a std::string pointer, or a std::string reference that is
 *                    not const, named problem, error, err, reason, why, failure, message or
 *                    diagnostic, or one of those with a trailing s. The reason travels apart from
 *                    the result, and a caller can drop it.
 *   logged-failure   a return of false, nullptr, NULL, std::nullopt, {} or an empty
 *                    boost::shared_ptr or std::shared_ptr, in the same block as a call to a
 *                    logger's error() or critical(). The reason reaches only the log. The block
 *                    is read from its opening brace to the return, and the blocks nested inside
 *                    it are left out, because they are other paths.
 *
 * A logged-failure is reported on the return when that line is added, and otherwise on the log
 * call when that line is added. A test file is not checked, and neither is third-party code,
 * generated code or a file on the list OLD_WAY. Comments and the insides of string and
 * character literals are not read, and whether a line is code is known from the whole file.
 *
 * Both rules read text, not types. problem-out tells a parameter only by its type and its name,
 * so it misses a reason passed under another name, and reports a declaration of that shape
 * outside a parameter list. logged-failure misses a log call made through a helper, and a
 * sentinel returned under another spelling. It also reports a return in a block that logs an
 * error and then recovers. A report is a line to read, not a proof of a defect.
 *
 * Usage: node scripts/failures.ts [--base REF]
 *
 * The changeset is every commit since the merge base with origin/main, or with main when there
 * is no origin/main, plus the working tree and untracked source files. --base names another
 * branch or commit, and the changeset starts at its merge base with HEAD. A --base that names no
 * commit, or that shares no history with HEAD, stops the script with exit status 2.
 *
 * Each report is printed as path:line: rule: excerpt. The exit status is 1 when there is any
 * report, and 0 otherwise.
 *
 * Node runs this file directly: it uses only node: modules, the gates' modules in scripts/lib,
 * and type annotations Node can strip.
 */

import { readFileSync } from 'node:fs';
import process from 'node:process';

import { options, report, runGate } from './lib/cli.ts';
import { type Added, changeSince } from './lib/diff.ts';
import { mergeBase } from './lib/git.ts';
import { codeLines } from './lib/lexer.ts';
import { ROOT, isGenerated, isTestPath, isThirdParty } from './lib/tree.ts';

export type Report = { path: string; number: number; rule: string; excerpt: string };

const SOURCE = /\.(h|hpp|c|cc|cpp|cxx)$/;

/**
 * Files that report a failure the old way on lines the branch already adds. Each moves to
 * std::expected with the rest of its library, and its entry is then removed.
 */
const OLD_WAY = new Set([
    'api/audio/Player.cpp',
    'api/engine/Engine.cpp',
    'api/engine/Settings.cpp',
    'api/font/texture/Font.cxx',
    'api/render/realtime/vulkan/frame/Capture.cxx',
    'api/rib/Reader.cxx',
    'api/shell/Shell.cpp',
    'api/ui/loader/ComponentReader.cpp',
    'demos/odyssey/src/tile/World.cpp',
    'demos/tetris/src/GameBoard.cxx',
    'moya/libmoya/light/Ies.cxx',
    'moya/libmoya/light/Ies.h',
    'moya/libmoya/ri/internal/shading/Document.cxx',
    'moya/libmoya/ri/internal/shading/Document.h',
    'vertical3d/src/app/Scripting.cxx',
]);

const NAMES = '(?:problem|error|err|reason|why|failure|message|diagnostic)s?';
const PROBLEM_OUT = new RegExp('(?<!\\bconst\\s+)\\bstd::string\\s*[*&]\\s*' + NAMES + '\\b', 'g');

const SENTINEL = /\breturn\s+(?:false|nullptr|NULL|std::nullopt|\{\s*\}|(?:boost|std)::shared_ptr\s*<[^;]*>\s*\(\s*\))\s*;/g;

/** A call to a logger's error() or critical() with an argument, not std::expected's error(). */
const LOG = /(?:->|\.|::)(?:error|critical)\s*\(\s*[^)\s]/g;

/** The number of the line that holds offset in text, from 1. */
function lineAt(starts: number[], offset: number): number {
    let low = 0;
    let high = starts.length - 1;
    while (low < high) {
        const middle = Math.ceil((low + high) / 2);
        if ((starts[middle] ?? 0) <= offset) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return low + 1;
}

/**
 * Returns the code of the block that holds offset, from just after its opening brace up to
 * offset, with every block nested inside it blanked. Offsets in the result are offsets in code
 * less the returned start.
 */
function enclosing(code: string, offset: number): { start: number; text: string } {
    const out: string[] = [];
    let depth = 0;
    let index = offset - 1;
    for (; index >= 0; index--) {
        const c = code[index] ?? '';
        if (c === '}') {
            depth += 1;
        } else if (c === '{') {
            if (depth === 0) {
                break;
            }
            depth -= 1;
            out.push(' ');
            continue;
        }
        out.push(depth === 0 ? c : c === '\n' ? '\n' : ' ');
    }
    return { start: index + 1, text: out.toReversed().join('') };
}

/** Returns the reports for one C++ file, given its text and the lines the change added to it. */
export function check(path: string, text: string, added: Added): Report[] {
    if (OLD_WAY.has(path) || !SOURCE.test(path) || isTestPath(path) || isThirdParty(path) || isGenerated(path)) {
        return [];
    }
    const lines = text.split(/\r?\n/);
    const isAdded = (number: number): boolean => added === null || added.has(number);
    const excerpt = (number: number): string => (lines[number - 1] ?? '').trim();
    const code = codeLines(text).join('\n');
    const starts = [0];
    for (let index = 0; index < code.length; index++) {
        if (code[index] === '\n') {
            starts.push(index + 1);
        }
    }
    const reports: Report[] = [];
    for (const match of code.matchAll(PROBLEM_OUT)) {
        const number = lineAt(starts, match.index);
        if (isAdded(number)) {
            reports.push({ path, number, rule: 'problem-out', excerpt: excerpt(number) });
        }
    }
    for (const match of code.matchAll(SENTINEL)) {
        const { start, text: block } = enclosing(code, match.index);
        const logs = [...block.matchAll(LOG)].map((log) => lineAt(starts, start + log.index));
        if (logs.length === 0) {
            continue;
        }
        const returned = lineAt(starts, match.index);
        const number = isAdded(returned) ? returned : logs.find(isAdded);
        if (number !== undefined) {
            reports.push({ path, number, rule: 'logged-failure', excerpt: excerpt(number) });
        }
    }
    return reports.toSorted((a, b) => a.number - b.number);
}

function main(): number {
    const { values } = options('usage: node scripts/failures.ts [--base REF]', { base: { type: 'string' } });
    process.chdir(ROOT);
    const found: Report[] = [];
    for (const [path, added] of changeSince(mergeBase(values.base)).added) {
        if (!SOURCE.test(path)) {
            continue;
        }
        let text: string;
        try {
            text = readFileSync(path, 'utf8');
        } catch {
            // a file the diff names and the working tree lacks has no added lines to read
            continue;
        }
        found.push(...check(path, text, added));
    }
    return report(
        found.map(({ path, number, rule, excerpt }) => ({ path, line: number, rule, message: excerpt })),
        'reports a failure outside the value the call returns. Return std::expected<T, v3d::type::Failure>, as docs/contributing/Conventions.md#failures states.',
    );
}

runGate(import.meta.url, main);
