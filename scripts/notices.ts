/**
 * Check that everything a release ships has a licence to show, and write the notices file that
 * shows them.
 *
 * A release ships the project's own code, the fonts under data/fonts/, the third-party data
 * tables in DATA and the libraries vcpkg installs. It also ships what HIP_BACK_END lists when
 * moya's HIP back end does, and a macOS app bundle carries a Vulkan driver. The notices file
 * holds the project's LICENSE, each font family's licence, each data table's notice, each
 * library's copyright file, and the notices of the back end and the driver, in that order. The
 * check reports:
 *
 *   no-copyright     a vcpkg package that installs code and has no copyright file.
 *   unlicensed-font  a font under data/fonts/ with no licence file named for its family.
 *   no-data-notice   a data table in DATA whose notice file is not in the tree.
 *   no-code-notice   a part of the HIP back end, or the Vulkan driver, whose notice file is not in
 *                    the tree.
 *   no-package       an install that holds the HIP back end, and no package that gives HIP RT's
 *                    notice.
 *
 * A package that installs files only under share/ ships no code, and needs no notice: vcpkg's
 * build helpers and meta-packages are such packages. A font's family is named by the licence
 * file beside it: Inter-OFL.txt covers every font whose name starts with Inter. When two
 * licence files match a font, the longer family wins.
 *
 * Usage: node scripts/notices.ts [--installed <dir>]... [--tree <dir>] [--out <file>]
 *
 *   --installed  the vcpkg_installed directory of a build. The default is x64-Debug's. A build
 *                that takes packages from more than one names each.
 *   --tree       the install tree the notices are for. The HIP back end's notices are written when
 *                the tree holds any file of it, and the Vulkan driver's when it holds the driver.
 *   --out        write the notices file there. It is written only when the check finds nothing.
 */

import { existsSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import * as path from 'node:path';

import { type Finding, options, report, runGate } from './lib/cli.ts';
import { GateError, tracked, untracked } from './lib/git.ts';
import { ROOT } from './lib/tree.ts';

const USAGE = 'usage: node scripts/notices.ts [--installed <dir>]... [--tree <dir>] [--out <file>]';

const FONTS = 'data/fonts/';
const FONT_LICENCE = '-OFL.txt';
const FONT_FILE = /\.(ttf|otf)$/i;

/**
 * The third-party data the tree carries in its own source, each with the heading its notice is
 * shown under and the file that holds the notice: the attribution and licence its owner asks for.
 */
export const DATA: ReadonlyArray<{ heading: string; notice: string }> = [
    { heading: 'The CIE colorimetric tables', notice: 'moya/libmoya/kernel/spectrum/CIE-NOTICE.txt' },
];

/**
 * Where the source of a package is, for each whose licence asks a release to say so. The Mozilla
 * Public License does.
 */
export const SOURCES: ReadonlyMap<string, string> = new Map([['cdt', 'https://github.com/artem-ogre/CDT']]);

/**
 * What moya's HIP back end ships that no vcpkg package gives a notice for. ROCm's device libraries
 * are linked into every code object, and HIP's headers and Clang's wrappers are compiled into them.
 * Orochi and HIPEW are compiled into HIP RT's library, and its port's copyright file names Orochi
 * without its licence. Each notice is its project's own text.
 *
 * files matches the name of any file of the back end, and packages are those the back end's files
 * come from that a build without it has no need of.
 */
export const HIP_BACK_END: { files: RegExp; packages: readonly string[]; notices: ReadonlyArray<{ heading: string; notice: string }> } = {
    files: /^(lib)?(moya_hip|hiprt\d|oro_compiled_kernels|OpenImageDenoise_device_hip)/i,
    packages: ['hiprt'],
    notices: [
        { heading: "ROCm's device libraries", notice: 'scripts/notices/ROCm-Device-Libs.txt' },
        { heading: 'HIP', notice: 'scripts/notices/HIP.txt' },
        { heading: "Clang's CUDA and HIP wrapper headers", notice: 'scripts/notices/Clang-Wrappers.txt' },
        { heading: 'Orochi', notice: 'scripts/notices/Orochi.txt' },
        { heading: 'HIPEW', notice: 'scripts/notices/HIPEW.txt' },
    ],
};

/**
 * KosmicKrisp, the Vulkan driver each macOS app bundle carries, which no vcpkg package gives. file
 * is its library's name.
 */
export const VULKAN_DRIVER = {
    file: 'libvulkan_kosmickrisp.dylib',
    heading: 'KosmicKrisp',
    notice: 'scripts/notices/KosmicKrisp.txt',
} as const;

/** One library of AMD's HIP runtime, by its path beside moya, and the notices of what is in it. */
export interface RuntimeLibrary {
    library: string;
    notices: readonly string[];
}

/** The directory of the HIP runtime's notices in the tree. */
export const HIP_RUNTIME_NOTICES = 'scripts/notices/hip-runtime/';

/**
 * AMD's Linux HIP runtime, which the Flatpak alone carries: every library of it moya loads, each
 * with the notices of its own code and of what AMD links into it. A notice is a file of
 * HIP_RUNTIME_NOTICES, but for the back end's own HIP.txt and for those of elfutils and numactl,
 * which come from the source the Flatpak carries of each.
 */
export const HIP_RUNTIME: readonly RuntimeLibrary[] = [
    { library: 'libamdhip64.so.7', notices: ['HIP.txt', 'ELFIO.txt'] },
    { library: 'libamd_comgr.so.3', notices: ['Comgr.txt'] },
    { library: 'libhsa-runtime64.so.1', notices: ['ROCR-Runtime.txt'] },
    { library: 'librocm_kpack.so.0', notices: ['Kpack.txt', 'MessagePack.txt'] },
    { library: 'librocprofiler-register.so.0', notices: ['ROCprofiler-Register.txt', 'fmt.txt', 'glog.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_bz2.so', notices: ['bzip2.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_drm.so.2', notices: ['libdrm.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_drm_amdgpu.so.1', notices: ['libdrm.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_elf.so.1', notices: ['elfutils.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_liblzma.so.5', notices: ['liblzma.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_numa.so.1', notices: ['numactl.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_z.so.1', notices: ['zlib.txt'] },
    { library: 'rocm_sysdeps/lib/librocm_sysdeps_zstd.so.1', notices: ['Zstandard.txt'] },
];

/** A finding for each notice file that is not among the given files, under the rule and message. */
function missingNotices(named: ReadonlyArray<{ notice: string }>, files: readonly string[], rule: string, message: string): Finding[] {
    const present = new Set(files);
    return named.filter(({ notice }) => !present.has(notice)).map(({ notice }) => ({ path: notice, line: null, rule, message }));
}

/** A finding for each data table whose notice file is not among the given files. */
export function missingDataNotices(data: ReadonlyArray<{ notice: string }>, files: readonly string[]): Finding[] {
    return missingNotices(data, files, 'no-data-notice', 'a data table names this notice, and it is not in the tree');
}

/** A finding for each part of the HIP back end whose notice file is not among the given files. */
export function missingCodeNotices(files: readonly string[]): Finding[] {
    return missingNotices(
        HIP_BACK_END.notices,
        files,
        'no-code-notice',
        "moya's HIP back end needs this notice, and it is not in the tree",
    );
}

/** A finding when the Vulkan driver's notice is not among the given files. */
export function missingDriverNotice(files: readonly string[]): Finding[] {
    return missingNotices([VULKAN_DRIVER], files, 'no-code-notice', 'the Vulkan driver needs this notice, and it is not in the tree');
}

/** Whether an install holds the Vulkan driver. */
export function carriesDriver(files: readonly string[]): boolean {
    return files.some((file) => path.basename(file) === VULKAN_DRIVER.file);
}

/** The first file of an install that belongs to the HIP back end, or null when it holds none. */
export function hipFile(files: readonly string[]): string | null {
    return files.find((file) => HIP_BACK_END.files.test(path.basename(file))) ?? null;
}

/** A finding for each package the HIP back end ships that is not among the packages given. */
export function missingPackages(file: string, packages: readonly string[]): Finding[] {
    return HIP_BACK_END.packages
        .filter((name) => !packages.includes(name))
        .map((name) => ({
            path: file,
            line: null,
            rule: 'no-package',
            message: `the install holds the HIP back end, and no --installed directory holds ${name}, whose notice it needs`,
        }));
}

/** One package vcpkg installed: its name, version and triplet. */
export interface Package {
    name: string;
    version: string;
    triplet: string;
}

/**
 * The packages a vcpkg status file says are installed, in name order. A feature's paragraph
 * names a package already listed, and is left out.
 */
export function installed(status: string): Package[] {
    const found: Package[] = [];
    for (const paragraph of status.split(/\r?\n\r?\n/)) {
        const field = (name: string) => new RegExp(`^${name}: (.*)$`, 'm').exec(paragraph)?.[1]?.trim() ?? '';
        if (!/^Status: install ok installed$/m.test(paragraph) || field('Feature') !== '') {
            continue;
        }
        const portVersion = field('Port-Version');
        found.push({
            name: field('Package'),
            version: portVersion === '' || portVersion === '0' ? field('Version') : `${field('Version')}#${portVersion}`,
            triplet: field('Architecture'),
        });
    }
    return found.toSorted((a, b) => a.name.localeCompare(b.name));
}

/** Whether a package's installed file list holds a file outside share/: whether it ships code. */
export function shipsCode(files: readonly string[], triplet: string): boolean {
    return files.some((file) => {
        const inside = file.startsWith(`${triplet}/`) ? file.slice(triplet.length + 1) : file;
        return inside !== '' && !inside.endsWith('/') && !inside.startsWith('share/');
    });
}

/** The family each font licence covers, from its file name: Inter-OFL.txt covers Inter. */
export function families(files: readonly string[]): Map<string, string> {
    const found = new Map<string, string>();
    for (const file of files) {
        const name = path.posix.basename(file);
        if (name.endsWith(FONT_LICENCE)) {
            found.set(name.slice(0, -FONT_LICENCE.length), file);
        }
    }
    return found;
}

/** The licence file that covers a font: the one whose family is the longest prefix of its name. */
export function licenceOf(font: string, covering: ReadonlyMap<string, string>): string | null {
    const name = path.posix.basename(font);
    let best: string | null = null;
    for (const family of covering.keys()) {
        if (name.startsWith(family) && (best === null || family.length > best.length)) {
            best = family;
        }
    }
    return best === null ? null : (covering.get(best) ?? null);
}

/** The fonts among the files that no licence covers. */
export function unlicensedFonts(files: readonly string[]): Finding[] {
    const covering = families(files);
    return files
        .filter((file) => FONT_FILE.test(file) && licenceOf(file, covering) === null)
        .map((file) => ({ path: file, line: null, rule: 'unlicensed-font', message: `no *${FONT_LICENCE} beside it names its family` }));
}

/** One section of the notices file: a heading between rules, then the text. */
function section(heading: string, text: string): string {
    const rule = '='.repeat(78);
    return `${rule}\n${heading}\n${rule}\n\n${text.trim()}\n`;
}

/** A notice to show: what it is for, and the licence text. */
export interface Notice {
    heading: string;
    text: string;
}

/** The notices file: an opening paragraph, then each notice in the order given. */
export function compose(notices: readonly Notice[]): string {
    const opening =
        'Third-party notices for Vertical|3D\n\n' +
        'Vertical|3D is under the MIT licence below. It ships the fonts, the data tables and the\n' +
        'libraries that follow, each under the licence given with it.\n';
    return [opening, ...notices.map((notice) => section(notice.heading, notice.text))].join('\n');
}

/** A package's notice: its copyright file, after where its source is when its licence asks. */
export function packageNotice(item: Package, copyright: string): Notice {
    const source = SOURCES.get(item.name);
    const text = source === undefined ? copyright : `The source of version ${item.version} is at ${source}\n\n${copyright}`;
    return { heading: `${item.name} ${item.version}`, text };
}

/** The file list vcpkg wrote for a package, as lines, or null when there is none. */
function fileList(info: string, item: Package): string[] | null {
    const suffix = `_${item.triplet}.list`;
    const list = readdirSync(info).find((name) => name.startsWith(`${item.name}_`) && name.endsWith(suffix));
    return list === undefined ? null : readFileSync(path.join(info, list), 'utf8').split(/\r?\n/);
}

/** What was read for the notices file: the notices, and what is wrong. */
interface Read {
    notices: Notice[];
    findings: Finding[];
}

/** The text of a file of the repository, by its path from the root. */
function repositoryText(file: string): string {
    return readFileSync(path.join(ROOT, file), 'utf8');
}

/** The notices of the given files, for those that are not in the findings. */
function carriedNotices(named: ReadonlyArray<{ heading: string; notice: string }>, missing: readonly Finding[]): Notice[] {
    return named
        .filter(({ notice }) => !missing.some((finding) => finding.path === notice))
        .map(({ heading, notice }) => ({ heading, text: repositoryText(notice) }));
}

/** The notice of each package under a vcpkg_installed directory that ships code, by its name. */
function readPackages(root: string): Read & { names: string[] } {
    const status = path.join(root, 'vcpkg', 'status');
    if (!existsSync(status)) {
        throw new GateError(`${root} holds no vcpkg install: configure a build first, or name one with --installed`);
    }
    const read: Read & { names: string[] } = { names: [], notices: [], findings: [] };
    for (const item of installed(readFileSync(status, 'utf8'))) {
        const files = fileList(path.join(root, 'vcpkg', 'info'), item);
        if (files !== null && !shipsCode(files, item.triplet)) {
            continue;
        }
        read.names.push(item.name);
        const copyright = path.join(root, item.triplet, 'share', item.name, 'copyright');
        if (!existsSync(copyright)) {
            read.findings.push({
                path: path.relative(ROOT, copyright).split(path.sep).join('/'),
                line: null,
                rule: 'no-copyright',
                message: `${item.name} ${item.version} installs code and has no copyright file`,
            });
            continue;
        }
        read.notices.push(packageNotice(item, readFileSync(copyright, 'utf8')));
    }
    return read;
}

/** The notices of several installs as one list by name, with a package of the same version once. */
export function merge(lists: ReadonlyArray<readonly Notice[]>): Notice[] {
    const found = new Map<string, Notice>();
    for (const notice of lists.flat()) {
        if (!found.has(notice.heading)) {
            found.set(notice.heading, notice);
        }
    }
    return [...found.values()].toSorted((a, b) => a.heading.localeCompare(b.heading));
}

/** The name of every file in an install tree. */
function treeFiles(tree: string): string[] {
    if (!existsSync(tree)) {
        throw new GateError(`${tree} is not an install tree`);
    }
    return readdirSync(tree, { recursive: true, encoding: 'utf8' });
}

function main(): number {
    const { values } = options(USAGE, {
        installed: { type: 'string', multiple: true },
        tree: { type: 'string' },
        out: { type: 'string' },
    });
    const roots = (values.installed ?? ['out/build/x64-Debug/vcpkg_installed']).map((root) => path.resolve(ROOT, root));
    const packages = roots.map(readPackages);
    const inTree = [...tracked(), ...untracked()];

    const fonts = tracked(FONTS);
    const missingData = missingDataNotices(DATA, inTree);
    const missingCode = missingCodeNotices(inTree);
    const missingDriver = missingDriverNotice(inTree);
    const findings = [
        ...unlicensedFonts(fonts),
        ...missingData,
        ...missingCode,
        ...missingDriver,
        ...packages.flatMap((read) => read.findings),
    ];
    const notices: Notice[] = [
        { heading: 'Vertical|3D', text: repositoryText('LICENSE') },
        ...[...families(fonts)]
            .toSorted(([a], [b]) => a.localeCompare(b))
            .map(([family, file]) => ({ heading: `The ${family} fonts`, text: repositoryText(file) })),
        ...carriedNotices(DATA, missingData),
        ...merge(packages.map((read) => read.notices)),
    ];

    const files = values.tree === undefined ? [] : treeFiles(path.resolve(values.tree));
    const shipped = hipFile(files);
    if (shipped !== null) {
        const names = packages.flatMap((read) => read.names);
        findings.push(...missingPackages(shipped, names));
        notices.push(...carriedNotices(HIP_BACK_END.notices, missingCode));
    }
    if (carriesDriver(files)) {
        notices.push(...carriedNotices([VULKAN_DRIVER], missingDriver));
    }

    const result = report(findings, 'ships something a release could not show a licence for.');
    if (result === 0 && values.out !== undefined) {
        writeFileSync(path.resolve(values.out), compose(notices));
    }
    return result;
}

runGate(import.meta.url, main);
