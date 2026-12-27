/**
 * Delete the versions in vcpkg's NuGet feed that no current set of packages uses, so the feed
 * keeps only what a job can still ask for.
 *
 * vcpkg pushes each package to the feed as a NuGet package named for the port and the triplet,
 * at a version that ends in "-vcpkg" and the package's ABI hash. A new compiler, port or
 * baseline gives a package a new ABI, so its old version is never read again by a job on main.
 *
 * Each job of packages.yml keeps vcpkg's record of what it installed: the status file and the
 * updates after it, under the install's vcpkg directory. Every installed package there carries
 * its ABI. Those ABIs are the ones in use. A version whose ABI is not among them is deleted once
 * it is older than the grace period. A branch that changes the manifest, and a runner image still
 * being rolled out, keep theirs for that long.
 *
 * A set that did not install leaves no record, and its versions would look unused. --keep names the
 * triplets that set is built for, and no version of a package on one of them is deleted.
 *
 * Nothing is deleted when a record holds no package, since an empty set would make every version
 * look unused. A deletion GitHub refuses is reported as a warning, and the run goes on.
 *
 * Usage: node scripts/prunefeed.ts --used <directory> [--days <n>] [--keep <triplets>] [--dry-run]
 *
 *   --used     a directory holding each job's status file and updates, at any depth.
 *   --days     the grace period, in days. 14 when it is not given.
 *   --keep     the triplets whose packages are all kept, separated by commas.
 *              Each is one of the repository's own, in triplets/.
 *   --dry-run  list the versions that would be deleted, and delete nothing.
 *
 * It reads GITHUB_TOKEN, GITHUB_REPOSITORY and GITHUB_REPOSITORY_OWNER, as a workflow's step sets
 * them. The owner is a user, and the token needs the packages: write permission and admin access
 * to each package, which the repository has for the packages its own workflow pushed.
 */

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import * as path from 'node:path';
import process from 'node:process';
import { options, UsageError } from './lib/cli.ts';
import { isEntryPoint } from './lib/entry.ts';

const USAGE = 'usage: node scripts/prunefeed.ts --used <directory> [--days <n>] [--keep <triplets>] [--dry-run]';

/** The repository's own triplets, which every package in the feed is built for. */
const TRIPLETS = path.join(import.meta.dirname, '..', 'triplets');

/** GitHub's REST API, the most items one page of a listing holds, and a day in milliseconds. */
const API = 'https://api.github.com';
const PAGE = 100;

/** The most requests sent to GitHub at once. */
const BATCH = 8;
const DAY = 24 * 60 * 60 * 1000;

/** The grace period when --days is not given. */
const DEFAULT_DAYS = 14;

/** One version of a package in the feed, as GitHub lists it. */
export interface Version {
    id: number;
    name: string;
    created_at: string;
    updated_at: string;
}

/** One NuGet package in the feed: its name, and the repository it is linked to. */
export interface Package {
    name: string;
    repository: string | undefined;
}

/**
 * The ABIs of the packages installed, from vcpkg's status file and the updates written after it,
 * in order. Each paragraph records a package or one of its features on a triplet, and a later
 * paragraph for the same one replaces an earlier. A feature's paragraph has no ABI, and a package
 * that was removed is no longer installed.
 */
export function installedAbis(records: readonly string[]): Set<string> {
    const latest = new Map<string, Map<string, string>>();
    for (const text of records) {
        for (const paragraph of text.replaceAll('\r\n', '\n').split(/\n\s*\n/u)) {
            const fields = new Map<string, string>();
            for (const line of paragraph.split('\n')) {
                const colon = line.indexOf(':');
                if (colon > 0 && !line.startsWith(' ')) {
                    fields.set(line.slice(0, colon), line.slice(colon + 1).trim());
                }
            }
            const name = fields.get('Package');
            if (name !== undefined) {
                latest.set(`${name}|${fields.get('Feature') ?? ''}|${fields.get('Architecture') ?? ''}`, fields);
            }
        }
    }
    const abis = new Set<string>();
    for (const fields of latest.values()) {
        const abi = fields.get('Abi');
        if (abi !== undefined && fields.get('Status') === 'install ok installed') {
            abis.add(abi.toLowerCase());
        }
    }
    return abis;
}

/** The ABI a version of a package names, or nothing when the version is not one vcpkg pushed. */
export function abiOf(version: string): string | undefined {
    return /-vcpkg([0-9a-f]{64})$/iu.exec(version)?.[1]?.toLowerCase();
}

