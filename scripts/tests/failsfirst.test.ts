/**
 * Tests for the fails-first harness in scripts/failsfirst.ts and scripts/failsfirst/.
 *
 * Each test checks one step the harness takes without building anything: finding the cases a
 * source declares, reading a CMake list or a failed build, and turning how a run ended into a
 * result. Run them with node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import process from 'node:process';
import { test } from 'node:test';

import { parseOptions } from '../failsfirst.ts';
import { dropNote, failedSources, queriedExecutable, selectionOf } from '../failsfirst/build.ts';
import { casesIn, inBase, namedCommit } from '../failsfirst/cases.ts';
import {
    dropArgument,
    dropArgumentHolding,
    dropCall,
    dropCalls,
    dropSource,
    missingDependencies,
    missingExpressions,
    missingLinks,
    missingSources,
    sourceOf,
    unknownCommands,
} from '../failsfirst/cmake.ts';
import { classify, describeExit, type Outcome } from '../failsfirst/run.ts';
import { lockScratch } from '../failsfirst/scratch.ts';
import { zPaths } from '../failsfirst/worktree.ts';
import { type Case, FAILS, NOT_BUILT, NOT_RUN, PASSES, PASSES_COVERS, PASSES_STATED, SKIPPED } from '../failsfirst/types.ts';
import { ROOT } from '../lib/tree.ts';

test('failsfirst finds a case after a CRLF-continued string and after a raw string', () => {
    const text = [
        'BOOST_AUTO_TEST_SUITE(suite)',
        'const char* a = "one \\',
        'two /* not a comment";',
        'BOOST_AUTO_TEST_CASE(after_continued) {}',
        'const char* b = R"(" /* )";',
        'BOOST_AUTO_TEST_CASE(after_raw) {}',
        '/* a real comment */',
        'BOOST_AUTO_TEST_SUITE_END()',
        '',
    ].join('\r\n');
    assert.deepEqual(
        casesIn(text).map((c) => c.path),
        ['suite/after_continued', 'suite/after_raw'],
    );
});

test('failsfirst names each kind of case, inside nested suites, and a data case by its second argument', () => {
    const text = [
        'BOOST_AUTO_TEST_SUITE(outer)',
        'BOOST_FIXTURE_TEST_SUITE(inner, Fixture)',
        'BOOST_FIXTURE_TEST_CASE(fixtured, Fixture) {}',
        'BOOST_DATA_TEST_CASE(data, values, value) {}',
        'BOOST_DATA_TEST_CASE_F(Fixture, data_fixture, values, value) {}',
        'BOOST_AUTO_TEST_CASE_TEMPLATE(templated, T, Types) {}',
        'BOOST_AUTO_TEST_SUITE_END()',
        'BOOST_AUTO_TEST_CASE(in_outer) {}',
        'BOOST_AUTO_TEST_SUITE_END()',
        'BOOST_AUTO_TEST_CASE(at_top) {}',
    ].join('\n');
    assert.deepEqual(
        casesIn(text).map((c) => c.path),
        ['outer/inner/fixtured', 'outer/inner/data', 'outer/inner/data_fixture', 'outer/inner/templated', 'outer/in_outer', 'at_top'],
    );
});

test('failsfirst reads a Passes before the change: line, wrapped to the end of its paragraph', () => {
    const text = [
        '// Draws twice.',
        '//',
        '// Passes before the change: the second draw',
        '// only exists with the change.',
        '//',
        '// A later paragraph.',
        'BOOST_AUTO_TEST_CASE(stated) {}',
    ].join('\n');
    const [found] = casesIn(text);
    assert.equal(found?.stated, 'the second draw only exists with the change.');
    assert.equal(found?.covers, null);
});

