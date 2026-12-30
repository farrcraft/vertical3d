/**
 * Check that each relative link in a Markdown file names a file and a heading that exist.
 *
 * Every Markdown file of the tree is read, except those under a completed/ directory, which are
 * frozen records. A link into a completed/ directory is checked. A link is an inline link, an
 * image, or the line that defines a reference. The check reports:
 *
 *   no-file       a link to a path that is not in the tree. A file git ignores is not in the
 *                 tree, and a path has to match in case, as it does on GitHub.
 *   no-heading    a link whose "#" part is not an anchor of the Markdown file it names. A link
 *                 to a directory is held to the headings of the directory's README.md.
 *   no-reference  a link by reference, [text][label], whose label the file does not define.
 *
 * Web addresses are not checked, and neither is the "#" part of a link to a file that is not
 * Markdown. Links in fenced blocks and code spans are not links. A heading has an anchor when it
 * is written with "#".
 *
 * Usage: node scripts/links.ts
 */

import { readFileSync } from 'node:fs';
import * as path from 'node:path';

import { type Finding, options, report, runGate } from './lib/cli.ts';
import { deleted, tracked, untracked } from './lib/git.ts';
import { anchors, destination, links, undefinedReferences } from './lib/markdown.ts';
import { ROOT } from './lib/tree.ts';

/** The files a link can name, relative to the root. */
export interface Tree {
    /** Whether a path is a file or a directory of the tree, or null when it is neither. */
    kind: (file: string) => 'file' | 'directory' | null;
    /** The anchors of a Markdown file of the tree. */
    anchors: (file: string) => ReadonlySet<string>;
}

/** The documents whose links are checked, from a list of files relative to the root. */
export function documents(files: readonly string[]): string[] {
    return [...new Set(files)].filter((file) => file.endsWith('.md') && !/(^|\/)completed\//.test(file)).toSorted();
}

/** Every directory that holds one of the files, at any depth, and the root as ".". */
export function directories(files: Iterable<string>): Set<string> {
    const found = new Set<string>(['.']);
    for (const file of files) {
        for (let parent = path.posix.dirname(file); !found.has(parent); parent = path.posix.dirname(parent)) {
            found.add(parent);
        }
    }
    return found;
}

/** What is wrong with the links of one document. */
export function problems(document: string, text: string, tree: Tree): Finding[] {
    const found: Finding[] = [];
    for (const { target, line } of links(text)) {
        const to = destination(document, target);
        if (to === null) {
            continue;
        }
        const kind = tree.kind(to.file);
        if (kind === null) {
            found.push({ path: document, line, rule: 'no-file', message: `${target} names no file of the tree` });
            continue;
        }
        const page = kind === 'directory' ? path.posix.join(to.file, 'README.md') : to.file;
        if (to.anchor === '' || !page.endsWith('.md')) {
            continue;
        }
        if (tree.kind(page) === null || !tree.anchors(page).has(to.anchor)) {
            found.push({ path: document, line, rule: 'no-heading', message: `${target} names no heading of ${page}` });
        }
    }
    for (const { label, line } of undefinedReferences(text)) {
        found.push({ path: document, line, rule: 'no-reference', message: `no line defines [${label}]` });
    }
    return found.toSorted((left, right) => (left.line ?? 0) - (right.line ?? 0));
}

function main(): number {
    // the check takes no arguments, so an option meant for it is refused rather than ignored
    options('usage: node scripts/links.ts', {});
    const gone = new Set(deleted());
    const files = new Set([...tracked(), ...untracked()].filter((file) => !gone.has(file)));
    const parents = directories(files);
    const read = (file: string): string => readFileSync(path.join(ROOT, file), 'utf8');
    const known = new Map<string, ReadonlySet<string>>();
    const tree: Tree = {
        kind: (file) => (files.has(file) ? 'file' : parents.has(file) ? 'directory' : null),
        anchors: (file) => {
            const found = known.get(file) ?? anchors(read(file));
            known.set(file, found);
            return found;
        },
    };
    const found = documents([...files]).flatMap((document) => problems(document, read(document), tree));
    return report(found, 'breaks the rule in docs/contributing/Conventions.md, under "Links".');
}

runGate(import.meta.url, main);