/**
 * The triplet a package in the feed is built for. vcpkg names the package for the port and the
 * triplet, with "_" between them.
 */
export function tripletOf(name: string): string | undefined {
    const underscore = name.lastIndexOf('_');
    return underscore < 0 ? undefined : name.slice(underscore + 1).toLowerCase();
}

/** Whether a package is built for one of the triplets whose packages are all kept. */
export function isKept(name: string, keep: ReadonlySet<string>): boolean {
    const triplet = tripletOf(name);
    return triplet !== undefined && keep.has(triplet);
}

/**
 * The versions to delete: each that names an ABI no set uses and that is older than the grace
 * period. A version vcpkg did not push is left alone. Its age is taken from the later of its
 * creation and its last update.
 */
export function unused(versions: readonly Version[], used: ReadonlySet<string>, now: number, days: number): Version[] {
    return versions.filter((version) => {
        const abi = abiOf(version.name);
        if (abi === undefined || used.has(abi)) {
            return false;
        }
        const touched = Math.max(Date.parse(version.created_at), Date.parse(version.updated_at));
        return Number.isFinite(touched) && now - touched > days * DAY;
    });
}

/** Every directory that holds a status file, at any depth below a directory, that one included. */
function recordDirectories(root: string): string[] {
    if (existsSync(path.join(root, 'status'))) {
        return [root];
    }
    const found: string[] = [];
    for (const entry of readdirSync(root, { withFileTypes: true })) {
        if (!entry.isDirectory()) {
            continue;
        }
        found.push(...recordDirectories(path.join(root, entry.name)));
    }
    return found;
}

/** One install's record: its status file, then each update in the order vcpkg wrote them. */
function installRecord(directory: string): string[] {
    const updates = path.join(directory, 'updates');
    const names = existsSync(updates) ? readdirSync(updates).toSorted() : [];
    return [readFileSync(path.join(directory, 'status'), 'utf8'), ...names.map((name) => readFileSync(path.join(updates, name), 'utf8'))];
}

/** The headers of a request to GitHub's API with a token. */
function headers(token: string): Record<string, string> {
    return { Accept: 'application/vnd.github+json', Authorization: `Bearer ${token}`, 'X-GitHub-Api-Version': '2022-11-28' };
}

/** Every item of a paged listing, from a page on. */
async function listing(url: string, token: string, page = 1): Promise<unknown[]> {
    const separator = url.includes('?') ? '&' : '?';
    const response = await fetch(`${url}${separator}per_page=${PAGE}&page=${page}`, { headers: headers(token) });
    if (!response.ok) {
        throw new Error(`${url} gave ${response.status}`);
    }
    const body: unknown = await response.json();
    if (!Array.isArray(body)) {
        throw new Error(`${url} did not list items`);
    }
    return body.length < PAGE ? body : [...body, ...(await listing(url, token, page + 1))];
}

/** The results of work on each item, a batch at a time, so GitHub never has many at once. */
async function inBatches<T, R>(items: readonly T[], size: number, work: (item: T) => Promise<R>): Promise<R[]> {
    if (items.length === 0) {
        return [];
    }
    const done = await Promise.all(items.slice(0, size).map(work));
    return [...done, ...(await inBatches(items.slice(size), size, work))];
}

/** Whether a value is a package as GitHub lists it. */
function isPackage(value: unknown): value is { name: string; repository?: { full_name?: unknown } | null } {
    return typeof value === 'object' && value !== null && 'name' in value && typeof value.name === 'string';
}

/** Whether a value is a version as GitHub lists it. */
export function isVersion(value: unknown): value is Version {
    return (
        typeof value === 'object' &&
        value !== null &&
        'id' in value &&
        typeof value.id === 'number' &&
        'name' in value &&
        typeof value.name === 'string' &&
        'created_at' in value &&
        typeof value.created_at === 'string' &&
        'updated_at' in value &&
        typeof value.updated_at === 'string'
    );
}

/** The NuGet packages of an owner that are linked to a repository. */
async function packages(owner: string, repository: string, token: string): Promise<Package[]> {
    const items = await listing(`${API}/users/${owner}/packages?package_type=nuget`, token);
    return items
        .filter(isPackage)
        .map((item) => ({
            name: item.name,
            repository: typeof item.repository?.full_name === 'string' ? item.repository.full_name : undefined,
        }))
        .filter((item) => item.repository === repository);
}

