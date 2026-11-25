/**
 * Tests for scripts/failures.ts, the check for a failure reported outside the value a call
 * returns.
 *
 * Each test feeds the gate one C++ file and the lines a change added to it. Run them with
 * node --test "scripts/tests/*.test.ts".
 */

import assert from 'node:assert/strict';
import { test } from 'node:test';

import { check } from '../failures.ts';

/** The reports for one C++ file, as "line: rule" strings. null means the whole file is new. */
function failures(text: string, added: number[] | null = null, path = 'api/example/Example.cxx'): string[] {
    return check(path, text, added === null ? null : new Set(added)).map((r) => `${r.number}: ${r.rule}`);
}

test('failures reports a string pointer or reference that carries a problem', () => {
    const text = [
        'bool read(const Blob& blob, std::string* problem);',
        'bool parse(std::string * error);',
        'bool load(std::string& reason);',
        'bool open(int fd, std::string &messages);',
    ].join('\n');
    assert.deepEqual(failures(text), ['1: problem-out', '2: problem-out', '3: problem-out', '4: problem-out']);
});

test('failures does not report a const string, another name, or a member', () => {
    const text = [
        'void say(const std::string& error);',
        'void say(const std::string* problem);',
        'bool word(std::string* out);',
        'std::string* problem_;',
        'bool f(std::string* problems_seen);',
    ].join('\n');
    assert.deepEqual(failures(text), []);
});

test('failures reports a false or null returned in the block that logs an error', () => {
    const text = [
        'bool f() {',
        '    if (!ok) {',
        '        logger_->get()->error("no file {}", name);',
        '        return false;',
        '    }',
        '    if (!mesh) { spdlog::critical("no mesh"); return nullptr; }',
        '    if (!a) {',
        '        logger_->error("a");',
        '        cleanup();',
        '        return {};',
        '    }',
        '    if (!b) {',
        '        log.error("b");',
        '        return std::nullopt;',
        '    }',
        '    logger_->get()->error("c");',
        '    return boost::shared_ptr<Thing>();',
        '}',
    ].join('\n');
    assert.deepEqual(failures(text), [
        '4: logged-failure',
        '6: logged-failure',
        '10: logged-failure',
        '14: logged-failure',
        '17: logged-failure',
    ]);
});

test('failures does not report a return on another path, or a log that is not an error', () => {
    const text = [
        'bool f() {',
        '    if (!ok) {',
        '        logger_->get()->error("no file");',
        '        recover();',
        '    }',
        '    return false;',
        '}',
        'bool g() {',
        '    if (!ok) {',
        '        logger_->get()->warn("slow");',
        '        return false;',
        '    }',
        '    if (!result) {',
        '        return fail(result.error());',
        '    }',
        '    if (!other) {',
        '        note(other.error());',
        '        return false;',
        '    }',
        '    return true;',
        '}',
    ].join('\n');
    assert.deepEqual(failures(text), []);
});

test('failures does not read comments or literals', () => {
    const text = [
        '// bool read(std::string* problem);',
        '/* if (!ok) { logger_->error("x"); return false; } */',
        'const char* s = "std::string* problem";',
        'bool f() {',
        '    say("->error(x)");',
        '    return false;',
        '}',
    ].join('\n');
    assert.deepEqual(failures(text), []);
});

test('failures reads only the added lines, and reports a logged failure on its log when the return is old', () => {
    const text = [
        'bool read(std::string* problem);',
        'bool write(std::string* problem);',
        'bool f() {',
        '    logger_->get()->error("no file");',
        '    return false;',
        '}',
    ].join('\n');
    assert.deepEqual(failures(text, [2]), ['2: problem-out']);
    assert.deepEqual(failures(text, [4]), ['4: logged-failure']);
    assert.deepEqual(failures(text, [5]), ['5: logged-failure']);
    assert.deepEqual(failures(text, [3, 6]), []);
});

test('failures leaves out tests, third-party code, the files on its list and other files', () => {
    const text = 'bool read(std::string* problem);\n';
    for (const path of ['api/type/tests/FailureTest.cxx', 'vendor/x/a.cpp', 'out/build/x/a.h', 'moya/libmoya/light/Ies.h', 'docs/a.md']) {
        assert.deepEqual(failures(text, null, path), [], path);
    }
    assert.deepEqual(failures(text, null, 'vertical3d/src/store/Codec.h'), ['1: problem-out']);
});