test('failsfirst reads a Covers the base: line, wrapped onto the next line', () => {
    const text = [
        '/**',
        ' * Pans each way.',
        ' *',
        ' * Covers the base: 48412a1c merged the controller untested. Checked by swapping two',
        ' * pan directions, which fails it.',
        ' **/',
        'BOOST_AUTO_TEST_CASE(pans) {}',
        'BOOST_AUTO_TEST_CASE(plain) {}',
        '',
    ].join('\n');
    const found = casesIn(text);
    assert.equal(found[0]?.covers, '48412a1c merged the controller untested. Checked by swapping two pan directions, which fails it.');
    assert.equal(found[0]?.stated, null);
    assert.equal(found[1]?.covers, null);
    assert.equal(namedCommit(found[0]?.covers ?? ''), '48412a1c');
    assert.equal(namedCommit('no commit named here'), null);
    // a word of six hex letters is too short to name a commit
    assert.equal(namedCommit('the decade fix in abcdef'), null);
});

test('failsfirst accepts a covered commit only when the base contains it', () => {
    // two commits on main: 957a7434 is the second parent of the merge 48412a1c
    assert.equal(inBase('957a7434 brought it', '48412a1c'), '957a74343d34043c61315af330384508b6db4c97');
    assert.equal(inBase('48412a1c brought it', '957a7434'), null);
    assert.equal(inBase('deadbeefdeadbeef brought it', '48412a1c'), null);
    assert.equal(inBase('no commit at all', '48412a1c'), null);
});

test('failsfirst names the innermost conditional block that holds each case', () => {
    const text = [
        'BOOST_AUTO_TEST_CASE(always) {}',
        '#if defined(V3D_MOYA_BLENDER) && !defined(MOYA_RGB)',
        'BOOST_AUTO_TEST_CASE(blender) {}',
        '#  ifdef _WIN32',
        'BOOST_AUTO_TEST_CASE(windows) {}',
        '#  else',
        'BOOST_AUTO_TEST_CASE(elsewhere) {}',
        '#  endif',
        'BOOST_AUTO_TEST_CASE(blender_again) {}',
        '#endif',
        '// #if commented',
        '/* #ifdef blocked */',
        'BOOST_AUTO_TEST_CASE(after) {}',
        '',
    ].join('\n');
    assert.deepEqual(
        casesIn(text).map((c) => [c.path, c.condition]),
        [
            ['always', null],
            ['blender', '#if defined(V3D_MOYA_BLENDER) && !defined(MOYA_RGB)'],
            ['windows', '#  ifdef _WIN32'],
            ['elsewhere', '#  else'],
            ['blender_again', '#if defined(V3D_MOYA_BLENDER) && !defined(MOYA_RGB)'],
            ['after', null],
        ],
    );
});

test('failsfirst reports a case its build leaves out by a conditional block as not built here', () => {
    const missing = 'Test setup error: no test cases matching filter or all test cases were disabled';
    assert.equal(
        classified({ status: 1, output: missing }, plainCase('moya', { condition: '#ifdef V3D_MOYA_BLENDER' })),
        `${NOT_BUILT} (the binary has no such case, and it is inside #ifdef V3D_MOYA_BLENDER)`,
    );
    // a held case that runs is classified by its run, as any other
    assert.equal(
        classified(
            { output: '*** 1 failure is detected in the test module "moya"' },
            plainCase('moya', { condition: '#ifdef V3D_MOYA_BLENDER' }),
        ),
        FAILS,
    );
});

test('failsfirst skips a case inside a comment', () => {
    const text = '// BOOST_AUTO_TEST_CASE(commented) {}\n/* BOOST_AUTO_TEST_CASE(blocked) {} */\nBOOST_AUTO_TEST_CASE(real) {}\n';
    assert.deepEqual(
        casesIn(text).map((c) => c.path),
        ['real'],
    );
});

test("failsfirst configures the main build's choice of what to build, and none of how", () => {
    const cache = new Map([
        ['V3D_BUILD_APPS', 'OFF'],
        ['V3D_BUILD_MOYA', 'ON'],
        ['V3D_LIBRARIES', 'log'],
        ['V3D_MOYA_OSL', 'ON'],
        ['V3D_MOYA_HIP', 'OFF'],
        ['V3D_ANALYZE', 'ON'],
        ['V3D_SANITIZE', 'ON'],
        ['V3D_WARNINGS_AS_ERRORS', 'ON'],
        ['V3D_OSL_HEADERS', 'E:/osl/shaders'],
        ['VCPKG_MANIFEST_INSTALL', 'ON'],
    ]);
    assert.deepEqual(selectionOf(cache, 'C:/code/out/build/x64-Debug'), [
        '-DV3D_BUILD_APPS=OFF',
        '-DV3D_BUILD_MOYA=ON',
        '-DV3D_LIBRARIES=log',
        '-DV3D_MOYA_OSL=ON',
        '-DV3D_MOYA_HIP=OFF',
    ]);
});

