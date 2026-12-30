/**
 * Tests for scripts/threads.ts, the check of the thread sanitizer's list of sources.
 *
 * Each test gives the gate a project and the text of the files it names. Run them with npm test.
 */

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import * as path from 'node:path';
import { test } from 'node:test';

import { ROOT } from '../../lib/tree.ts';
import { type Exception, PROJECT, defines, findings, listed } from '../../threads.ts';

const SCENE = 'vertical3d/src/scene/';

/** The text of a project that lists the given sources of the scene. */
function project(...sources: string[]): string {
    return [
        'get_filename_component(V3D_TREE "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)',
        'set(scene "${V3D_TREE}/vertical3d/src/scene")',
        'add_executable(v3dtest_threads',
        ...sources.map((source) => `\t"\${scene}/${source}"`),
        ')',
    ].join('\n');
}

/** The findings for a project and the files of the scene, as "path:line: rule" strings. */
function threads(sources: string[], files: Record<string, string>, exceptions: Exception[] = []): string[] {
    const read = (file: string) => (file.startsWith(SCENE) ? (files[file.slice(SCENE.length)] ?? null) : null);
    return findings(project(...sources), read, exceptions).map((f) => `${f.path.replace(SCENE, '')}:${f.line}: ${f.rule}`);
}

const TARGETS = 'namespace v3d::editor::scene::deform {\n\nbool holdShape(int shape) {\n    return shape > 0;\n}\n\n};\n';

test('threads reads the sources a project lists, through its variables', () => {
    assert.deepEqual(listed(project('Units.cxx', 'deform/Stack.cxx')), [`${SCENE}Units.cxx`, `${SCENE}deform/Stack.cxx`]);
});

test('threads reads the sources of the real project', () => {
    const sources = listed(readFileSync(path.join(ROOT, PROJECT), 'utf8'));
    assert.ok(sources.includes(`${SCENE}evaluation/Evaluator.cxx`));
    assert.ok(sources.every((source) => !source.includes('$')));
});

test('threads refuses a project that lists nothing', () => {
    assert.throws(() => threads([], {}), /lists no sources/);
});

test('threads reports a listed source that calls a function of one left out', () => {
    const files = { 'a/Points.cxx': '#include "../deform/Targets.h"\n\nvoid f() {\n    holdShape(1);\n}\n', 'deform/Targets.cxx': TARGETS };
    assert.deepEqual(threads(['a/Points.cxx'], files), ['a/Points.cxx:1: unlisted']);
    assert.deepEqual(threads(['a/Points.cxx', 'deform/Targets.cxx'], files), []);
});

test('threads reads an include by its path from the root, and a source named .cpp', () => {
    const files = {
        'Points.cxx': '#include <vertical3d/src/scene/deform/Targets.h>\nint a = holdShape(1);\n',
        'deform/Targets.cpp': TARGETS,
    };
    assert.deepEqual(threads(['Points.cxx'], files), ['Points.cxx:1: unlisted']);
});

test('threads reports a listed source that names a class whose members are left out', () => {
    const files = { 'Stack.cxx': '#include "Cage.h"\nvoid f() {\n    const Cage cage;\n}\n', 'Cage.cxx': 'Cage::~Cage() {\n}\n' };
    assert.deepEqual(threads(['Stack.cxx'], files), ['Stack.cxx:1: unlisted']);
});

test('threads does not report an include that is only for a type, or one in a comment', () => {
    const type = '#include "Targets.h"\nstd::size_t f(const Target& target) {\n    return target.size; // not holdShape\n}\n';
    assert.deepEqual(threads(['Points.cxx'], { 'Points.cxx': type, 'Targets.cxx': TARGETS }), []);
    const comment = '// #include "Targets.h"\nint a = holdShape(1);\n';
    assert.deepEqual(threads(['Points.cxx'], { 'Points.cxx': comment, 'Targets.cxx': TARGETS }), []);
});

test('threads does not take a member the source defines for a function of the same name', () => {
    const files = {
        'Stack.cxx': '#include "Binding.h"\nbool Stack::bind(int id) {\n    return id > 0;\n}\n',
        'Binding.cxx': 'int bind(int a) {\n}\n',
    };
    assert.deepEqual(threads(['Stack.cxx'], files), []);
});

test('threads reads the header beside a listed source for the classes it holds, and not for functions', () => {
    const files = {
        'Joint.cxx': '#include "Joint.h"\n',
        'Joint.h': '#include "Bone.h"\n#include "Binding.h"\nclass Joint final : public Bone {\n    bool bind(int id);\n};\n',
        'Bone.cxx': 'Bone::Bone() {\n}\n',
        'Binding.cxx': 'int bind(int a) {\n}\n',
    };
    assert.deepEqual(threads(['Joint.cxx'], files), ['Joint.h:1: unlisted']);
});

test('threads takes a source that defines an operator, or nothing it can read, as needed', () => {
    const user = '#include "Units.h"\n';
    assert.deepEqual(threads(['A.cxx'], { 'A.cxx': user, 'Units.cxx': 'int f() {\n}\nbool operator==(const A& a, const A& b) {\n}\n' }), [
        'A.cxx:1: unlisted',
    ]);
    assert.deepEqual(threads(['A.cxx'], { 'A.cxx': user, 'Units.cxx': 'MACRO\n' }), ['A.cxx:1: unlisted']);
});

test('threads reports a listed source that is not in the tree', () => {
    assert.deepEqual(threads(['Gone.cxx'], {}), [`${PROJECT}:null: missing`]);
});

test('threads leaves out what an exception excuses, and reports one that excuses nothing', () => {
    const files = { 'Points.cxx': '#include "Targets.h"\nint a = holdShape(1);\n', 'Targets.cxx': TARGETS };
    const exception = { source: `${SCENE}Points.cxx`, unlisted: `${SCENE}Targets.cxx`, reason: 'a test' };
    assert.deepEqual(threads(['Points.cxx'], files, [exception]), []);
    assert.deepEqual(threads(['Points.cxx', 'Targets.cxx'], files, [exception]), ['scripts/threads.ts:null: exception']);
});

test('threads reads the names a source defines outside its unnamed namespace', () => {
    const text = [
        'namespace v3d::a {',
        'namespace {',
        'int hidden(int a) {',
        '    return a;',
        '}',
        '};  // namespace',
        'using v3d::b::c;',
        'const std::vector<Deformer>& Stack::deformers() const noexcept {',
        '    return inner(1);',
        '}',
        'std::expected<void, v3d::type::Failure> fits(const Binding& binding) {',
        '}',
        'const int Pool::SPARE = 1;',
        '};  // namespace v3d::a',
    ].join('\n');
    const defined = defines(text);
    assert.deepEqual([...(defined?.names ?? [])].toSorted(), ['Pool', 'SPARE', 'Stack', 'deformers', 'fits']);
    assert.deepEqual([...(defined?.classes ?? [])].toSorted(), ['Pool', 'Stack']);
});
