/**
 * Check a Windows install tree: that it holds moya's HIP back end whole, or none of it, and that
 * moya renders and denoises from it. A machine with no GPU runs the whole check.
 *
 * The check reads which files the tree holds, and then renders a scene of the tree's with moya,
 * asked for the GPU and to denoise. moya exits with status 0 when no GPU opens and when the
 * denoiser fails, so the check reads moya's log for the reason. It reports:
 *
 *   no-file      a file moya loads that the tree does not hold: a part of the denoiser or, with
 *                --hip, of the HIP back end. moya_hip.dll names its code objects and HIP RT's
 *                library, so the check has no list of the GPUs of its own.
 *   amd-runtime  a file of AMD's HIP runtime, which the GPU's driver installs. Never shipped.
 *   build-file   the list of runtimes a build tree tries, which names a ROCm of the build machine.
 *   gpu-file     a file of the HIP back end in a tree checked without --hip.
 *   no-render    moya did not start, failed, or wrote no picture.
 *   gpu          with --hip, no GPU opened, and the reason is not that the machine has no HIP
 *                runtime or no GPU. Without --hip, any reason but that the build has no back end.
 *   no-denoise   the denoiser failed, so the picture was written noisy.
 *
 * Usage: node scripts/install.ts --tree <dir> [--hip]
 *
 *   --tree  the install tree
 *   --hip   the tree was built with V3D_MOYA_HIP
 */

