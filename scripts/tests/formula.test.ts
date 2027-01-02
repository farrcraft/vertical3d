/**
 * Tests for scripts/formula.ts, which writes the Homebrew formula of a macOS release, and for
 * scripts/tap.ts, which pushes it to a tap. The taps here are bare repositories on this machine.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { chmodSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';
import process from 'node:process';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { archiveVersion, formula } from '../formula.ts';
import { git } from '../lib/git.ts';
import { formulaVersion, later } from '../tap.ts';

const TEMPLATE = readFileSync(new URL('../../homebrew/vertical3d.rb.in', import.meta.url), 'utf8');

const SHA = 'a'.repeat(64);

/** The published URL of a version's archive. */
function published(version: string): string {
    return `https://github.com/farrcraft/vertical3d/releases/download/v${version}/vertical3d-${version}-macos-arm64.tar.gz`;
}

/** Runs a script of scripts/ on the arguments. */
function run(script: string, ...args: string[]) {
    return spawnSync(process.execPath, [fileURLToPath(new URL(`../${script}`, import.meta.url)), ...args], { encoding: 'utf8' });
}

/** Runs a test in a directory of its own, which is removed afterwards. */
function within(body: (directory: string) => void): void {
    const directory = mkdtempSync(path.join(tmpdir(), 'v3d-formula-'));
    try {
        body(directory);
    } finally {
        rmSync(directory, { recursive: true, force: true });
    }
}

/** A tap with a README and no formula, as a bare repository, and a function that reads it. */
function tap(directory: string) {
    const bare = path.join(directory, 'tap.git');
    const seed = path.join(directory, 'seed');
    mkdirSync(seed);
    git(['init', '--quiet', '--bare', '--initial-branch=main', bare], directory);
    git(['init', '--quiet', '--initial-branch=main', seed], directory);
    writeFileSync(path.join(seed, 'README.md'), 'a tap\n');
    git(['add', 'README.md'], seed);
    git(['-c', 'user.name=a', '-c', 'user.email=a@b', 'commit', '--quiet', '--message', 'first'], seed);
    git(['push', '--quiet', bare, 'HEAD:main'], seed);
    return { bare, read: (...args: string[]) => git(args, bare) };
}

/** Writes the formula of a version where a tap's formula is read from, and returns its path. */
function written(directory: string, version: string, sha256 = SHA): string {
    const file = path.join(directory, 'vertical3d.rb');
    writeFileSync(file, formula(TEMPLATE, { version, sha256 }));
    return file;
}

test('formula takes the version from the name of a macOS archive alone', () => {
    assert.equal(archiveVersion('vertical3d-0.5.0-macos-arm64.tar.gz'), '0.5.0');
    assert.equal(archiveVersion('vertical3d-0.5.0-rc.1-macos-arm64.tar.gz'), '0.5.0-rc.1');
    assert.equal(archiveVersion('vertical3d-0.5.0-dev-macos-arm64.tar.gz'), '0.5.0-dev');
    for (const name of ['vertical3d-0.5-macos-arm64.tar.gz', 'vertical3d-0.5.0-windows-x64.zip', 'vertical3d-0.5.0";-macos-arm64.tar.gz']) {
        assert.equal(archiveVersion(name), null, name);
    }
});

test('formula fills in the URL and the checksum, and names no version the URL gives', () => {
    const text = formula(TEMPLATE, { version: '0.5.0', sha256: SHA });
    assert.ok(text.includes(`  url "${published('0.5.0')}"\n  sha256 "${SHA}"\n`));
    assert.doesNotMatch(text, /@[A-Z0-9]+@/);
    assert.doesNotMatch(text, /^ {2}version /m);
});

test('formula names the version beside a URL of its own', () => {
    const text = formula(TEMPLATE, { version: '0.5.0-dev', sha256: SHA, url: 'file:///tmp/a.tar.gz' });
    assert.ok(text.includes(`  url "file:///tmp/a.tar.gz"\n  version "0.5.0-dev"\n  sha256 "${SHA}"\n`));
});

test('formula refuses a template without the lines it fills in', () => {
    assert.throws(() => formula('class Vertical3d < Formula\nend\n', { version: '0.5.0', sha256: SHA }), /other than once/);
});

test('formula run on an archive writes its checksum, and exits with status 2 for what is no release', () => {
    within((directory) => {
        const archive = path.join(directory, 'vertical3d-0.5.0-macos-arm64.tar.gz');
        const out = path.join(directory, 'vertical3d.rb');
        // longer than the part the script reads at a time
        const content = Buffer.alloc((1 << 20) + 7, 'bundle');
        writeFileSync(archive, content);
        assert.equal(run('formula.ts', archive, out).status, 0);
        assert.ok(readFileSync(out, 'utf8').includes(createHash('sha256').update(content).digest('hex')));

        rmSync(out);
        assert.equal(run('formula.ts', archive).status, 2);
        assert.equal(run('formula.ts', path.join(directory, 'bundles.tar.gz'), out).status, 2);
        assert.equal(run('formula.ts', path.join(directory, 'vertical3d-0.6.0-macos-arm64.tar.gz'), out).status, 2);
        assert.equal(run('formula.ts', archive, out, '--url', 'file:///tmp/"#{1}').status, 2);
        assert.ok(!existsSync(out));
    });
});