test("failsfirst configures a GPU build's toolkits and the packages it installed apart from vcpkg's", () => {
    const cache = new Map([
        ['V3D_MOYA_HIP', 'ON'],
        ['V3D_HIP_PATH', 'C:/code/3rd_party/rocm-10.2'],
        ['V3D_CUDA_PATH', 'C:/code/3rd_party/cuda-13.5'],
        ['V3D_HIP_CLANG', 'C:/code/3rd_party/rocm-10.2/lib/llvm/bin/clang++.exe'],
        ['hiprt_DIR', 'C:/code/out/build/hip/hiprt_installed/x64-windows/share/hiprt'],
        ['OpenImageDenoise_DIR', 'C:\\code\\out\\build\\hip\\oidn_installed\\x64-windows\\share\\OpenImageDenoise'],
        ['Boost_DIR', 'C:/code/out/build/hip/vcpkg_installed/x64-windows/share/boost'],
        ['fmt_DIR', 'C:/elsewhere/share/fmt'],
        ['Python_DIR', 'Python_DIR-NOTFOUND'],
    ]);
    assert.deepEqual(selectionOf(cache, 'C:\\code\\out\\build\\hip'), [
        '-DV3D_MOYA_HIP=ON',
        '-DV3D_HIP_PATH=C:/code/3rd_party/rocm-10.2',
        '-DV3D_CUDA_PATH=C:/code/3rd_party/cuda-13.5',
        '-Dhiprt_DIR=C:/code/out/build/hip/hiprt_installed/x64-windows/share/hiprt',
        '-DOpenImageDenoise_DIR=C:\\code\\out\\build\\hip\\oidn_installed\\x64-windows\\share\\OpenImageDenoise',
    ]);
});

test('failsfirst reads an unknown command from a failed configure', () => {
    const output = [
        '-- vertical3d api: asset',
        'CMake Error at vertical3d/tests/CMakeLists.txt:75 (v3d_copy_usd_plugins):',
        '  Unknown CMake command "v3d_copy_usd_plugins".',
        '',
        'CMake Error at api/x/tests/CMakeLists.txt:3 (v3d_add_test):',
        '  Cannot find source file:',
        '',
    ].join('\r\n');
    assert.deepEqual(unknownCommands(output), [{ file: 'vertical3d/tests/CMakeLists.txt', line: 75, command: 'v3d_copy_usd_plugins' }]);
});

test('failsfirst reads each source a failed configure cannot find, as the list spelled it', () => {
    const output = [
        'CMake Error at api/x/tests/CMakeLists.txt:3 (add_executable):',
        '  Cannot find source file:',
        '',
        '    ../src/Added.cxx',
        '',
        'CMake Error at api/y/tests/CMakeLists.txt:3 (add_executable):',
        '  Cannot find source file:',
        '    C:/work/api/y/New.cpp',
    ].join('\r\n');
    assert.deepEqual(missingSources(output), ['../src/Added.cxx', 'C:/work/api/y/New.cpp']);
    assert.deepEqual(missingSources('-- Configuring done'), []);
});

test('failsfirst drops a call that spans lines and holds parentheses', () => {
    const text = 'a(x)\nv3d_helper(t\n    "$<A:(b)>" ")"\n    (c))\nb(y)\n';
    assert.equal(dropCall(text, 2, 'v3d_helper'), 'a(x)\n\nb(y)\n');
    assert.equal(dropCall(text, 2, 'V3D_HELPER'), 'a(x)\n\nb(y)\n');
    assert.equal(dropCall(text, 1, 'v3d_helper'), null);
    assert.equal(dropCall(text, 9, 'v3d_helper'), null);
});

