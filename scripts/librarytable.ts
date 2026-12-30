/**
 * Check the two tables of libraries in docs/api/README.md against the manifest in
 * cmake/v3dApiLibraries.cmake.
 *
 * The manifest's V3D_API_LIBRARIES names every api library, and V3D_API_<name>_PATH the
 * directory under api/ that holds it. The table under the "## The libraries" heading has a row
 * for each, whose first cell links the library's name to that directory. The check reports a
 * library with no row, a row for a name that is not a library, and a library with two rows. It
 * also reports a row that links somewhere other than its library's directory, and rows out of the
 * manifest's order.
 *
 * The table under the "## How they depend on each other" heading has a row for each library too.
 * Its second cell names the api libraries the manifest's V3D_API_<name>_REQUIRES lists, or says
 * "none". Its third names the packages V3D_API_<name>_PACKAGES lists, by the names PACKAGE_NAMES
 * gives them, or says "(Boost only)". The check reports a library with no row or two rows, a row
 * for no library, and a cell that names more or less than the manifest. The rows are in the
 * order of the layers, so each row comes after the rows of the libraries it links, and a row
 * above one of its own is reported. A package the manifest names and PACKAGE_NAMES does not is
 * reported against this file.
 *
 * Usage: node scripts/librarytable.ts
 */

import { readFileSync } from 'node:fs';
import * as path from 'node:path';

import { type Finding, options, report, runGate } from './lib/cli.ts';
import { ROOT } from './lib/tree.ts';
const MANIFEST = 'cmake/v3dApiLibraries.cmake';
const TABLE = 'docs/api/README.md';
const HEADING = '## The libraries';
const DEPENDENCIES = '## How they depend on each other';
const GATE = 'scripts/librarytable.ts';

/**
 * The name the dependency table gives each package the manifest names. A reader knows a package
 * by its project's name, and the manifest names it as find_package does.
 */
export const PACKAGE_NAMES: ReadonlyMap<string, string> = new Map([
    ['CDT', 'CDT'],
    ['cgltf', 'cgltf'],
    ['EnTT', 'EnTT'],
    ['Freetype', 'FreeType'],
    ['glm', 'glm'],
    ['harfbuzz', 'HarfBuzz'],
    ['ICU', 'ICU'],
    ['JPEG', 'libjpeg'],
    ['MaterialX', 'MaterialX'],
    ['NanoSVG', 'NanoSVG'],
    ['PNG', 'libpng'],
    ['OpenColorIO', 'OpenColorIO'],
    ['OpenImageIO', 'OpenImageIO'],
    ['pxr', 'OpenUSD'],
    ['qjs', 'QuickJS-ng'],
    ['SDL3', 'SDL3'],
    ['SDL3_mixer', 'SDL3_mixer'],
    ['spdlog', 'spdlog'],
    ['thorvg', 'ThorVG'],
    ['unofficial-sqlite3', 'SQLite'],
    ['Vulkan', 'Vulkan'],
    ['VulkanMemoryAllocator', 'VulkanMemoryAllocator'],
    ['ZLIB', 'zlib'],
]);

/**
 * One api library: its name after v3dlib_, its directory under api/, the api libraries it links
 * and the packages it names.
 */
export interface Library {
    name: string;
    directory: string;
    requires: string[];
    packages: string[];
}

/** One row of the dependency table: its library, the two cells as lists of names, and its line. */
export interface DependencyRow {
    name: string;
    requires: string[];
    packages: string[];
    line: number;
}

/** One row of the table: the name in its first cell, where that links, its text, and its line. */
export interface Row {
    name: string;
    link: string;
    text: string;
    line: number;
}

