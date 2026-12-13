/**
 * Keep a cache entry of vcpkg archives that holds only what one job adds to another job's entry,
 * or only what one install used.
 *
 * The jobs that build a GPU back end install the packages of a broader job, and a few more that
 * their feature adds. Each such job restores the broader job's entry, the base, and an entry of
 * its own, the delta, which holds only the archives the base lacks. A delta is a few archives
 * where a whole copy of the base would be hundreds of megabytes, and the repository's cache is
 * shared by every job.
 *
 * vcpkg's binary cache keeps each archive at <first two characters of its ABI>/<ABI>.zip. An
 * archive is named here by its ABI.
 *
 * Usage: node scripts/vcpkgdelta.ts merge --cache <dir> --delta <dir> [--list <file>]
 *        node scripts/vcpkgdelta.ts stage --cache <dir> --delta <dir> --list <file> --status <file>
 *        node scripts/vcpkgdelta.ts keep --cache <dir> --status <file>
 *
 *   merge   run after both restores. Writes the ABI of each archive the base brought to --list,
 *           one to a line, then copies the delta's archives into the binary cache. It makes the
 *           binary cache directory when neither restore brought one, since vcpkg refuses a
 *           VCPKG_DEFAULT_BINARY_CACHE that is not a directory.
 *   stage   run after the install. Puts into the delta directory each archive the install used
 *           that the base did not bring, and no other. The install's use is read from vcpkg's
 *           status file, --status. When the set differs from what the delta held, it writes
 *           changed=true to GITHUB_OUTPUT, and changed=false otherwise, so the job saves the delta
 *           only when it changed.
 *   keep    run after an install that succeeded. Deletes each archive in the binary cache that
 *           the install did not use, as read from vcpkg's status file, --status. A job that
 *           restores an entry saved for other ports or another image then saves only the
 *           archives its own packages use.
 *
 * With no base, every archive the install used goes into the delta. The next run that restores
 * a base stages a smaller delta and saves it.
 */

import * as fs from 'node:fs';
import * as path from 'node:path';
import process from 'node:process';
import { options, UsageError } from './lib/cli.ts';
import { isEntryPoint } from './lib/entry.ts';

const USAGE =
    'usage: node scripts/vcpkgdelta.ts merge --cache <dir> --delta <dir> [--list <file>]\n' +
    '       node scripts/vcpkgdelta.ts stage --cache <dir> --delta <dir> --list <file> --status <file>\n' +
    '       node scripts/vcpkgdelta.ts keep --cache <dir> --status <file>';

/** The ABI of each archive under a binary cache directory, by ABI, with the archive's path. */
export function archives(directory: string): Map<string, string> {
    const found = new Map<string, string>();
    if (!fs.existsSync(directory)) {
        return found;
    }
    for (const entry of fs.readdirSync(directory, { recursive: true, withFileTypes: true })) {
        if (entry.isFile() && entry.name.endsWith('.zip')) {
            found.set(entry.name.slice(0, -'.zip'.length), path.join(entry.parentPath, entry.name));
        }
    }
    return found;
}

/** The ABI of each package vcpkg's status file names as installed. */
export function installed(status: string): Set<string> {
    const used = new Set<string>();
    for (const paragraph of status.split(/\r?\n\r?\n/u)) {
        const abi = /^Abi: ([0-9a-f]+)$/mu.exec(paragraph);
        if (abi?.[1] && /^Status: install ok installed$/mu.test(paragraph)) {
            used.add(abi[1]);
        }
    }
    return used;
}

/** The ABIs the delta holds: those the install used and the cache has, that the base lacks. */
export function delta(used: ReadonlySet<string>, present: ReadonlySet<string>, base: ReadonlySet<string>): Set<string> {
    return new Set([...used].filter((abi) => present.has(abi) && !base.has(abi)));
}

/** Whether two sets hold the same members. */
export function same(left: ReadonlySet<string>, right: ReadonlySet<string>): boolean {
    return left.size === right.size && [...left].every((member) => right.has(member));
}

/** Copy an archive to its place under a binary cache directory, unless one is there. */
function place(directory: string, abi: string, from: string): void {
    const to = path.join(directory, abi.slice(0, 2), `${abi}.zip`);
    if (!fs.existsSync(to)) {
        fs.mkdirSync(path.dirname(to), { recursive: true });
        fs.copyFileSync(from, to);
    }
}

function merge(cache: string, deltaDirectory: string, list: string | undefined): void {
    const base = archives(cache);
    if (list) {
        fs.writeFileSync(
            list,
            [...base.keys()]
                .toSorted()
                .map((abi) => `${abi}\n`)
                .join(''),
        );
    }
    fs.mkdirSync(cache, { recursive: true });
    const own = archives(deltaDirectory);
    for (const [abi, from] of own) {
        place(cache, abi, from);
    }
    console.log(`${base.size} archives from the base, ${own.size} from the delta`);
}

function stage(cache: string, deltaDirectory: string, list: string, status: string): void {
    const present = archives(cache);
    const base = new Set(fs.readFileSync(list, 'utf8').split(/\r?\n/u).filter(Boolean));
    const used = installed(fs.readFileSync(status, 'utf8'));
    if (used.size === 0) {
        throw new Error(`${status} names no installed package`);
    }
    const wanted = delta(used, new Set(present.keys()), base);
    const changed = !same(wanted, new Set(archives(deltaDirectory).keys()));
    if (changed) {
        fs.rmSync(deltaDirectory, { recursive: true, force: true });
        for (const abi of wanted) {
            const from = present.get(abi);
            if (from) {
                place(deltaDirectory, abi, from);
            }
        }
    }
    console.log(`${used.size} packages installed, ${wanted.size} not in the base, delta ${changed ? 'changed' : 'unchanged'}`);
    const output = process.env['GITHUB_OUTPUT'];
    if (output) {
        fs.appendFileSync(output, `changed=${String(changed)}\n`);
    }
}

function keep(cache: string, status: string): void {
    const used = installed(fs.readFileSync(status, 'utf8'));
    if (used.size === 0) {
        throw new Error(`${status} names no installed package`);
    }
    let removed = 0;
    for (const [abi, file] of archives(cache)) {
        if (!used.has(abi)) {
            fs.rmSync(file);
            removed += 1;
        }
    }
    console.log(`${used.size} packages installed, ${removed} archives they do not use deleted`);
}

function main(): number {
    const { values, positionals } = options(
        USAGE,
        { cache: { type: 'string' }, delta: { type: 'string' }, list: { type: 'string' }, status: { type: 'string' } },
        true,
    );
    const [command] = positionals;
    if (command === 'merge' && values.cache && values.delta && positionals.length === 1) {
        merge(values.cache, values.delta, values.list);
        return 0;
    }
    if (command === 'stage' && values.cache && values.delta && values.list && values.status && positionals.length === 1) {
        stage(values.cache, values.delta, values.list, values.status);
        return 0;
    }
    if (command === 'keep' && values.cache && values.status && positionals.length === 1) {
        keep(values.cache, values.status);
        return 0;
    }
    console.error(USAGE);
    return 2;
}

// an option it does not take ends the run with its usage and status 2, as a gate's does
if (isEntryPoint(import.meta.url)) {
    try {
        process.exitCode = main();
    } catch (error) {
        if (!(error instanceof UsageError)) {
            throw error;
        }
        process.stderr.write(`${error.message}\n`);
        process.exitCode = 2;
    }
}