test('failsfirst drops every call to a command, and leaves a text without one alone', () => {
    const text = 'v3d_helper(a)\nb(y)\n  v3d_helper(c\n    d)\n# v3d_helper(e)\n';
    assert.equal(dropCalls(text, 'v3d_helper'), '\nb(y)\n  \n# v3d_helper(e)\n');
    assert.equal(dropCalls('b(y)\n', 'v3d_helper'), null);
});

test('failsfirst reads each link to a target a failed configure cannot find', () => {
    const output = [
        'CMake Error at api/font/tests/CMakeLists.txt:20 (target_link_libraries):',
        '  Target "v3dtest_font" links to:',
        '',
        '    ICU::uc',
        '',
        '  but the target was not found.  Possible reasons include:',
        '',
        'CMake Error at api/font/tests/CMakeLists.txt:20 (target_link_libraries):',
        '  Target "v3dtest_font" links to:',
        '',
        '    thorvg::thorvg',
        '',
        '  but the target was not found.  Possible reasons include:',
        '',
        'CMake Error at api/x/tests/CMakeLists.txt:3 (v3d_helper):',
        '  Unknown CMake command "v3d_helper".',
    ].join('\r\n');
    assert.deepEqual(missingLinks(output), [
        { file: 'api/font/tests/CMakeLists.txt', line: 20, target: 'ICU::uc' },
        { file: 'api/font/tests/CMakeLists.txt', line: 20, target: 'thorvg::thorvg' },
    ]);
    assert.deepEqual(missingLinks('-- Configuring done'), []);
});

test('failsfirst drops one item from a call, and only a whole item', () => {
    const text = 'a(x)\ntarget_link_libraries(t PRIVATE ICU::uc2 ICU::uc\n    ICU::data)\nb(ICU::uc)\n';
    assert.equal(
        dropArgument(text, 2, 'target_link_libraries', 'ICU::uc'),
        'a(x)\ntarget_link_libraries(t PRIVATE ICU::uc2\n    ICU::data)\nb(ICU::uc)\n',
    );
    assert.equal(
        dropArgument(text, 2, 'target_link_libraries', 'ICU::data'),
        'a(x)\ntarget_link_libraries(t PRIVATE ICU::uc2 ICU::uc)\nb(ICU::uc)\n',
    );
    assert.equal(dropArgument(text, 2, 'target_link_libraries', 'ICU::i18n'), null);
    assert.equal(dropArgument(text, 1, 'target_link_libraries', 'ICU::uc'), null);
});

test('failsfirst reads each dependency on a target a failed configure cannot find', () => {
    const output = [
        'CMake Error at moya/tests/CMakeLists.txt:72 (add_dependencies):',
        '  The dependency target "moya_bench" of target "v3dtest_moya" does not exist.',
        '',
        'CMake Error at api/font/tests/CMakeLists.txt:20 (target_link_libraries):',
        '  Target "v3dtest_font" links to:',
    ].join('\r\n');
    assert.deepEqual(missingDependencies(output), [{ file: 'moya/tests/CMakeLists.txt', line: 72, target: 'moya_bench' }]);
    assert.deepEqual(missingDependencies('-- Configuring done'), []);
});

test('failsfirst reads a dependency whose message CMake wrapped', () => {
    const output = [
        'CMake Error at vertical3d/tests/CMakeLists.txt:116 (add_dependencies):',
        '  The dependency target "vertical3d-headless" of target "v3dtest_vertical3d"',
        '  does not exist.',
    ].join('\r\n');
    assert.deepEqual(missingDependencies(output), [{ file: 'vertical3d/tests/CMakeLists.txt', line: 116, target: 'vertical3d-headless' }]);
});

