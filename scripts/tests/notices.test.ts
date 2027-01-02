/**
 * Tests for scripts/notices.ts, the check that everything a release ships has a licence to show.
 *
 * Run them with npm test.
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { formatFinding } from '../lib/cli.ts';
import {
    DATA,
    HIP_BACK_END,
    VULKAN_DRIVER,
    carriesDriver,
    compose,
    families,
    hipFile,
    installed,
    licenceOf,
    merge,
    missingCodeNotices,
    missingDataNotices,
    missingDriverNotice,
    missingPackages,
    packageNotice,
    shipsCode,
    unlicensedFonts,
} from '../notices.ts';

const STATUS = [
    'Package: zlib\nVersion: 1.3.2\nArchitecture: x64-windows\nStatus: install ok installed',
    'Package: bzip2\nVersion: 1.0.8\nPort-Version: 6\nArchitecture: x64-windows\nStatus: install ok installed',
    'Package: bzip2\nFeature: tool\nArchitecture: x64-windows\nStatus: install ok installed',
    'Package: gone\nVersion: 1\nArchitecture: x64-windows\nStatus: purge ok not-installed',
].join('\n\n');

test('notices reads each installed package once, with its port version', () => {
    assert.deepEqual(installed(STATUS), [
        { name: 'bzip2', version: '1.0.8#6', triplet: 'x64-windows' },
        { name: 'zlib', version: '1.3.2', triplet: 'x64-windows' },
    ]);
});

test('notices reads a status file written with Windows line endings', () => {
    assert.equal(installed(STATUS.replaceAll('\n', '\r\n')).length, 2);
});

test('notices counts a package that installs a header or a library as shipping code', () => {
    assert.ok(shipsCode(['x64-windows/', 'x64-windows/include/', 'x64-windows/include/zlib.h'], 'x64-windows'));
    assert.ok(shipsCode(['x64-windows/bin/zlib1.dll'], 'x64-windows'));
});

test('notices counts a package that installs only under share/ as shipping nothing', () => {
    const helper = ['x64-windows/', 'x64-windows/share/', 'x64-windows/share/vcpkg-cmake/vcpkg-port-config.cmake', ''];
    assert.ok(!shipsCode(helper, 'x64-windows'));
});

test('notices names the family each font licence covers', () => {
    assert.deepEqual(
        [...families(['data/fonts/Inter-OFL.txt', 'data/fonts/Inter-Regular.ttf', 'data/fonts/NotoSans-OFL.txt'])],
        [
            ['Inter', 'data/fonts/Inter-OFL.txt'],
            ['NotoSans', 'data/fonts/NotoSans-OFL.txt'],
        ],
    );
});

test('notices gives a font the licence of the longest family its name starts with', () => {
    const covering = families(['data/fonts/NotoSans-OFL.txt', 'data/fonts/NotoSansCJK-OFL.txt']);
    assert.equal(licenceOf('data/fonts/NotoSansCJKsc-Regular.otf', covering), 'data/fonts/NotoSansCJK-OFL.txt');
    assert.equal(licenceOf('data/fonts/NotoSans-Regular.ttf', covering), 'data/fonts/NotoSans-OFL.txt');
});

test('notices accepts fonts that each have a licence', () => {
    assert.deepEqual(unlicensedFonts(['data/fonts/Inter-OFL.txt', 'data/fonts/Inter-Regular.ttf', 'data/fonts/Inter-SemiBold.ttf']), []);
});

test('notices reports a font no licence names the family of', () => {
    assert.deepEqual(unlicensedFonts(['data/fonts/Inter-OFL.txt', 'data/fonts/Roboto-Regular.ttf']).map(formatFinding), [
        'data/fonts/Roboto-Regular.ttf: unlicensed-font: no *-OFL.txt beside it names its family',
    ]);
});

test('notices reports a data table whose notice is not in the tree', () => {
    const data = [{ notice: 'a/NOTICE.txt' }, { notice: 'b/NOTICE.txt' }];
    assert.deepEqual(missingDataNotices(data, ['a/NOTICE.txt']).map(formatFinding), [
        'b/NOTICE.txt: no-data-notice: a data table names this notice, and it is not in the tree',
    ]);
    assert.deepEqual(missingDataNotices(data, ['a/NOTICE.txt', 'b/NOTICE.txt']), []);
});

test('notices names a notice for the CIE tables moya carries', () => {
    assert.ok(DATA.some(({ notice }) => notice === 'moya/libmoya/kernel/spectrum/CIE-NOTICE.txt'));
});

test('notices writes each notice under its heading, after the opening', () => {
    const text = compose([
        { heading: 'Vertical|3D', text: 'MIT\n' },
        { heading: 'zlib 1.3.2', text: '  zlib licence  ' },
    ]);
    assert.match(text, /^Third-party notices for Vertical\|3D\n/);
    assert.ok(text.indexOf('Vertical|3D\n=') < text.indexOf('zlib 1.3.2\n='));
    assert.match(text, /\nzlib 1\.3\.2\n=+\n\nzlib licence\n$/);
});

test('notices finds the HIP back end in an install by any one of its files', () => {
    for (const file of [
        'moya_hip.dll',
        'moya_hip_gfx1030.hsaco',
        'hiprt0300264.dll',
        'hiprt03002_HIP_SDK_NOT_FOUND_amd.hipfb',
        'oro_compiled_kernels.hipfb',
        'OpenImageDenoise_device_hip.dll',
        'lib/vertical3d/libhiprt0300264.so',
    ]) {
        assert.equal(hipFile(['moya.exe', file]), file);
    }
});

test('notices finds no HIP back end in an install without one', () => {
    assert.equal(hipFile(['moya.exe', 'moya_osl.dll', 'OpenImageDenoise_device_cpu.dll', 'hdMoya/hdMoya.dll']), null);
});

test('notices reports each part of the HIP back end whose notice is not in the tree', () => {
    const all = HIP_BACK_END.notices.map(({ notice }) => notice);
    assert.deepEqual(missingCodeNotices(all), []);
    assert.deepEqual(missingCodeNotices(all.slice(1)).map(formatFinding), [
        "scripts/notices/ROCm-Device-Libs.txt: no-code-notice: moya's HIP back end needs this notice, and it is not in the tree",
    ]);
});

test('notices reports an install of the HIP back end with no package for HIP RT', () => {
    assert.deepEqual(missingPackages('moya_hip.dll', ['glm', 'hiprt']), []);
    assert.deepEqual(missingPackages('moya_hip.dll', ['glm']).map(formatFinding), [
        'moya_hip.dll: no-package: the install holds the HIP back end, and no --installed directory holds hiprt, whose notice it needs',
    ]);
});

test('notices lists the packages of several installs once each, in name order', () => {
    const merged = merge([
        [
            { heading: 'oidn 2.5.1', text: 'first' },
            { heading: 'zlib 1.3.2', text: 'z' },
        ],
        [
            { heading: 'hiprt 3.2.0', text: 'h' },
            { heading: 'oidn 2.5.1', text: 'second' },
        ],
    ]);
    assert.deepEqual(
        merged.map(({ heading, text }) => [heading, text]),
        [
            ['hiprt 3.2.0', 'h'],
            ['oidn 2.5.1', 'first'],
            ['zlib 1.3.2', 'z'],
        ],
    );
});

test('notices finds the Vulkan driver in an app bundle, and not in another install', () => {
    assert.ok(carriesDriver(['Pong.app/Contents/MacOS/pong', 'Pong.app/Contents/Frameworks/libvulkan_kosmickrisp.dylib']));
    assert.ok(!carriesDriver(['Pong.app/Contents/Frameworks/libvulkan.1.dylib', 'vulkan-1.dll']));
});

test('notices reports the Vulkan driver when its notice is not in the tree', () => {
    assert.deepEqual(missingDriverNotice([VULKAN_DRIVER.notice]), []);
    assert.deepEqual(missingDriverNotice(['LICENSE']).map(formatFinding), [
        'scripts/notices/KosmicKrisp.txt: no-code-notice: the Vulkan driver needs this notice, and it is not in the tree',
    ]);
});

test('notices says where the source of a package is when its licence asks for that', () => {
    assert.deepEqual(packageNotice({ name: 'cdt', version: '2.0.2', triplet: 'x64-windows' }, 'MPL'), {
        heading: 'cdt 2.0.2',
        text: 'The source of version 2.0.2 is at https://github.com/artem-ogre/CDT\n\nMPL',
    });
    assert.deepEqual(packageNotice({ name: 'zlib', version: '1.3.2', triplet: 'x64-windows' }, 'z'), { heading: 'zlib 1.3.2', text: 'z' });
});
