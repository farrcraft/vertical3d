/**
 * Write the Homebrew formula that installs a macOS release, from homebrew/vertical3d.rb.in.
 *
 * The release's version comes from the archive's name, vertical3d-<version>-macos-arm64.tar.gz, and
 * the checksum from its content. The formula downloads the archive from the GitHub release of that
 * version.
 *
 * Usage: node scripts/formula.ts <archive> <formula> [--url <url>]
 *
 * --url has the formula download the archive from somewhere else, such as a file:// URL, so that an
 * archive can be installed before it is published. Homebrew may not find the version in such a URL,
 * so the formula then names it.
 *
 * The exit status is 2 when the archive's name is not a release's, the archive cannot be read or an
 * argument is missing, and 0 otherwise.
 */

import { createHash } from 'node:crypto';
import { closeSync, existsSync, openSync, readFileSync, readSync, writeFileSync } from 'node:fs';
import * as path from 'node:path';

import { UsageError, options, runGate } from './lib/cli.ts';
import { GateError } from './lib/git.ts';
import { ROOT } from './lib/tree.ts';

const USAGE = 'usage: node scripts/formula.ts <archive> <formula> [--url <url>]';

const TEMPLATE = path.join(ROOT, 'homebrew', 'vertical3d.rb.in');

const RELEASES = 'https://github.com/farrcraft/vertical3d/releases/download';

/** What a formula installs. */
export interface Release {
    version: string;
    /** The archive's SHA-256, in hexadecimal. */
    sha256: string;
    /** Where the formula downloads the archive from, when that is not the GitHub release. */
    url?: string | undefined;
}

/** The version in the name of a macOS release's archive, or null when the name is not one. */
export function archiveVersion(name: string): string | null {
    return /^vertical3d-(\d+\.\d+\.\d+(?:-[0-9A-Za-z.]+)?)-macos-arm64\.tar\.gz$/.exec(name)?.[1] ?? null;
}

/** The formula of a release. A template without the lines to fill in throws a GateError. */
export function formula(template: string, { version, sha256, url }: Release): string {
    const published = `${RELEASES}/v${version}/vertical3d-${version}-macos-arm64.tar.gz`;
    const lines: ReadonlyArray<readonly [string, string]> = [
        ['  url "@URL@"\n', url === undefined ? `  url "${published}"\n` : `  url "${url}"\n  version "${version}"\n`],
        ['  sha256 "@SHA256@"\n', `  sha256 "${sha256}"\n`],
    ];
    let text = template;
    for (const [line, filled] of lines) {
        if (text.split(line).length !== 2) {
            throw new GateError(`the template holds the line ${line.trim()} other than once`);
        }
        text = text.replace(line, () => filled);
    }
    return text;
}

/** The SHA-256 of a file, in hexadecimal. The file is read in parts, since an archive is large. */
function checksum(file: string): string {
    const hash = createHash('sha256');
    const part = Buffer.alloc(1 << 20);
    const handle = openSync(file, 'r');
    try {
        for (let read = readSync(handle, part); read > 0; read = readSync(handle, part)) {
            hash.update(part.subarray(0, read));
        }
    } finally {
        closeSync(handle);
    }
    return hash.digest('hex');
}

function main(): number {
    const { positionals, values } = options(USAGE, { url: { type: 'string' } }, true);
    const [archive, out] = positionals;
    if (archive === undefined || out === undefined || positionals.length !== 2) {
        throw new UsageError(USAGE);
    }
    const version = archiveVersion(path.basename(archive));
    if (version === null) {
        throw new GateError(`${archive} is not named vertical3d-<version>-macos-arm64.tar.gz`);
    }
    if (!existsSync(archive)) {
        throw new GateError(`there is no ${archive}`);
    }
    // a quote, a backslash or a # would be read as Ruby
    if (values.url !== undefined && !/^[\w:/.%+~@-]+$/.test(values.url)) {
        throw new GateError(`${values.url} holds a character that a formula's URL may not`);
    }
    writeFileSync(out, formula(readFileSync(TEMPLATE, 'utf8'), { version, sha256: checksum(archive), url: values.url }));
    process.stdout.write(`${out} installs ${version}\n`);
    return 0;
}

runGate(import.meta.url, main);