test('failsfirst reads each generator expression that names a target the generate cannot find', () => {
    const output = [
        'CMake Error at moya/tests/CMakeLists.txt:73 (target_compile_definitions):',
        '  Error evaluating generator expression:',
        '',
        '    $<TARGET_FILE:moya_bench>',
        '',
        '  No target "moya_bench"',
        '',
        '',
        '-- Generating done (1.6s)',
    ].join('\r\n');
    assert.deepEqual(missingExpressions(output), [
        { file: 'moya/tests/CMakeLists.txt', line: 73, command: 'target_compile_definitions', expression: '$<TARGET_FILE:moya_bench>' },
    ]);
    assert.deepEqual(missingExpressions('-- Generating done'), []);
});

test('failsfirst drops the whole argument that holds a fragment, and only from its call', () => {
    const text = 'a(x)\ntarget_compile_definitions(t PRIVATE A="$<TARGET_FILE:a>"\n    B="$<TARGET_FILE:b>")\nb("$<TARGET_FILE:b>")\n';
    assert.equal(
        dropArgumentHolding(text, 2, 'target_compile_definitions', '$<TARGET_FILE:b>'),
        'a(x)\ntarget_compile_definitions(t PRIVATE A="$<TARGET_FILE:a>")\nb("$<TARGET_FILE:b>")\n',
    );
    assert.equal(
        dropArgumentHolding(text, 2, 'target_compile_definitions', '$<TARGET_FILE:a>'),
        'a(x)\ntarget_compile_definitions(t PRIVATE\n    B="$<TARGET_FILE:b>")\nb("$<TARGET_FILE:b>")\n',
    );
    assert.equal(dropArgumentHolding(text, 2, 'target_compile_definitions', '$<TARGET_FILE:c>'), null);
    assert.equal(dropArgumentHolding(text, 4, 'target_compile_definitions', '$<TARGET_FILE:b>'), null);
});

test('failsfirst resolves a list entry against its directory, and gives up on another variable', () => {
    assert.equal(sourceOf('api/ui/tests', 'ScreenTest.cpp'), 'api/ui/tests/ScreenTest.cpp');
    assert.equal(sourceOf('api/ui/tests', '${CMAKE_CURRENT_SOURCE_DIR}/ScreenTest.cpp'), 'api/ui/tests/ScreenTest.cpp');
    assert.equal(sourceOf('vertical3d/tests', '../src/app/Thing.cxx'), 'vertical3d/src/app/Thing.cxx');
    assert.equal(sourceOf('api/ui/tests', '${OTHER}/ScreenTest.cpp'), null);
});

test("failsfirst drops a source from its suite's list, quoted or not, and leaves the rest", () => {
    const worktree = mkdtempSync(join(tmpdir(), 'v3d-failsfirst-'));
    try {
        mkdirSync(join(worktree, 'api', 'ui', 'tests'), { recursive: true });
        const file = join(worktree, 'api', 'ui', 'tests', 'CMakeLists.txt');
        writeFileSync(
            file,
            [
                '# A.cpp is named in this comment',
                'v3d_add_test(other A.cpp)',
                'v3d_add_test(ui',
                '    # B.cpp is named in a comment inside the list',
                '    ${CMAKE_CURRENT_SOURCE_DIR}/A.cpp',
                '    "B.cpp"',
                '    C.cpp)',
                '',
            ].join('\n'),
        );
        assert.equal(dropSource(worktree, 'api/ui/tests', 'ui', 'api/ui/tests/B.cpp'), true);
        assert.equal(dropSource(worktree, 'api/ui/tests', 'ui', 'api/ui/tests/A.cpp'), true);
        assert.equal(dropSource(worktree, 'api/ui/tests', 'ui', 'api/ui/tests/Missing.cpp'), false);
        assert.equal(dropSource(worktree, 'api/ui/tests', 'nosuite', 'api/ui/tests/C.cpp'), false);
        assert.equal(dropSource(worktree, 'api/none/tests', 'ui', 'api/none/tests/C.cpp'), false);
        assert.equal(
            readFileSync(file, 'utf8'),
            [
                '# A.cpp is named in this comment',
                'v3d_add_test(other A.cpp)',
                'v3d_add_test(ui',
                '    # B.cpp is named in a comment inside the list',
                '    ',
                '    ',
                '    C.cpp)',
                '',
            ].join('\n'),
        );
    } finally {
        rmSync(worktree, { recursive: true, force: true });
    }
});

