/**
 * Tests for scripts/install.ts, the check of a Windows install tree.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { checkFiles, checkLog, machinesReason, namedBy } from '../install.ts';
import { type Finding, formatFinding } from '../lib/cli.ts';

/** A moya_hip.dll's bytes, with its list of code objects and its import of HIP RT's library. */
const LIBRARY = 'MZ\0\x90moya_hip_gfx1030.hsaco|moya_hip_gfx10-3-generic.hsaco\0\0hiprt0300264.dll\0amdhip64_7.dll\0';

const WITHOUT = [
    'moya.exe',
    'OpenImageDenoise.dll',
    'OpenImageDenoise_core.dll',
    'OpenImageDenoise_device_cpu.dll',
    'hdMoya\\hdMoya.dll',
    'data\\moya\\raytrace-scene.rib',
];

const HIP = [
    'moya_hip.dll',
    'moya_hip_gfx1030.hsaco',
    'moya_hip_gfx10-3-generic.hsaco',
    'hiprt0300264.dll',
    'hiprt03002_HIP_SDK_NOT_FOUND_amd.hipfb',
    'oro_compiled_kernels.hipfb',
    'OpenImageDenoise_device_hip.dll',
];

const WITH = [...WITHOUT, ...HIP];

const RENDERED = '[2026-01-01 00:00:00.000] [v3d-logger] [info] rendered 320 by 240 pixels in 0.340 s on CPU';
const NO_RUNTIME =
    'C:\\WINDOWS\\system32\\amdhip64_7.dll: it does not load: The specified module could not be found.; ' +
    'C:\\WINDOWS\\system32\\amdhip64_6.dll: it does not load: The specified module could not be found.';

/** The log of a render that no GPU opened for, for the reason given. */
function unopened(reason: string): string {
    return `[2026-01-01 00:00:00.000] [v3d-logger] [warning] no GPU could be opened, so the CPU renders - ${reason}\r\n${RENDERED}\r\n`;
}

/** The rule and the file of each finding. */
function named(findings: readonly Finding[]): string[] {
    return findings.map(({ rule, path }) => `${rule} ${path}`);
}

test('install reads the code objects and the HIP RT library moya_hip.dll names, each once', () => {
    assert.deepEqual(namedBy(LIBRARY + LIBRARY), {
        codeObjects: ['moya_hip_gfx10-3-generic.hsaco', 'moya_hip_gfx1030.hsaco'],
        hipRt: ['hiprt0300264.dll'],
    });
});

test('install accepts a tree that holds the whole back end, and one that holds none of it', () => {
    assert.deepEqual(checkFiles(WITH, LIBRARY, true), []);
    assert.deepEqual(checkFiles(WITHOUT, null, false), []);
});

test('install reports a code object left out of the tree', () => {
    const files = WITH.filter((file) => file !== 'moya_hip_gfx1030.hsaco');
    assert.deepEqual(checkFiles(files, LIBRARY, true).map(formatFinding), [
        'moya_hip_gfx1030.hsaco: no-file: moya_hip.dll loads it, and the tree does not hold it',
    ]);
});

test('install reports each other file of the back end and the denoiser left out of the tree', () => {
    for (const file of WITH.filter((name) => !name.includes('\\'))) {
        const files = WITH.filter((name) => name !== file);
        const found = checkFiles(files, file === 'moya_hip.dll' ? null : LIBRARY, true);
        assert.deepEqual(
            found.map(({ rule }) => rule),
            ['no-file'],
            file,
        );
    }
});

test('install does not count a file in a directory of the tree as beside moya', () => {
    const files = WITH.map((file) => (file === 'moya_hip_gfx1030.hsaco' ? `hdMoya\\${file}` : file));
    assert.deepEqual(named(checkFiles(files, LIBRARY, true)), ['no-file moya_hip_gfx1030.hsaco']);
});

test('install reports a moya_hip.dll that names no code object and no HIP RT', () => {
    assert.deepEqual(named(checkFiles(WITH, 'MZ', true)), ['no-file moya_hip.dll', 'no-file moya_hip.dll']);
});

