/**
 * Tests for scripts/flatpak.ts, the check of the Flatpak, and of what the Flatpak's manifest says
 * about ROCm against the rest of the tree.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import * as path from 'node:path';
import { test } from 'node:test';

import { checkFiles, foundNoGpu } from '../flatpak.ts';
import { checkLog } from '../install.ts';
import { type Finding, formatFinding } from '../lib/cli.ts';
import { ROOT } from '../lib/tree.ts';
import { DATA, HIP_BACK_END, HIP_RUNTIME, HIP_RUNTIME_NOTICES } from '../notices.ts';

/** A moya_hip.so's bytes, with its list of code objects and the name of HIP RT's library. */
const LIBRARY = '\x7fELF\0moya_hip_gfx11-generic.hsaco|moya_hip_gfx1201.hsaco\0\0libhiprt0300264.so\0libamdhip64.so.7\0';

const NOTICES = [...new Set(HIP_RUNTIME.flatMap(({ notices }) => notices))];

const FILES = [
    'lib/vertical3d/moya',
    'lib/vertical3d/moya_hip.so',
    'lib/vertical3d/moya_hip_gfx11-generic.hsaco',
    'lib/vertical3d/moya_hip_gfx1201.hsaco',
    'lib/vertical3d/libhiprt0300264.so',
    'lib/vertical3d/hiprt03002_HIP_SDK_NOT_FOUND_amd.hipfb',
    'lib/vertical3d/oro_compiled_kernels.hipfb',
    'lib/libOpenImageDenoise_core.so.2.5.1',
    'lib/libOpenImageDenoise_device_cpu.so.2.5.1',
    'lib/libOpenImageDenoise_device_hip.so.2.5.1',
    'lib/vertical3d/rocm_sysdeps/source/elfutils-0.195.tar.bz2',
    'lib/vertical3d/rocm_sysdeps/source/numactl-2.0.19.tar.gz',
    ...HIP_RUNTIME.map(({ library }) => `lib/vertical3d/${library}`),
    ...NOTICES.map((notice) => `share/licenses/com.farrcraft.Vertical3D/hip-runtime/${notice}`),
    'share/licenses/com.farrcraft.Vertical3D/vertical3d/CIE-NOTICE.txt',
];

const RUNTIME = '/app/lib/vertical3d/libamdhip64.so.7';

/** The rule and the file of each finding. */
function named(findings: readonly Finding[]): string[] {
    return findings.map(({ rule, path: file }) => `${rule} ${file}`);
}

/** The text of a file of the repository. */
function read(file: string): string {
    return readFileSync(path.join(ROOT, file), 'utf8');
}

/** The text of a module of the Flatpak's manifest, from its name to the next module's. */
function moduleOf(name: string): string {
    const found = read('flatpak/com.farrcraft.Vertical3D.yml')
        .split(/^ {2}- name: /m)
        .find((text) => text.startsWith(`${name}\n`));
    assert.ok(found, `the manifest has no module ${name}`);
    return found;
}

test('flatpak accepts a build that holds the back end, the runtime and its notices', () => {
    assert.deepEqual(checkFiles(FILES, LIBRARY), []);
});

test('flatpak reports each file of the back end, the denoiser and the runtime left out', () => {
    for (const file of FILES.filter((name) => name.startsWith('lib/'))) {
        const found = checkFiles(
            FILES.filter((name) => name !== file),
            file === 'lib/vertical3d/moya_hip.so' ? null : LIBRARY,
        );
        assert.deepEqual(
            found.map(({ rule }) => rule),
            ['no-file'],
            file,
        );
    }
});

test('flatpak reports a library of the runtime whose notice is left out', () => {
    const files = FILES.filter((name) => !name.endsWith('/numactl.txt'));
    assert.deepEqual(checkFiles(files, LIBRARY).map(formatFinding), [
        'lib/vertical3d/rocm_sysdeps/lib/librocm_sysdeps_numa.so.1: no-notice: the Flatpak ships it, and does not hold its notice numactl.txt',
    ]);
});

test("flatpak reports the CIE's notice left out", () => {
    const files = FILES.filter((name) => !name.endsWith('/CIE-NOTICE.txt'));
    assert.deepEqual(checkFiles(files, LIBRARY).map(formatFinding), [
        'lib/vertical3d/moya: no-notice: The CIE colorimetric tables are compiled into it, and the Flatpak does not hold their notice CIE-NOTICE.txt',
    ]);
});

test("flatpak reports ROCm's compiler once, and a build tree's list of runtimes", () => {
    const files = [...FILES, 'tools/rocm/bin/clang', 'tools/rocm/bin/lld', 'lib/vertical3d/moya_hip_runtimes.txt'];
    assert.deepEqual(named(checkFiles(files, LIBRARY)), [
        'build-file tools/rocm/bin/clang',
        'build-file lib/vertical3d/moya_hip_runtimes.txt',
    ]);
});

