/**
 * Finding the messages a C++ file logs, and the writing rules that apply to a message alone.
 */

import type { Added } from '../lib/diff.ts';
import { tokens } from '../lib/lexer.ts';
import { type Finding, checkSentence } from './rules.ts';
import { mask, wordCount } from './sentences.ts';

const MAX_WORDS = 25;

/** A call that logs, up to its opening parenthesis: logger_->get()->warn( or setter_.warn( */
const CALL = /(?:->|\.)\s*(?:trace|debug|info|warn|error|critical)\s*\(\s*$/;

// The consequence of a problem told after it, as in "is not found, so it holds zero"
const CONSEQUENCE = /,\s+so\s+(?!that\b)[^,.:;]*/i;
// "is no material" for "is not a material". "There is no material" and "is no longer" are plain.
const NO_NOUN = /(?<!\bthere\s)\b(?:is|are|was|were)\s+no\s+(?!longer\b|more\b|less\b)\w+/i;
// "a face its mesh has not"
const TRAILING_NOT = /\b(?:has|have|had)\s+not(?=\s*(?:[,.:;]|$))/i;

/** A message a file logs. A value put into it reads as {}. */
export interface Message {
    text: string;
    /** The numbers of the lines its literals are on, in order. */
    numbers: number[];
}

/**
 * Return the messages a C++ file logs. A message is the first argument of a logging call: its
 * literals, with {} for whatever is joined between two of them. A call that passes no literal
 * first has no message here.
 */
export function messages(lines: string[]): Message[] {
    const text = lines.join('\n');
    const all = tokens(text);
    const starts: number[] = [];
    let offset = 0;
    for (const line of lines) {
        starts.push(offset);
        offset += line.length + 1;
    }
    let row = 0;
    const lineOf = (at: number): number => {
        while ((starts[row + 1] ?? Infinity) <= at) {
            row += 1;
        }
        return row + 1;
    };

    const found: Message[] = [];
    let current: Message | null = null;
    let depth = 0;
    let code = '';
    const finish = (): void => {
        if (current !== null && current.numbers.length > 0) {
            found.push(current);
        }
        current = null;
    };
    for (const { kind, start, end } of all) {
        const body = text.slice(start, end);
        if (kind === 'comment') {
            continue;
        }
        if (kind === 'literal') {
            if (current === null && CALL.test(code)) {
                current = { text: '', numbers: [] };
                depth = 1;
            } else if (current !== null && code.trim() !== '') {
                current.text += '{}';
            }
            if (current !== null) {
                current.text += body.replace(/^"|"$/g, '').replace(/\\(.)/g, '$1');
                current.numbers.push(lineOf(start));
            }
            code = '';
            continue;
        }
        code += body;
        if (current === null) {
            // a literal joined to a name, as in warn(about + " is ..."), belongs to the call too
            const call = /(?:->|\.)\s*(?:trace|debug|info|warn|error|critical)\s*\(([^;{}]*)$/.exec(code);
            if (call && !/^\s*$/.test(call[1] ?? '')) {
                const nested = nesting(call[1] ?? '');
                if (nested !== null) {
                    current = { text: '', numbers: [] };
                    depth = nested;
                }
            }
            continue;
        }
        const closed = nesting(body, depth);
        if (closed === null) {
            finish();
        } else {
            depth = closed;
        }
    }
    finish();
    return found;
}

/**
 * Return the depth of parentheses after some code that starts at a depth, or null when the first
 * argument of the call at depth 1 ends in it.
 */
function nesting(code: string, from = 1): number | null {
    let depth = from;
    for (const char of code) {
        if (char === '(' || char === '[' || char === '{') {
            depth += 1;
        } else if (char === ')' || char === ']' || char === '}') {
            depth -= 1;
        }
        if (depth === 0 || (depth === 1 && char === ',')) {
            return null;
        }
    }
    return depth;
}

/** Return the findings for the messages of a C++ file that have a literal on an added line. */
export function checkMessages(path: string, lines: string[], added: Added): Finding[] {
    const findings: Finding[] = [];
    for (const { text, numbers } of messages(lines)) {
        if (added !== null && !numbers.some((number) => added.has(number))) {
            continue;
        }
        const excerpt = text.length > 90 ? `${text.slice(0, 87)}...` : text;
        const add = (rule: string, detail: string): void => {
            findings.push({ path, number: numbers[0] ?? 0, rule, detail: `${detail} | ${excerpt}` });
        };
        const words = wordCount(mask(text));
        if (words > MAX_WORDS) {
            add('long-message', `${words} words`);
        }
        for (const [rule, pattern] of [
            ['message-consequence', CONSEQUENCE],
            ['message-negative', NO_NOUN],
            ['message-negative', TRAILING_NOT],
        ] as const) {
            const match = pattern.exec(text);
            if (match) {
                add(rule, match[0].replace(/^,\s*/, ''));
            }
        }
        for (const [rule, detail] of checkSentence(text, mask(text), path, false)) {
            if (rule !== 'long-sentence') {
                add(rule, detail);
            }
        }
    }
    return findings;
}