/** Every library the manifest names, in its order, with the directory it is in. */
export function manifestLibraries(cmake: string): Library[] {
    const code = cmake
        .split(/\r?\n/)
        .map((line) => line.replace(/#.*$/, ''))
        .join('\n');
    const list = /set\(\s*V3D_API_LIBRARIES\b([^)]*)\)/.exec(code);
    if (list === null) {
        return [];
    }
    const names = (list[1] ?? '').split(/\s+/).filter((name) => name !== '');
    const words = (field: string): string[] => {
        const set = new RegExp(`set\\(\\s*${field}\\b([^)]*)\\)`).exec(code);
        return (set?.[1] ?? '').split(/\s+/).filter((word) => word !== '');
    };
    return names.map((name) => {
        const set = new RegExp(`set\\(\\s*V3D_API_${name}_PATH\\s+"([^"]*)"\\s*\\)`).exec(code);
        return {
            name,
            directory: set?.[1] ?? '',
            requires: words(`V3D_API_${name}_REQUIRES`),
            packages: words(`V3D_API_${name}_PACKAGES`),
        };
    });
}

/** The lines after a heading up to the next heading, each with its line number. */
function section(markdown: string, heading: string): { text: string; line: number }[] {
    const lines = markdown.split(/\r?\n/);
    const start = lines.findIndex((line) => line.trim() === heading);
    if (start < 0) {
        return [];
    }
    const found: { text: string; line: number }[] = [];
    for (let index = start + 1; index < lines.length; index++) {
        const text = lines[index] ?? '';
        if (text.startsWith('#')) {
            break;
        }
        found.push({ text, line: index + 1 });
    }
    return found;
}

/** The rows of the table of libraries, up to the next heading. */
export function tableRows(markdown: string): Row[] {
    const rows: Row[] = [];
    for (const { text, line } of section(markdown, HEADING)) {
        const cell = /^\|\s*\[`([^`]+)`\]\(([^)]*)\)\s*\|\s*(.*?)\s*\|?\s*$/.exec(text);
        if (cell !== null) {
            rows.push({ name: cell[1] ?? '', link: cell[2] ?? '', text: cell[3] ?? '', line });
        }
    }
    return rows;
}

/** The names a cell lists, with bold dropped, and none for the word that says there are none. */
function cellNames(cell: string, none: string): string[] {
    const text = cell.replaceAll('**', '').trim();
    if (text === none) {
        return [];
    }
    return text.split(',').map((name) => name.trim());
}

/** The rows of the dependency table, up to the next heading. */
export function dependencyRows(markdown: string): DependencyRow[] {
    const rows: DependencyRow[] = [];
    for (const { text, line } of section(markdown, DEPENDENCIES)) {
        const cell = /^\|\s*`([^`]+)`\s*\|([^|]*)\|([^|]*)\|\s*$/.exec(text);
        if (cell !== null) {
            rows.push({
                name: cell[1] ?? '',
                requires: cellNames(cell[2] ?? '', 'none'),
                packages: cellNames(cell[3] ?? '', '(Boost only)'),
                line,
            });
        }
    }
    return rows;
}

/** What one list has that the other lacks, each in the order its own list gives. */
function difference(wanted: readonly string[], found: readonly string[]): { missing: string[]; extra: string[] } {
    return {
        missing: wanted.filter((name) => !found.includes(name)),
        extra: found.filter((name) => !wanted.includes(name)),
    };
}

/** What is wrong with the dependency table, one finding a problem. */
export function dependencyProblems(libraries: Library[], rows: DependencyRow[]): Finding[] {
    const found: Finding[] = [];
    const add = (line: number | null, rule: string, message: string): void => {
        found.push({ path: TABLE, line, rule, message });
    };
    for (const library of libraries) {
        for (const unnamed of library.packages.filter((name) => !PACKAGE_NAMES.has(name))) {
            found.push({
                path: GATE,
                line: null,
                rule: 'unnamed-package',
                message: `PACKAGE_NAMES has no name for ${unnamed}, which ${library.name} names`,
            });
        }
    }
    const known = new Map(libraries.map((library) => [library.name, library]));
    const above = new Set<string>();
    for (const row of rows) {
        const library = known.get(row.name);
        if (library === undefined) {
            add(row.line, 'unknown-dependency-row', `${row.name} is not a library ${MANIFEST} names`);
            continue;
        }
        if (above.has(row.name)) {
            add(row.line, 'second-dependency-row', `${row.name} has a row already`);
            continue;
        }
        const links = difference(library.requires, row.requires);
        if (links.missing.length > 0 || links.extra.length > 0) {
            add(
                row.line,
                'wrong-links',
                `${row.name} links ${library.requires.join(', ') || 'none'} in the manifest, and the row says ${row.requires.join(', ') || 'none'}`,
            );
        }
        const wanted = library.packages.map((name) => PACKAGE_NAMES.get(name) ?? name);
        const packages = difference(wanted, row.packages);
        if (packages.missing.length > 0 || packages.extra.length > 0) {
            add(
                row.line,
                'wrong-packages',
                `${row.name} names ${wanted.join(', ') || '(Boost only)'} in the manifest, and the row says ${row.packages.join(', ') || '(Boost only)'}`,
            );
        }
        for (const linked of library.requires.filter((name) => known.has(name) && !above.has(name))) {
            add(row.line, 'linked-below', `${row.name} links ${linked}, whose row is not above it`);
        }
        above.add(row.name);
    }
    for (const library of libraries) {
        if (!above.has(library.name)) {
            add(null, 'missing-dependency-row', `${library.name} has no row in the dependency table`);
        }
    }
    return found;
}

/** What is wrong with the table, one finding a problem. */
export function problems(libraries: Library[], rows: Row[]): Finding[] {
    const found: Finding[] = [];
    const add = (line: number | null, rule: string, message: string): void => {
        found.push({ path: TABLE, line, rule, message });
    };
    if (libraries.length === 0) {
        return [{ path: MANIFEST, line: null, rule: 'no-libraries', message: 'names no libraries in V3D_API_LIBRARIES' }];
    }
    const known = new Map(libraries.map((library) => [library.name, library]));
    const seen = new Set<string>();
    for (const row of rows) {
        const library = known.get(row.name);
        if (library === undefined) {
            add(row.line, 'unknown-row', `${row.name} is not a library ${MANIFEST} names`);
            continue;
        }
        if (seen.has(row.name)) {
            add(row.line, 'second-row', `${row.name} has a row already`);
            continue;
        }
        seen.add(row.name);
        const wanted = `../../api/${library.directory}/`;
        if (row.link !== wanted) {
            add(row.line, 'wrong-link', `${row.name} links ${row.link}, and its directory is ${wanted}`);
        }
    }
    for (const library of libraries) {
        if (!seen.has(library.name)) {
            add(null, 'missing-row', `${library.name} has no row`);
        }
    }
    // the order is checked only once the rows and the libraries are the same set, so a missing
    // or extra row is not reported a second time as a row out of place
    if (found.length === 0) {
        const order = libraries.map((library) => library.name);
        rows.forEach((row, index) => {
            if (row.name !== order[index]) {
                add(row.line, 'out-of-order', `${row.name} is out of order, and the manifest has ${order[index]} here`);
            }
        });
    }
    return found;
}

function main(): number {
    // the check takes no arguments, so an option meant for it is refused rather than ignored
    options('usage: node scripts/librarytable.ts', {});
    const libraries = manifestLibraries(readFileSync(path.join(ROOT, MANIFEST), 'utf8'));
    const markdown = readFileSync(path.join(ROOT, TABLE), 'utf8');
    return report(
        [...problems(libraries, tableRows(markdown)), ...dependencyProblems(libraries, dependencyRows(markdown))],
        `breaks a table of libraries in ${TABLE}. Give each library in ${MANIFEST} one row in each table: the libraries in the manifest's order, and the dependencies as the manifest states them, below the rows of what each links.`,
    );
}

runGate(import.meta.url, main);