import { spawnSync } from 'node:child_process';
import { existsSync, mkdtempSync, readdirSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import * as path from 'node:path';
import process from 'node:process';

import { type Finding, UsageError, options, report, runGate } from './lib/cli.ts';
import { GateError } from './lib/git.ts';
import { HIP_BACK_END } from './notices.ts';

const USAGE = 'usage: node scripts/install.ts --tree <dir> [--hip]';

const MOYA = 'moya.exe';
const HIP_LIBRARY = 'moya_hip.dll';
const SCENE = 'data/moya/raytrace-scene.rib';

/** What moya renders and denoises with. OIDN's core loads the CPU device while running. */
const DENOISER = ['OpenImageDenoise.dll', 'OpenImageDenoise_core.dll', 'OpenImageDenoise_device_cpu.dll'];

/** The files of AMD's HIP runtime, and of what it loads. */
const AMD_RUNTIME = /^(lib)?(amdhip64|amd_comgr|hiprtc|rocm_kpack|hsa-runtime)/i;

/** The list of runtimes the HIP library of a build tree tries. */
const RUNTIME_LIST = 'moya_hip_runtimes.txt';

/** The longest the render may take, in milliseconds. */
const RENDER_LIMIT = 600_000;

/** A file the HIP back end needs, as what it is, and how its name is matched. */
interface Needed {
    what: string;
    name: RegExp;
}

/** The files of the HIP back end whose names moya_hip.dll does not hold. */
const HIP_FILES: readonly Needed[] = [
    { what: "HIP RT's builders, hiprt<version>_amd.hipfb", name: /^hiprt\d.*_amd\.hipfb$/i },
    { what: "Orochi's sort, oro_compiled_kernels.hipfb", name: /^oro_compiled_kernels\.hipfb$/i },
    { what: "OIDN's HIP device, OpenImageDenoise_device_hip.dll", name: /^OpenImageDenoise_device_hip\.dll$/i },
];

function finding(file: string, rule: string, message: string): Finding {
    return { path: file, line: null, rule, message };
}

/** The code objects and HIP RT's library that moya's HIP library loads, named in its bytes. */
export function namedBy(library: string): { codeObjects: string[]; hipRt: string[] } {
    const every = (pattern: RegExp) => [...new Set(library.match(pattern) ?? [])].toSorted();
    return { codeObjects: every(/moya_hip_gfx[0-9a-z-]+\.hsaco/g), hipRt: every(/(lib)?hiprt\d+\.(dll|so)/g) };
}

/**
 * What is wrong with the files of a tree.
 *
 * @param files the path of each file in the tree, from its root
 * @param library the bytes of the tree's moya_hip.dll as text, or null when it holds none
 * @param hip whether the tree was built with the HIP back end
 */
export function checkFiles(files: readonly string[], library: string | null, hip: boolean): Finding[] {
    const found: Finding[] = [];
    for (const file of files) {
        const name = path.win32.basename(file);
        if (AMD_RUNTIME.test(name)) {
            found.push(finding(file, 'amd-runtime', "a release holds no file of AMD's HIP runtime, which the GPU's driver installs"));
        } else if (name.toLowerCase() === RUNTIME_LIST) {
            found.push(finding(file, 'build-file', 'the list names a ROCm of the build machine, and a release tries the driver alone'));
        } else if (!hip && HIP_BACK_END.files.test(name)) {
            found.push(finding(file, 'gpu-file', "the tree was built without moya's HIP back end, and holds a file of it"));
        }
    }

    // moya loads each from beside itself, so a file in a directory of the tree does not serve
    const beside = files.filter((file) => path.win32.basename(file) === file);
    const present = new Set(beside.map((file) => file.toLowerCase()));
    const missing = (name: string, message: string) => {
        if (!present.has(name.toLowerCase())) {
            found.push(finding(name, 'no-file', message));
        }
    };
    missing(MOYA, 'the tree does not hold it');
    for (const name of DENOISER) {
        missing(name, 'moya denoises with it, and the tree does not hold it');
    }
    if (!hip) {
        return found;
    }

    missing(HIP_LIBRARY, "it is moya's HIP back end, and the tree does not hold it");
    if (library !== null) {
        const { codeObjects, hipRt } = namedBy(library);
        if (codeObjects.length === 0) {
            found.push(finding(HIP_LIBRARY, 'no-file', 'it names no code object, so it renders on no GPU'));
        }
        if (hipRt.length === 0) {
            found.push(finding(HIP_LIBRARY, 'no-file', "it names no library of HIP RT's, so the check cannot tell which it loads"));
        }
        for (const name of [...codeObjects, ...hipRt]) {
            missing(name, `${HIP_LIBRARY} loads it, and the tree does not hold it`);
        }
    }
    for (const { what, name } of HIP_FILES) {
        if (!beside.some((file) => name.test(file))) {
            found.push(finding(HIP_LIBRARY, 'no-file', `it needs ${what}, and the tree does not hold it`));
        }
    }
    return found;
}

/**
 * Whether the reason no GPU opened is the machine's alone: each runtime tried does not load, does
 * not start or finds no GPU. A HIP library that does not load, or a GPU that runs none of the
 * kernels, is a fault of the release.
 */
export function machinesReason(reason: string): boolean {
    const tried = /no HIP runtime renders: (.+)$/.exec(reason)?.[1];
    return (
        tried !== undefined && tried.split('; ').every((each) => /: (it does not load: |it does not start: |it finds no GPU$)/.test(each))
    );
}

/**
 * What is wrong with a render that asked for the GPU and to denoise, from the log moya wrote.
 *
 * @param log the log
 * @param hip whether the build has the HIP back end
 * @param allowed whether a reason that no GPU opened is the machine's and not the build's
 * @param moya the program the findings name
 */
export function checkLog(log: string, hip: boolean, allowed: (reason: string) => boolean = machinesReason, moya: string = MOYA): Finding[] {
    const found: Finding[] = [];
    const lines = log.split(/\r?\n/);
    if (!lines.some((line) => / rendered \d+ by \d+ pixels /.test(line))) {
        found.push(finding(moya, 'no-render', 'its log names no picture it rendered'));
    }
    const unopened = lines
        .map((line) => /no GPU could be opened, so the CPU renders - (.+)$/.exec(line)?.[1])
        .find((reason) => reason !== undefined);
    if (unopened === undefined) {
        if (!hip || !lines.some((line) => line.includes('rendering on HIP on '))) {
            found.push(finding(moya, 'gpu', 'asked for the GPU, it logged neither a HIP GPU it renders on nor why none opened'));
        }
    } else if (hip ? !allowed(unopened) : !unopened.includes('this build has no GPU back end')) {
        found.push(finding(moya, 'gpu', `no GPU opened, and not for want of one or of a HIP runtime: ${unopened}`));
    }
    for (const line of lines) {
        const failed = /OIDN could not denoise .+$/.exec(line);
        if (failed) {
            found.push(finding(moya, 'no-denoise', failed[0]));
        }
    }
    return found;
}

/** The environment of a user's machine: this process's, with nothing that names a ROCm or a GPU. */
function usersEnvironment(): NodeJS.ProcessEnv {
    return Object.fromEntries(Object.entries(process.env).filter(([name]) => !/^(HIP_PATH|ROCM_PATH|MOYA_GPU)$/i.test(name)));
}

/** Renders the tree's scene in a directory of its own, prints moya's log, and checks it. */
function render(tree: string, hip: boolean): Finding[] {
    const scratch = mkdtempSync(path.join(tmpdir(), 'v3d-install-'));
    try {
        const picture = path.join(scratch, 'picture.png');
        const run = spawnSync(
            path.join(tree, MOYA),
            ['--file', path.join(tree, SCENE), '--output', picture, '--device', 'gpu', '--denoise', '--silent'],
            { cwd: scratch, env: usersEnvironment(), encoding: 'utf8', timeout: RENDER_LIMIT },
        );
        const logFile = path.join(scratch, 'v3d.log');
        const log = existsSync(logFile) ? readFileSync(logFile, 'utf8') : '';
        process.stdout.write(log);
        if (run.status !== 0 || !existsSync(picture)) {
            const how = run.error?.message ?? (run.status === 0 ? 'it wrote no picture' : `it exited ${run.status ?? run.signal}`);
            return [finding(MOYA, 'no-render', `${how} ${run.stderr ?? ''}`.trim())];
        }
        return checkLog(log, hip);
    } finally {
        rmSync(scratch, { recursive: true, force: true });
    }
}

function main(): number {
    const { values } = options(USAGE, { tree: { type: 'string' }, hip: { type: 'boolean' } });
    if (values.tree === undefined) {
        throw new UsageError(USAGE);
    }
    const tree = path.resolve(values.tree);
    if (!existsSync(tree)) {
        throw new GateError(`${tree} is not an install tree`);
    }
    const hip = values.hip ?? false;
    const files = readdirSync(tree, { recursive: true, encoding: 'utf8' });
    const library = path.join(tree, HIP_LIBRARY);
    const findings = checkFiles(files, existsSync(library) ? readFileSync(library, 'latin1') : null, hip);
    if (existsSync(path.join(tree, MOYA))) {
        findings.push(...render(tree, hip));
    }
    return report(findings, 'is something a release would ship broken, or must not ship.');
}

runGate(import.meta.url, main);
