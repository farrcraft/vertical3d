/**
 * Check the Flatpak: that it holds moya's HIP back end and AMD's HIP runtime whole, with the
 * notices of the runtime, and that moya loads that runtime from the Flatpak and renders. A
 * machine with no GPU runs the whole check, and is what the check expects.
 *
 * The check reads which files the build holds, and then renders a scene in the build's sandbox with
 * moya, asked for the GPU and to denoise. It reports:
 *
 *   no-file     a file moya loads that the Flatpak does not hold: a part of the denoiser, of the
 *               HIP back end or of the runtime, or the source of a library under the LGPL.
 *   no-notice   a library of the runtime, or a data table in moya's source, whose notice the
 *               Flatpak does not hold.
 *   build-file  ROCm's compiler, or the list of runtimes a build tree tries. The build alone uses
 *               them.
 *   no-render   moya did not start, failed, or wrote no picture.
 *   gpu         no GPU opened, and the reason is not that the runtime the Flatpak carries started
 *               and found none.
 *   no-denoise  the denoiser failed, so the picture was written noisy.
 *
 * Usage: node scripts/flatpak.ts --build <dir>
 *
 *   --build  the directory flatpak-builder built the Flatpak in
 */

import { spawnSync } from 'node:child_process';
import { chmodSync, existsSync, mkdtempSync, readdirSync, readFileSync, rmSync } from 'node:fs';
import * as path from 'node:path';
import process from 'node:process';

import { checkLog, namedBy } from './install.ts';
import { type Finding, UsageError, options, report, runGate } from './lib/cli.ts';
import { GateError } from './lib/git.ts';
import { ROOT } from './lib/tree.ts';
import { DATA, HIP_RUNTIME } from './notices.ts';

const USAGE = 'usage: node scripts/flatpak.ts --build <dir>';

const MOYA = 'moya';

/** The directory of the apps in the Flatpak, and of what they load from beside themselves. */
const APPS = 'lib/vertical3d/';
const HIP_LIBRARY = `${APPS}moya_hip.so`;
const SCENE = `/app/${APPS}data/moya/raytrace-scene.rib`;
const LICENCES = 'share/licenses/com.farrcraft.Vertical3D/';
const COMPILER = 'tools/rocm/';
const RUNTIME_LIST = 'moya_hip_runtimes.txt';

/** The HIP runtime moya has to load, as its log names it from within the sandbox. */
const RUNTIME = `/app/${APPS}libamdhip64.so.7`;

/** The longest the render may take, in milliseconds. */
const RENDER_LIMIT = 600_000;

/** What the Flatpak holds under a name with a version in it, as what it is and its name. */
const VERSIONED: ReadonlyArray<{ what: string; name: RegExp }> = [
    { what: "OIDN's core", name: /^lib\/libOpenImageDenoise_core\.so\.[\d.]+$/ },
    { what: "OIDN's CPU device", name: /^lib\/libOpenImageDenoise_device_cpu\.so\.[\d.]+$/ },
    { what: "OIDN's HIP device", name: /^lib\/libOpenImageDenoise_device_hip\.so\.[\d.]+$/ },
    { what: "HIP RT's builders", name: /^lib\/vertical3d\/hiprt\d.*_amd\.hipfb$/ },
    { what: "Orochi's sort", name: /^lib\/vertical3d\/oro_compiled_kernels\.hipfb$/ },
    {
        what: 'the source of elfutils, whose libelf is under the LGPL',
        name: /^lib\/vertical3d\/rocm_sysdeps\/source\/elfutils-[\d.]+\.tar\.\w+$/,
    },
    {
        what: 'the source of numactl, whose libnuma is under the LGPL',
        name: /^lib\/vertical3d\/rocm_sysdeps\/source\/numactl-[\d.]+\.tar\.\w+$/,
    },
];

function finding(file: string, rule: string, message: string): Finding {
    return { path: file, line: null, rule, message };
}

/**
 * What is wrong with the files of the Flatpak.
 *
 * @param files the path of each file, from the directory the sandbox names /app
 * @param library the bytes of moya's HIP library as text, or null when the Flatpak holds none
 */