const SOURCES = ['api/ui/tests/ScreenTest.cpp', 'api/ui/tests/ThemeTest.cpp', 'api/ui/src/Helper.cxx'];

test('failsfirst names the suite sources that failed to compile, including one outside tests/', () => {
    const output = [
        '[1/3] Building CXX object api/ui/tests/CMakeFiles/v3dtest_ui.dir/ThemeTest.cpp.obj',
        'FAILED: [code=2] api/ui/tests/CMakeFiles/v3dtest_ui.dir/ScreenTest.cpp.obj',
        'FAILED: api/ui/tests/CMakeFiles/v3dtest_ui.dir/__/src/Helper.cxx.obj',
    ].join('\n');
    assert.deepEqual(failedSources(output, 'api/ui/tests', 'ui', SOURCES), ['api/ui/tests/ScreenTest.cpp', 'api/ui/src/Helper.cxx']);
    assert.deepEqual(failedSources('ninja: no work to do.', 'api/ui/tests', 'ui', SOURCES), []);
});

test("failsfirst gives up on a failure that is not one of the suite's own objects", () => {
    const library = 'FAILED: api/ui/CMakeFiles/v3dlib_ui.dir/Screen.cpp.obj\n';
    assert.equal(failedSources(library, 'api/ui/tests', 'ui', SOURCES), null);
    const other = 'FAILED: api/font/tests/CMakeFiles/v3dtest_font.dir/FontTest.cpp.obj\n';
    assert.equal(failedSources(other, 'api/ui/tests', 'ui', SOURCES), null);
});

test('failsfirst names the object an unresolved symbol comes from, by its source', () => {
    const output = [
        'FAILED: api/ui/tests/v3dtest_ui.exe',
        'ScreenTest.cpp.obj : error LNK2019: unresolved external symbol "void __cdecl added(void)"',
        '  api\\ui\\tests\\CMakeFiles\\v3dtest_ui.dir\\ScreenTest.cpp.obj : error LNK2001: unresolved external symbol x',
        'api/ui/tests/v3dtest_ui.exe : fatal error LNK1120: 2 unresolved externals',
    ].join('\r\n');
    assert.deepEqual(failedSources(output, 'api/ui/tests', 'ui', SOURCES), ['api/ui/tests/ScreenTest.cpp']);
});

test('failsfirst gives up on a link error that no one source answers for', () => {
    const exe = 'FAILED: api/ui/tests/v3dtest_ui.exe\n';
    // a library the link cannot open, even beside a symbol a test object leaves unresolved
    assert.equal(failedSources(exe + 'LINK : fatal error LNK1104: cannot open file v3dlib_new.lib\n', 'api/ui/tests', 'ui', SOURCES), null);
    assert.equal(
        failedSources(
            exe +
                'ScreenTest.cpp.obj : error LNK2019: unresolved external symbol z\n' +
                'LINK : fatal error LNK1104: cannot open file v3dlib_new.lib\n',
            'api/ui/tests',
            'ui',
            SOURCES,
        ),
        null,
    );
    // an unresolved symbol in an object no source of the suite makes
    assert.equal(
        failedSources(exe + 'Screen.cpp.obj : error LNK2019: unresolved external symbol y\n', 'api/ui/tests', 'ui', SOURCES),
        null,
    );
    // an object two sources of the same name could have made
    const twins = [...SOURCES, 'api/ui/tests/more/ScreenTest.cpp'];
    assert.equal(
        failedSources(exe + 'ScreenTest.cpp.obj : error LNK2019: unresolved external symbol z\n', 'api/ui/tests', 'ui', twins),
        null,
    );
    // a failed link that names no object
    assert.equal(failedSources(exe, 'api/ui/tests', 'ui', SOURCES), null);
});

