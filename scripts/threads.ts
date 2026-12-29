/**
 * Checks that the thread sanitizer's project lists every source its listed sources call into.
 *
 * scripts/portable/threads/CMakeLists.txt names by hand the editor's sources that the evaluator's
 * threaded cases need. The project builds only with Clang on Linux, so a source missing from the
 * list fails to link there and nowhere else. This script finds one from the text:
 *
 *   unlisted     a listed source includes a header of the editor and names something that
 *                the source beside the header defines, and that source is not listed.
 *   missing      a listed source is not in the tree.
 *   exception    an entry of EXCEPTIONS that no longer excuses anything.
 *
 * What a source defines is read from each definition that starts in the first column, outside an
 * unnamed namespace: a function's name, and the class of a member. A header included only for a
 * type that needs nothing linked is therefore not reported. A source whose definitions cannot be
 * read, or that defines an operator, is taken as needed by every source that includes its header.
 * A header is read only for the classes it names, since a class of its own can declare a function
 * of any name.
 *
 * The includes read are those of each listed source and of the header beside it, whose class may
 * hold or derive from another source's. A source includes the header of what it calls, as
 * clang-tidy's misc-include-cleaner checks, so no other header is read. A call that is made only by
 * an inline function in another header is not found.
 *
 * Usage: node scripts/threads.ts
 *
 * Each report is printed as path:line: rule: message, or path: rule: message with no line. The exit
 * status is 1 when there is any report, and 0 otherwise.
 *
 * Node runs this file directly: it uses only node: modules, the gates' modules in scripts/, and
 * type annotations Node can strip.
 */

import { existsSync, readFileSync } from 'node:fs';
import * as path from 'node:path';

import { type Finding, options, report, runGate } from './lib/cli.ts';
import { GateError } from './lib/git.ts';
import { blankComments, codeLines } from './lib/lexer.ts';
import { ROOT } from './lib/tree.ts';
import { cmakeCommands } from './linkrule/targets.ts';

/** The project that lists the sources. */
export const PROJECT = 'scripts/portable/threads/CMakeLists.txt';

/** The program the project builds from them. */
const TARGET = 'v3dtest_threads';

/** The variable the project holds the root of the tree in. */
const TREE = 'V3D_TREE';

/** A listed source, or its header, that names something of an unlisted one and links without it. */
export interface Exception {
    source: string;
    unlisted: string;
    reason: string;
}

/**
 * The sources left out of the list although the rule asks for them. The reason says why the
 * program links without the source.
 */
const EXCEPTIONS: readonly Exception[] = [];

/** Reads a file of the tree by its path from the root, or returns null when there is none. */
export type Reader = (file: string) => string | null;

