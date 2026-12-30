/**
 * The links and headings of a Markdown file, as GitHub reads them.
 *
 * Code holds neither. A fenced block, a code span and an HTML comment that starts its line are
 * left out. A block of code made by indenting it is not recognised.
 */

import * as path from 'node:path';

/** One link or image: where it points, where that is written, and its line. */
export interface Link {
    target: string;
    /** The offset of the target in the text. */
    start: number;
    line: number;
}

/** A target relative to its document, as a path from the repository root and an anchor. */
export interface Destination {
    file: string;
    /** The part after the "#", or an empty string. */
    anchor: string;
}

/** A target in angle brackets, or one with no spaces whose parentheses are in pairs. */
const TARGET = String.raw`(?:<([^<>\n]*)>|((?:[^\s()<]|\([^\s()]*\))(?:[^\s()]|\([^\s()]*\))*))`;
const TITLE = String.raw`(?:\s+(?:"[^"]*"|'[^']*'|\([^()]*\)))?`;

/** The end of an inline link or image, from the "]" that closes its text. */
const INLINE = new RegExp(String.raw`(?<!\\)\]\(\s*${TARGET}${TITLE}\s*\)`, 'dg');

/** A line that gives a reference its target. A label that starts with "^" is a footnote. */
const DEFINITION = new RegExp(String.raw`^ {0,3}\[(?!\^)([^[\]]+)\]:[ \t]*${TARGET}${TITLE}[ \t\r]*$`, 'dgm');

/** A link by reference: its text, then its label, which is empty when the text is the label. */
const REFERENCE = /(?<!\\)\[([^[\]]*)\]\[([^[\]]*)\]/g;

/** A line that starts a block of its own, so a code span does not run into it. */
const BLOCK_START = /^\s*(?:$|(?:[-*+]|\d+[.)])\s|#{1,6}\s|\|)/;

/** Spaces in place of a text, with its line ends kept, so each offset and line stays the same. */
function blank(text: string): string {
    return text.replace(/[^\n]/g, ' ');
}