test('flatpak reports a HIP library that names no code object and no HIP RT', () => {
    assert.deepEqual(named(checkFiles(FILES, '\x7fELF')), ['no-file lib/vertical3d/moya_hip.so', 'no-file lib/vertical3d/moya_hip.so']);
});

test("flatpak takes the Flatpak's runtime finding no GPU as the reason none opened, and nothing else", () => {
    assert.ok(foundNoGpu(`no HIP runtime renders: ${RUNTIME}: it finds no GPU`));
    assert.ok(foundNoGpu(`no HIP runtime renders: ${RUNTIME}: it does not start: no ROCm-capable device is detected`));
    for (const reason of [
        `no HIP runtime renders: ${RUNTIME}: it does not load: libnuma.so.1: cannot open shared object file`,
        `no HIP runtime renders: ${RUNTIME}: it does not start: invalid device ordinal`,
        'no HIP runtime renders: libamdhip64.so.7: it finds no GPU',
        'the HIP library /app/lib/vertical3d/moya_hip.so cannot be loaded: libhiprt0300264.so: cannot open shared object file',
        'this build has no GPU back end',
    ]) {
        assert.ok(!foundNoGpu(reason), reason);
    }
});

test("flatpak reads moya's log with its own reason, and names moya", () => {
    const log = (reason: string) =>
        `[warning] no GPU could be opened, so the CPU renders - no HIP runtime renders: ${RUNTIME}: ${reason}\n` +
        '[info] rendered 320 by 240 pixels in 0.340 s on CPU\n';
    assert.deepEqual(checkLog(log('it finds no GPU'), true, foundNoGpu, 'moya'), []);
    assert.deepEqual(named(checkLog(log('it does not load: no such file'), true, foundNoGpu, 'moya')), ['gpu moya']);
});

test('the manifest unpacks the libraries the runtime is listed with, and no other', () => {
    const unpacked = [...moduleOf('hip-runtime').matchAll(/^ +_rocm_sdk_core\/lib\/(\S+)/gm)].map((match) => match[1] ?? '');
    assert.deepEqual(unpacked.toSorted(), HIP_RUNTIME.map(({ library }) => library).toSorted());
});

test("each of the runtime's notices is in the tree or made by its module, and none is unused", () => {
    const made = [...moduleOf('hip-runtime').matchAll(/"\$licences\/(\w+\.txt)"/g)].map((match) => match[1] ?? '');
    const backEnd = new Set(HIP_BACK_END.notices.map(({ notice }) => path.posix.basename(notice)));
    const held = [...readdirSync(path.join(ROOT, HIP_RUNTIME_NOTICES)), ...new Set(made)];
    assert.deepEqual(held.toSorted(), NOTICES.filter((notice) => !backEnd.has(notice)).toSorted());
});

test("the manifest shows each of the back end's notices and of the data tables'", () => {
    const shown = moduleOf('vertical3d');
    for (const { notice } of [...HIP_BACK_END.notices, ...DATA]) {
        assert.ok(shown.includes(`      - ${notice}\n`), notice);
    }
});

test('the manifest and the workflows name one version of ROCm', () => {
    const version = /ROCM_VERSION: "([\d.]+)"/.exec(read('.github/workflows/hip.yml'))?.[1];
    const wheels = [...(moduleOf('rocm') + moduleOf('hip-runtime')).matchAll(/url: \S+\/rocm_sdk_\w+-([\d.]+)-py3/g)].map(
        (match) => match[1],
    );
    assert.deepEqual(wheels, [version, version, version]);
});

test('the manifest lays ROCm out as one tree, where no link of the devel wheel takes the place of a file', () => {
    const module = moduleOf('rocm');
    const unpacked = (wheel: string) =>
        [...module.matchAll(new RegExp(`^ +'?_rocm_sdk_${wheel}/([^\\s']+)`, 'gm'))].map((match) => match[1] ?? '');
    const core = unpacked('core');
    assert.ok(core.includes('share/hip/version'), "clang takes a ROCm without HIP's version file for HIP 3.5");
    const devel = unpacked('devel');
    assert.ok(devel.includes('amdgcn'), 'clang looks for the device libraries in amdgcn, at the root');
    for (const name of devel) {
        const pattern = new RegExp(`^${name.replaceAll('.', '\\.').replaceAll('*', '.*')}(/|$)`);
        assert.deepEqual(
            core.filter((file) => pattern.test(file)),
            [],
            name,
        );
    }
});

test('each module that uses ROCm names the one tree', () => {
    for (const [name, option] of [
        ['oidn', '-DROCM_PATH='],
        ['vertical3d', '-DV3D_HIP_PATH='],
    ] as const) {
        const module = moduleOf(name);
        assert.ok(module.includes(`      - ${option}/app/tools/rocm\n`), name);
        assert.ok(!module.includes('_rocm_sdk_'), name);
    }
});

test('the manifest builds the HIP RT of the overlay port', () => {
    const commit = /REF ([0-9a-f]{40})/.exec(read('ports/hiprt/portfile.cmake'))?.[1];
    assert.ok(commit !== undefined && moduleOf('hiprt').includes(`/${commit}.tar.gz`));
});