export function checkFiles(files: readonly string[], library: string | null): Finding[] {
    const found: Finding[] = [];
    const present = new Set(files);
    const missing = (name: string, message: string) => {
        if (!present.has(name)) {
            found.push(finding(name, 'no-file', message));
        }
    };

    missing(`${APPS}${MOYA}`, 'the Flatpak does not hold it');
    missing(HIP_LIBRARY, "it is moya's HIP back end, and the Flatpak does not hold it");
    if (library !== null) {
        const { codeObjects, hipRt } = namedBy(library);
        if (codeObjects.length === 0) {
            found.push(finding(HIP_LIBRARY, 'no-file', 'it names no code object, so it renders on no GPU'));
        }
        if (hipRt.length === 0) {
            found.push(finding(HIP_LIBRARY, 'no-file', "it names no library of HIP RT's, so the check cannot tell which it loads"));
        }
        for (const name of [...codeObjects, ...hipRt]) {
            missing(APPS + name, "moya's HIP library loads it, and the Flatpak does not hold it");
        }
    }
    for (const { what, name } of VERSIONED) {
        if (!files.some((file) => name.test(file))) {
            found.push(finding(APPS, 'no-file', `the Flatpak does not hold ${what}`));
        }
    }

    const notices = new Set(files.filter((file) => file.startsWith(LICENCES)).map((file) => path.posix.basename(file)));
    for (const { library: name, notices: needed } of HIP_RUNTIME) {
        missing(APPS + name, "it is part of AMD's HIP runtime, and the Flatpak does not hold it");
        for (const notice of needed.filter((each) => !notices.has(each))) {
            found.push(finding(APPS + name, 'no-notice', `the Flatpak ships it, and does not hold its notice ${notice}`));
        }
    }

    for (const { heading, notice } of DATA) {
        const name = path.posix.basename(notice);
        if (!notices.has(name)) {
            found.push(
                finding(APPS + MOYA, 'no-notice', `${heading} are compiled into it, and the Flatpak does not hold their notice ${name}`),
            );
        }
    }

    const compiler = files.find((file) => file.startsWith(COMPILER));
    if (compiler !== undefined) {
        found.push(finding(compiler, 'build-file', "ROCm's compiler is the build's alone, and the Flatpak holds it"));
    }
    for (const file of files.filter((each) => path.posix.basename(each) === RUNTIME_LIST)) {
        found.push(finding(file, 'build-file', 'the list names a ROCm of the build, and the Flatpak uses the runtime it carries'));
    }
    return found;
}

/**
 * Whether the reason no GPU opened is that the machine has none: the one runtime tried is the
 * Flatpak's, and it started and found no GPU. HIP gives a runtime that finds none as an error of
 * its start. A runtime that does not load is a fault of the Flatpak.
 */
export function foundNoGpu(reason: string): boolean {
    const tried = /no HIP runtime renders: (.+)$/.exec(reason)?.[1];
    return tried === `${RUNTIME}: it finds no GPU` || tried === `${RUNTIME}: it does not start: no ROCm-capable device is detected`;
}

/** Renders the Flatpak's scene in the build's sandbox, prints moya's log, and checks it. */
function render(build: string): Finding[] {
    // the sandbox sees no directory of the machine's but those it is given, and its user is not
    // this process's, so the render has a directory of the checkout that every user can write
    const scratch = mkdtempSync(path.join(ROOT, 'flatpak-render-'));
    try {
        chmodSync(scratch, 0o777);
        const picture = path.join(scratch, 'picture.png');
        const run = spawnSync(
            'flatpak',
            [
                'build',
                `--filesystem=${scratch}`,
                `--build-dir=${scratch}`,
                build,
                MOYA,
                '--file',
                SCENE,
                '--output',
                picture,
                '--device',
                'gpu',
                '--denoise',
                '--silent',
            ],
            { cwd: ROOT, encoding: 'utf8', timeout: RENDER_LIMIT },
        );
        const logFile = path.join(scratch, 'v3d.log');
        const log = existsSync(logFile) ? readFileSync(logFile, 'utf8') : '';
        process.stdout.write(log);
        if (run.status !== 0 || !existsSync(picture)) {
            const how = run.error?.message ?? (run.status === 0 ? 'it wrote no picture' : `it exited ${run.status ?? run.signal}`);
            return [finding(MOYA, 'no-render', `${how} ${run.stderr ?? ''}`.trim())];
        }
        return checkLog(log, true, foundNoGpu, MOYA);
    } finally {
        rmSync(scratch, { recursive: true, force: true });
    }
}

function main(): number {
    const { values } = options(USAGE, { build: { type: 'string' } });
    if (values.build === undefined) {
        throw new UsageError(USAGE);
    }
    const build = path.resolve(values.build);
    const root = path.join(build, 'files');
    if (!existsSync(root)) {
        throw new GateError(`${build} is not a directory flatpak-builder built in`);
    }
    const files = readdirSync(root, { recursive: true, encoding: 'utf8' }).map((file) => file.split(path.sep).join('/'));
    const library = path.join(root, HIP_LIBRARY);
    const findings = checkFiles(files, existsSync(library) ? readFileSync(library, 'latin1') : null);
    if (files.includes(`${APPS}${MOYA}`)) {
        findings.push(...render(build));
    }
    return report(findings, 'is something the Flatpak would ship broken, or without its notice.');
}

runGate(import.meta.url, main);