test('failsfirst says why a suite that lost sources may not build', () => {
    assert.equal(
        dropNote([
            { source: 'a.cxx', added: true },
            { source: 'b.cxx', added: true },
        ]),
        'the suite needs a.cxx, b.cxx, which the change added',
    );
    assert.equal(
        dropNote([
            { source: 'a.cxx', added: true },
            { source: 'c.cxx', added: false },
        ]),
        'the suite needs a.cxx, which the change added; the suite lists c.cxx, which the worktree does not have',
    );
    assert.equal(dropNote([]), '');
});

/** A case with nothing said about passing without the change, in the given suite. */
function plainCase(suite = 'ui', extra: Partial<Case> = {}): Case {
    return {
        path: 'suite/case',
        suite,
        file: 'f.cpp',
        stated: null,
        claim: null,
        covers: null,
        condition: null,
        result: null,
        note: '',
        ...extra,
    };
}

/** The result and note a run's ending gives a case. */
function classified(done: Partial<Outcome>, c: Case = plainCase()): string {
    classify(c, { error: undefined, status: 1, signal: null, output: '', ...done }, 900);
    return c.note === '' ? String(c.result) : `${String(c.result)} (${c.note})`;
}

test('failsfirst counts only a failure Boost.Test reports as failing', () => {
    assert.equal(classified({ output: '*** 1 failure is detected in the test module "ui"' }), FAILS);
    assert.equal(classified({ output: '*** 3 failures are detected in the test module "ui"' }), FAILS);
    assert.equal(classified({ output: 'f.cpp(12): error: in "suite/case": check x == y has failed' }), FAILS);
    assert.equal(
        classified({ output: 'unknown location(0): fatal error: in "suite/case": memory access violation\nfailure occurred' }),
        FAILS,
    );
    assert.equal(classified({ status: 3221225781, output: '' }), `${NOT_RUN} (exited with 0xC0000135 and reported no failed check)`);
    assert.equal(
        classified({ status: 1, output: 'Test setup error: no test cases matching filter or all test cases were disabled' }),
        `${NOT_RUN} (the binary has no such case)`,
    );
    assert.equal(classified({ status: 200, output: 'Test setup error: test tree is empty' }), `${NOT_RUN} (the binary has no such case)`);
    // a binary that printed something, and died before Boost.Test reported, has not shown a failure
    assert.equal(
        classified({ status: 1, output: 'Running 1 test case...\nloading the device\n' }),
        `${NOT_RUN} (exited with 1 and reported no failed check)`,
    );
});

test('failsfirst reports a passing case as weak unless its doc comment explains it', () => {
    assert.equal(classified({ status: 0 }), PASSES);
    assert.equal(classified({ status: 0 }, plainCase('ui', { stated: 'why' })), PASSES_STATED);
    assert.equal(classified({ status: 0 }, plainCase('ui', { claim: 'abc1234 brought it', covers: 'abc1234def' })), PASSES_COVERS);
    assert.equal(
        classified({ status: 0 }, plainCase('ui', { claim: 'no commit', covers: null })),
        `${PASSES} (its Covers the base: line names no commit the base contains)`,
    );
});

test('failsfirst skips a case only in a suite that may find no device', () => {
    assert.equal(classified({ status: 77 }, plainCase('render_device')), SKIPPED);
    assert.equal(classified({ status: 77 }, plainCase('render_window')), SKIPPED);
    assert.equal(classified({ status: 77 }, plainCase('ui')), `${NOT_RUN} (exited with 77 and reported no failed check)`);
});

test('failsfirst reports a run that timed out or could not start as not run', () => {
    const timedOut = Object.assign(new Error('spawnSync ETIMEDOUT'), { code: 'ETIMEDOUT' });
    assert.equal(classified({ error: timedOut, status: null }), `${NOT_RUN} (timed out after 900s)`);
    assert.equal(classified({ error: new Error('spawnSync x ENOENT'), status: null }), `${NOT_RUN} (could not start: spawnSync x ENOENT)`);
});

test('failsfirst writes an exit status as Windows reports it', () => {
    assert.equal(describeExit(1, null), '1');
    assert.equal(describeExit(0xc0000005, null), '0xC0000005');
    assert.equal(describeExit(-1073741819, null), '0xC0000005');
    assert.equal(describeExit(null, 'SIGTERM'), 'signal SIGTERM');
    assert.equal(describeExit(null, null), 'no status');
});