/**
 * Delete versions of a package, and say what GitHub did. GitHub refuses to delete a package's
 * last version, so when every version goes the package itself is deleted.
 */
async function remove(owner: string, name: string, stale: readonly Version[], all: number, token: string): Promise<number> {
    const base = `${API}/users/${owner}/packages/nuget/${encodeURIComponent(name)}`;
    if (stale.length === all) {
        const response = await fetch(base, { method: 'DELETE', headers: headers(token) });
        console.log(response.ok ? `deleted ${name}, all ${all} versions` : `::warning::could not delete ${name}: ${response.status}`);
        return response.ok ? all : 0;
    }
    const results = await inBatches(stale, BATCH, async (version): Promise<number> => {
        const response = await fetch(`${base}/versions/${version.id}`, { method: 'DELETE', headers: headers(token) });
        console.log(
            response.ok ? `deleted ${name} ${version.name}` : `::warning::could not delete ${name} ${version.name}: ${response.status}`,
        );
        return response.ok ? 1 : 0;
    });
    return results.reduce((sum, one) => sum + one, 0);
}

async function main(): Promise<number> {
    const { values } = options(USAGE, {
        used: { type: 'string' },
        days: { type: 'string' },
        keep: { type: 'string' },
        'dry-run': { type: 'boolean' },
    });
    const token = process.env['GITHUB_TOKEN'];
    const repository = process.env['GITHUB_REPOSITORY'];
    const owner = process.env['GITHUB_REPOSITORY_OWNER'];
    const days = values.days === undefined ? DEFAULT_DAYS : Number(values.days);
    if (!values.used || !token || !repository || !owner || !Number.isInteger(days) || days < 1) {
        console.error(USAGE);
        console.error('GITHUB_TOKEN, GITHUB_REPOSITORY and GITHUB_REPOSITORY_OWNER must be set, and --days is a whole number of days');
        return 2;
    }

    const keep = new Set((values.keep ?? '').split(',').filter((triplet) => triplet !== ''));
    for (const triplet of keep) {
        if (!existsSync(path.join(TRIPLETS, `${triplet}.cmake`))) {
            console.error(`${triplet} is not a triplet in triplets/, so its packages cannot be kept`);
            return 2;
        }
    }

    const directories = recordDirectories(values.used);
    if (directories.length === 0) {
        console.error(`no status file under ${values.used}, so nothing is known to be in use`);
        return 1;
    }
    const used = new Set<string>();
    for (const directory of directories) {
        const abis = installedAbis(installRecord(directory));
        if (abis.size === 0) {
            console.error(`${directory} records no installed package, so nothing is known to be in use`);
            return 1;
        }
        console.log(`${directory}: ${abis.size} packages`);
        abis.forEach((abi) => used.add(abi));
    }

    const now = Date.now();
    const dryRun = values['dry-run'] === true;
    const listed = await packages(owner, repository, token);
    const checked = listed.filter(({ name }) => !isKept(name, keep));
    if (keep.size > 0) {
        console.log(`${listed.length - checked.length} packages kept on ${[...keep].join(', ')}`);
    }
    const results = await inBatches(checked, BATCH, async ({ name }) => {
        const versions = (
            await listing(`${API}/users/${owner}/packages/nuget/${encodeURIComponent(name)}/versions?state=active`, token)
        ).filter(isVersion);
        const stale = unused(versions, used, now, days);
        if (dryRun) {
            stale.forEach((version) => console.log(`would delete ${name} ${version.name}`));
            return { stale: stale.length, deleted: 0 };
        }
        return { stale: stale.length, deleted: stale.length === 0 ? 0 : await remove(owner, name, stale, versions.length, token) };
    });
    const total = results.reduce((sum, one) => sum + one.stale, 0);
    const deleted = results.reduce((sum, one) => sum + one.deleted, 0);
    console.log(dryRun ? `${total} versions unused for ${days} days` : `${deleted} of ${total} versions unused for ${days} days deleted`);
    return 0;
}

// an option it does not take ends the run with its usage and status 2, as a gate's does
if (isEntryPoint(import.meta.url)) {
    try {
        process.exitCode = await main();
    } catch (error) {
        if (!(error instanceof UsageError)) {
            throw error;
        }
        process.stderr.write(`${error.message}\n`);
        process.exitCode = 2;
    }
}