/** The text with its fenced blocks and its HTML comments blanked. */
function withoutBlocks(text: string): string {
    let fence: string | null = null;
    let comment = false;
    return text
        .split('\n')
        .map((line) => {
            if (fence !== null) {
                const closer = /^\s*(`{3,}|~{3,})\s*$/.exec(line)?.[1];
                if (closer?.startsWith(fence) === true) {
                    fence = null;
                }
                return blank(line);
            }
            if (comment || /^\s*<!--/.test(line)) {
                comment = !line.includes('-->');
                return blank(line);
            }
            // the rest of a line that opens with backticks holds none, or the line is a code span
            fence = /^\s*(?:(?:[-*+]|\d+[.)])\s+)?(`{3,}(?=[^`]*$)|~{3,})/.exec(line)?.[1] ?? null;
            return fence === null ? line : blank(line);
        })
        .join('\n');
}

/** A block's text with its code spans blanked. As many backticks end a span as start it. */
function withoutSpans(block: string): string {
    const opener = /\\.|`+/gs;
    let result = '';
    let end = 0;
    for (let match = opener.exec(block); match !== null; match = opener.exec(block)) {
        const ticks = match[0];
        if (ticks.startsWith('\\')) {
            continue;
        }
        const closer = new RegExp(`(?<!\`)${ticks}(?!\`)`, 'g');
        closer.lastIndex = opener.lastIndex;
        if (closer.exec(block) !== null) {
            result += block.slice(end, match.index) + blank(block.slice(match.index, closer.lastIndex));
            end = closer.lastIndex;
            opener.lastIndex = end;
        }
    }
    return result + block.slice(end);
}

/** The text with all its code and HTML comments blanked. */
function withoutCode(text: string): string {
    const blocks: string[][] = [];
    for (const line of withoutBlocks(text).split('\n')) {
        const current = blocks.at(-1);
        if (current === undefined || BLOCK_START.test(line)) {
            blocks.push([line]);
        } else {
            current.push(line);
        }
    }
    return blocks.map((lines) => withoutSpans(lines.join('\n'))).join('\n');
}

/** A function that gives the line of an offset in a text, counted from 1. */
function lineCounter(text: string): (offset: number) => number {
    const ends = [...text.matchAll(/\n/g)].map((match) => match.index);
    return (offset) => {
        const line = ends.findIndex((end) => end >= offset);
        return (line < 0 ? ends.length : line) + 1;
    };
}

/** Each inline link, image and reference definition of a Markdown text, in order. */
export function links(text: string): Link[] {
    const visible = withoutCode(text);
    const lineOf = lineCounter(text);
    const found: Link[] = [];
    for (const [pattern, group] of [
        [INLINE, 1],
        [DEFINITION, 2],
    ] as const) {
        for (const match of visible.matchAll(pattern)) {
            const span = match.indices?.[group] ?? match.indices?.[group + 1];
            if (span !== undefined) {
                found.push({ target: text.slice(...span), start: span[0], line: lineOf(span[0]) });
            }
        }
    }
    return found.toSorted((left, right) => left.start - right.start);
}

/** A reference's label in the form two spellings of it share. */
function normalLabel(label: string): string {
    return label.trim().replace(/\s+/g, ' ').toLowerCase();
}

/** Each link by reference whose label the text does not define, with its label and line. */
export function undefinedReferences(text: string): { label: string; line: number }[] {
    // a label is read from the text itself, since it can hold a code span
    const visible = withoutCode(text);
    const lineOf = lineCounter(text);
    const defined = new Set([...visible.matchAll(DEFINITION)].map((match) => normalLabel(text.slice(...(match.indices?.[1] ?? [0, 0])))));
    const found: { label: string; line: number }[] = [];
    for (const match of visible.matchAll(REFERENCE)) {
        const [name = '', label = ''] = match.slice(1);
        const start = match.index + 1 + (label === '' ? 0 : name.length + 2);
        const written = normalLabel(text.slice(start, start + (label === '' ? name : label).length));
        if (written !== '' && !defined.has(written)) {
            found.push({ label: written, line: lineOf(match.index) });
        }
    }
    return found;
}

/** The anchor GitHub gives a heading that no earlier heading shares it with. */
export function slug(heading: string): string {
    const text = heading
        .replace(/!?\[([^\]]*)\]\([^)]*\)/g, '$1')
        .split(/(`+[^`]+`+|<[^>]*>|&#?\w+;)/)
        .map((part, index) => {
            if (index % 2 === 0) {
                return part.replace(/(?<![\p{L}\p{N}_])(_+)([^_]+)\1(?![\p{L}\p{N}_])/gu, '$2');
            }
            // a code span keeps its text, and a tag or a character reference adds none
            return part.startsWith('`') ? part : '';
        })
        .join('');
    return text
        .trim()
        .toLowerCase()
        .replace(/[^\p{L}\p{M}\p{N}\p{Pc}\s-]/gu, '')
        .replace(/\s/g, '-');
}

/**
 * Every anchor of a Markdown text: one for each heading written with "#", and each id or name
 * of an HTML element. A heading whose anchor is taken has "-1", "-2" and so on added.
 */
export function anchors(text: string): Set<string> {
    const found = new Set<string>();
    for (const line of withoutBlocks(text).split('\n')) {
        const heading = /^ {0,3}#{1,6}\s+(.*?)(?:\s+#+)?\s*$/.exec(line)?.[1];
        if (heading === undefined) {
            continue;
        }
        const base = slug(heading);
        let anchor = base;
        for (let count = 1; found.has(anchor); count++) {
            anchor = `${base}-${count}`;
        }
        found.add(anchor);
    }
    for (const match of withoutCode(text).matchAll(/<[a-z][a-z0-9]*\s[^>]*?\b(?:id|name)="([^"]+)"/gi)) {
        found.add(match[1] ?? '');
    }
    return found;
}

/** Text with its percent escapes decoded, or as it is when they are malformed. */
function decoded(text: string): string {
    try {
        return decodeURIComponent(text);
    } catch {
        return text;
    }
}

/**
 * Where a target in a document leads, with both paths relative to the repository root. The path
 * has no trailing slash. A target with a scheme, such as a web address, gives null.
 */
export function destination(document: string, target: string): Destination | null {
    if (/^(?:[a-z][a-z0-9+.-]*:|\/\/)/i.test(target)) {
        return null;
    }
    const hash = target.indexOf('#');
    const file = decoded((hash < 0 ? target : target.slice(0, hash)).replace(/\?.*$/, ''));
    const anchor = hash < 0 ? '' : decoded(target.slice(hash + 1));
    if (file === '') {
        return { file: document, anchor };
    }
    return { file: path.posix.join(path.posix.dirname(document), file).replace(/\/$/, ''), anchor };
}