test('tap reads the version of a formula, and orders versions by number', () => {
    assert.equal(formulaVersion(formula(TEMPLATE, { version: '0.5.0', sha256: SHA })), '0.5.0');
    assert.equal(formulaVersion('class Vertical3d < Formula\nend\n'), null);
    assert.ok(later('0.10.0', '0.9.9'));
    assert.ok(later('1.0.0', '0.10.0'));
    assert.ok(!later('0.5.0', '0.5.0'));
    assert.ok(!later('0.4.9', '0.5.0'));
});

test('tap pushes a new formula, then the next version, each as a commit of that file alone', () => {
    within((directory) => {
        const { bare, read } = tap(directory);
        for (const version of ['0.5.0', '0.5.1']) {
            const file = written(directory, version);
            const done = run('tap.ts', file, bare);
            assert.equal(done.status, 0, done.stderr);
            assert.equal(read('show', 'main:Formula/vertical3d.rb'), readFileSync(file, 'utf8'));
            assert.equal(read('log', '-1', '--format=%s', 'main').trim(), `vertical3d ${version}`);
            assert.equal(read('show', '--name-only', '--format=', 'main').trim(), 'Formula/vertical3d.rb');
        }
        assert.equal(read('rev-list', '--count', 'main').trim(), '3');
    });
});

test('tap pushes nothing when the tap holds the formula already, or a later version', () => {
    within((directory) => {
        const { bare, read } = tap(directory);
        assert.equal(run('tap.ts', written(directory, '0.10.0'), bare).status, 0);
        const tip = read('rev-parse', 'main');

        const again = run('tap.ts', written(directory, '0.10.0'), bare);
        assert.equal(again.status, 0);
        assert.match(again.stdout, /already/);

        const earlier = run('tap.ts', written(directory, '0.9.1'), bare);
        assert.equal(earlier.status, 0);
        assert.match(earlier.stdout, /0\.10\.0, which is later than 0\.9\.1/);
        assert.equal(read('rev-parse', 'main'), tip);
    });
});

test('tap corrects the formula of the version the tap holds', () => {
    within((directory) => {
        const { bare, read } = tap(directory);
        assert.equal(run('tap.ts', written(directory, '0.5.0'), bare).status, 0);
        assert.equal(run('tap.ts', written(directory, '0.5.0', 'b'.repeat(64)), bare).status, 0);
        assert.match(read('show', 'main:Formula/vertical3d.rb'), /sha256 "b{64}"/);
    });
});

test('tap tries a refused push again on a new clone, and gives up after three', () => {
    within((directory) => {
        const { bare, read } = tap(directory);
        const count = path.join(directory, 'count').replaceAll('\\', '/');
        const hook = path.join(bare, 'hooks', 'pre-receive');
        const refuse = (times: number) => {
            rmSync(count, { force: true });
            writeFileSync(hook, `#!/bin/sh\necho x >> '${count}'\n[ "$(wc -l < '${count}')" -gt ${times} ]\n`);
            chmodSync(hook, 0o755);
        };
        mkdirSync(path.dirname(hook), { recursive: true });

        refuse(2);
        const passed = run('tap.ts', written(directory, '0.5.0'), bare);
        assert.equal(passed.status, 0, passed.stderr);
        assert.equal(read('log', '-1', '--format=%s', 'main').trim(), 'vertical3d 0.5.0');

        refuse(3);
        const failed = run('tap.ts', written(directory, '0.5.1'), bare);
        assert.equal(failed.status, 2);
        assert.match(failed.stderr, /failed 3 times/);
        assert.equal(read('log', '-1', '--format=%s', 'main').trim(), 'vertical3d 0.5.0');
    });
});

test('tap exits with status 2 for a candidate, a formula of no release, and a tap it cannot clone', () => {
    within((directory) => {
        const { bare, read } = tap(directory);
        assert.match(run('tap.ts', written(directory, '0.5.0-rc.1'), bare).stderr, /installs 0\.5\.0-rc\.1/);
        const empty = path.join(directory, 'empty.rb');
        writeFileSync(empty, '');
        assert.equal(run('tap.ts', empty, bare).status, 2);
        assert.equal(run('tap.ts', written(directory, '0.5.0'), path.join(directory, 'none.git')).status, 2);
        assert.equal(run('tap.ts', bare).status, 2);
        assert.equal(read('rev-list', '--count', 'main').trim(), '1');
    });
});
