/**
 * The files the link rule reads, and the paths it reports them by.
 */

import { readFileSync, statSync } from 'node:fs';
import * as path from 'node:path';

export const SOURCE_SUFFIXES = ['.h', '.hpp', '.inl', '.c', '.cpp', '.cxx'];
export const HEADER_SUFFIXES = ['.h', '.hpp', '.inl'];

/** A path relative to a root, with forward slashes. */
export function rel(root: string, p: string): string {
    return path.relative(root, p).split(path.sep).join('/');
}

export function read(p: string): string {
    return readFileSync(p, 'utf-8').replace(/^﻿/, '');
}

// The answer for each path asked about. The tree does not change while the rule runs, and most
// includes, such as a standard header, are looked for again from every file that names them.
const files = new Map<string, boolean>();

export function isFile(p: string): boolean {
    let found = files.get(p);
    if (found === undefined) {
        found = statSync(p, { throwIfNoEntry: false })?.isFile() ?? false;
        files.set(p, found);
    }
    return found;
}

export function endsWithAny(name: string, suffixes: string[]): boolean {
    return suffixes.some((s) => name.endsWith(s));
}