test('failsfirst reads its options, and refuses a timeout that is not a whole number', () => {
    const defaults = parseOptions([]);
    assert.deepEqual(defaults, {
        base: null,
        commit: null,
        list: false,
        fresh: false,
        scratch: null,
        timeout: 900,
        build: join(ROOT, 'out', 'build', 'x64-Debug'),
    });
    assert.equal(parseOptions(['--help']), null);
    assert.equal(parseOptions(['-h']), null);
    assert.deepEqual(parseOptions(['--base', 'main', '--list', '--timeout', '60', '--build', 'out/build/ci']), {
        base: 'main',
        commit: null,
        list: true,
        fresh: false,
        scratch: null,
        timeout: 60,
        build: join(ROOT, 'out', 'build', 'ci'),
    });
    for (const timeout of ['0', '1.5', '12abc', 'x', '']) {
        assert.throws(() => parseOptions(['--timeout', timeout]), /whole number|usage/, timeout);
    }
    // a negative number reads as an option, which the harness does not take
    assert.throws(() => parseOptions(['--timeout', '-5']), /usage/);
    assert.throws(() => parseOptions(['--base', 'main', '--commit', 'abc', '--nope']), /usage/);
});

test("failsfirst reads a suite's executable from ninja's query of its target", () => {
    const query = ['v3dtest_image:', '  input: phony', '    api/image/tests/v3dtest_image.exe', '  outputs:', '    all', ''].join('\r\n');
    assert.equal(queriedExecutable(query, 'v3dtest_image'), 'api/image/tests/v3dtest_image.exe');
    // ninja writes a path with the separator the generator used
    assert.equal(
        queriedExecutable(query.replace('api/image/tests/', 'api\\image\\tests\\'), 'v3dtest_image'),
        'api/image/tests/v3dtest_image.exe',
    );
    // an input of another name, or a target that is not phony, names no executable
    assert.equal(queriedExecutable(query, 'v3dtest_ui'), null);
    assert.equal(
        queriedExecutable(['v3dtest_image:', '  input: CXX_EXECUTABLE_LINKER', '    a.obj', ''].join('\n'), 'v3dtest_image'),
        null,
    );
    // an output listed after the inputs is not taken for one
    assert.equal(queriedExecutable(['t:', '  input: phony', '  outputs:', '    t.exe', ''].join('\n'), 't'), null);
});

test('failsfirst keeps a second run out of a scratch directory, and takes over a lock left by an ended run', () => {
    const dir = mkdtempSync(join(tmpdir(), 'failsfirst-lock-'));
    try {
        const scratch = join(dir, 'kept');
        const unlock = lockScratch(scratch);
        assert.equal(readFileSync(scratch + '.lock', 'utf8'), String(process.pid));
        assert.throws(() => lockScratch(scratch), /another run/);
        unlock();
        lockScratch(scratch)();
        // no process has this id, so the run that wrote the lock has ended
        writeFileSync(scratch + '.lock', '2147483646');
        const again = lockScratch(scratch);
        assert.equal(readFileSync(scratch + '.lock', 'utf8'), String(process.pid));
        again();
    } finally {
        rmSync(dir, { recursive: true, force: true });
    }
});

test('failsfirst reads --fresh', () => {
    assert.equal(parseOptions(['--fresh'])?.fresh, true);
});

test("failsfirst reads the paths in git's -z output, and skips a rename's old path in a status", () => {
    const status = [' M api/a.h', 'R  api/new.h', 'api/old.h', '?? moya/tests/x y.cxx', ''].join('\0');
    assert.deepEqual(zPaths(status, true), ['api/a.h', 'api/new.h', 'moya/tests/x y.cxx']);
    assert.deepEqual(zPaths(['api/a.h', 'api/b.h', ''].join('\0'), false), ['api/a.h', 'api/b.h']);
    assert.deepEqual(zPaths('', true), []);
});