test("install reports a file of AMD's runtime, in a tree with the back end or without", () => {
    for (const file of [
        'amdhip64_7.dll',
        'amdhip64_6.dll',
        'amd_comgr.dll',
        'hiprtc0702.dll',
        'rocm_kpack.dll',
        'hdMoya\\amdhip64_7.dll',
    ]) {
        assert.deepEqual(named(checkFiles([...WITH, file], LIBRARY, true)), [`amd-runtime ${file}`]);
        assert.deepEqual(named(checkFiles([...WITHOUT, file], null, false)), [`amd-runtime ${file}`]);
    }
});

test("install reports a build tree's list of runtimes", () => {
    assert.deepEqual(named(checkFiles([...WITH, 'moya_hip_runtimes.txt'], LIBRARY, true)), ['build-file moya_hip_runtimes.txt']);
});

test('install reports a file of the back end in a tree built without it', () => {
    assert.deepEqual(
        named(checkFiles(WITH, LIBRARY, false)),
        HIP.map((file) => `gpu-file ${file}`),
    );
});

test('install takes a machine with no runtime, or no GPU, as the reason none opened', () => {
    assert.ok(machinesReason(`no HIP runtime renders: ${NO_RUNTIME}`));
    assert.ok(
        machinesReason('no HIP runtime renders: a.dll: it finds no GPU; b.dll: it does not start: no ROCm-capable device is detected'),
    );
    assert.deepEqual(checkLog(unopened(`no HIP runtime renders: ${NO_RUNTIME}`), true), []);
});

test('install reports a HIP library that does not load', () => {
    const reason = 'the HIP library C:\\on\\moya_hip.dll cannot be loaded: The specified module could not be found.';
    assert.deepEqual(named(checkLog(unopened(reason), true)), ['gpu moya.exe']);
});

test('install reports a GPU that runs none of the kernels, after a runtime that does not load', () => {
    const reason =
        'no HIP runtime renders: a.dll: it does not load: The specified module could not be found.; ' +
        "b.dll: AMD Radeon RX 6600, gfx1032, runs none of the HIP device's kernels: the GPU runs none of the code objects";
    assert.deepEqual(named(checkLog(unopened(reason), true)), ['gpu moya.exe']);
});

test('install reports a build with no back end where one is expected, and accepts it where none is', () => {
    const log = unopened('this build has no GPU back end');
    assert.deepEqual(named(checkLog(log, true)), ['gpu moya.exe']);
    assert.deepEqual(checkLog(log, false), []);
});

test('install reports a render without the back end whose reason is another', () => {
    assert.deepEqual(named(checkLog(unopened(`no HIP runtime renders: ${NO_RUNTIME}`), false)), ['gpu moya.exe']);
});

test('install accepts a render on a GPU that denoises on the CPU', () => {
    const log =
        '[info] rendering on HIP on AMD Radeon RX 6600, gfx1032, amdhip64_6.dll 6.2.41512\n' +
        '[warning] OIDN cannot denoise on HIP on AMD Radeon RX 6600: OIDN needs HIP 7, so it denoises copies of its pictures on the CPU\n' +
        RENDERED;
    assert.deepEqual(checkLog(log, true), []);
});

test('install reports a log that names no GPU and no reason, and one that names no picture', () => {
    assert.deepEqual(named(checkLog(RENDERED, true)), ['gpu moya.exe']);
    assert.deepEqual(named(checkLog('', true)), ['no-render moya.exe', 'gpu moya.exe']);
});

test('install reports a picture the denoiser left noisy', () => {
    const log =
        unopened(`no HIP runtime renders: ${NO_RUNTIME}`) +
        '[error] OIDN could not denoise its guides: unsupported device type: CPU, so it is written noisy\r\n';
    assert.deepEqual(checkLog(log, true).map(formatFinding), [
        'moya.exe: no-denoise: OIDN could not denoise its guides: unsupported device type: CPU, so it is written noisy',
    ]);
});