/** The sources the project lists, relative to the root, from the text of its CMakeLists.txt. */
export function listed(cmake: string): string[] {
    const variables = new Map([[TREE, '']]);
    const expand = (text: string) => text.replace(/\$\{(\w+)\}/g, (whole, name: string) => variables.get(name) ?? whole);
    for (const [name, [first = '', ...rest]] of cmakeCommands(cmake)) {
        if (name === 'set' && rest.length === 1) {
            variables.set(first, expand(rest[0] ?? ''));
        } else if (name === 'add_executable' && first === TARGET) {
            return rest.map((source) => expand(source).replace(/^\//, ''));
        }
    }
    return [];
}

/** A definition's name, at the start of a line: what it returns, its scope, and its own name. */
const DEFINITION = /^(?=\w)(?:[\w:<>,&*[\] ]*[\s&*>])?((?:\w+::)*~?\w+)\s*(?:\(|=|\{|;)/;

/** A line in the first column that starts no definition of a name another source links to. */
const OTHER = /^(?:namespace|using|template|static_assert|struct|class|enum|typedef|extern|BOOST_\w+)\b/;

/** What a source defines for others to link to: the classes of its members, and every name. */
export interface Defined {
    classes: Set<string>;
    names: Set<string>;
}

/**
 * What a source defines, or null when a definition is an operator, whose use shows no name, or when
 * no definition was found.
 */
export function defines(text: string): Defined | null {
    const classes = new Set<string>();
    const names = new Set<string>();
    let unnamed = false;
    for (const line of codeLines(text)) {
        if (/^namespace\s*\{/.test(line)) {
            unnamed = true;
        } else if (unnamed) {
            unnamed = !line.startsWith('}');
        } else if (/^\S.*\boperator\b/.test(line)) {
            return null;
        } else if (!OTHER.test(line)) {
            const parts = (DEFINITION.exec(line)?.[1] ?? '').replace('~', '').split('::');
            parts.slice(0, -1).forEach((name) => classes.add(name));
            parts.filter((name) => name !== '').forEach((name) => names.add(name));
        }
    }
    return names.size === 0 ? null : { classes, names };
}

/** The words a file uses, without the name each definition of its own gives. */
function wordsOf(text: string): Set<string> {
    const used = codeLines(text).map((line) => {
        const own = OTHER.test(line) ? undefined : DEFINITION.exec(line)?.[1];
        return own === undefined ? line : line.replace(own, '');
    });
    return new Set(used.join('\n').match(/\w+/g));
}

const INCLUDE = /^\s*#\s*include\s*([<"])([^>"]+)[>"]/;

/** The headers of the tree a source includes, each with its line. */
function includes(file: string, text: string): Array<[string, number]> {
    return blankComments(text)
        .split('\n')
        .flatMap((line, index): Array<[string, number]> => {
            const [, mark, name = ''] = INCLUDE.exec(line) ?? [];
            if (mark === undefined) {
                return [];
            }
            return [[mark === '"' ? path.posix.join(path.posix.dirname(file), name) : name, index + 1]];
        });
}

/** The findings in the project, from its text and the files it names. */
export function findings(cmake: string, read: Reader, exceptions: readonly Exception[] = EXCEPTIONS): Finding[] {
    const sources = listed(cmake);
    if (sources.length === 0) {
        throw new GateError(`${PROJECT} lists no sources for ${TARGET}`);
    }
    const found: Finding[] = [];
    const used = new Set<Exception>();
    for (const source of sources.filter((file) => read(file) === null)) {
        found.push({ path: PROJECT, line: null, rule: 'missing', message: `${source} is listed and is not in the tree` });
    }
    for (const source of sources.flatMap((file) => [file, file.replace(/\.\w+$/, '.h')])) {
        const text = read(source);
        if (text === null) {
            continue;
        }
        const words = wordsOf(text);
        for (const [header, line] of includes(source, text)) {
            // the api's libraries are linked whole, so only the editor's own sources are listed
            if (!header.startsWith('vertical3d/') || !header.endsWith('.h')) {
                continue;
            }
            for (const suffix of ['.cxx', '.cpp']) {
                const unlisted = header.replace(/\.h$/, suffix);
                const body = sources.includes(unlisted) ? null : read(unlisted);
                if (body === null) {
                    continue;
                }
                const defined = defines(body);
                const names = source.endsWith('.h') ? defined?.classes : defined?.names;
                if (names !== undefined && ![...names].some((name) => words.has(name))) {
                    continue;
                }
                const exception = exceptions.find((e) => e.source === source && e.unlisted === unlisted);
                if (exception !== undefined) {
                    used.add(exception);
                    continue;
                }
                found.push({ path: source, line, rule: 'unlisted', message: `it calls into ${unlisted}, which ${PROJECT} does not list` });
            }
        }
    }
    for (const exception of exceptions.filter((e) => !used.has(e))) {
        const message = `the exception for ${exception.source} and ${exception.unlisted} excuses nothing`;
        found.push({ path: 'scripts/threads.ts', line: null, rule: 'exception', message });
    }
    return found;
}

function main(): number {
    // the check takes no arguments, so an option meant for it is refused rather than ignored
    options('usage: node scripts/threads.ts', {});
    const read: Reader = (file) => {
        const full = path.join(ROOT, file);
        return existsSync(full) ? readFileSync(full, 'utf8') : null;
    };
    return report(
        findings(read(PROJECT) ?? '', read),
        `keeps the thread sanitizer's project from linking. Add the source to ${PROJECT}, or an exception with its reason to scripts/threads.ts.`,
    );
}

runGate(import.meta.url, main);
