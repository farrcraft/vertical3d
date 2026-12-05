/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/script/Runtime.h>

#include <api/script/Refused.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <chrono>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::script::Runtime;

using Run = std::expected<std::string, v3d::type::Failure>;

/**
 * Why a run stopped, and where, with each part empty or zero when the run did not stop.
 **/
struct Stopped final {
    std::string reason;
    std::string source;
    std::size_t line = 0;
    std::size_t column = 0;
};

/**
 * @return why a run stopped, or nothing in each part when it ran to its end
 **/
Stopped stoppedBy(const Run& run) {
    if (run) {
        return {};
    }
    const v3d::type::Place place = run.error().place.value_or(v3d::type::Place{});
    return { .reason = run.error().reason, .source = place.source, .line = place.line, .column = place.column };
}

/**
 * @return the value a run gave, or why it stopped, so a check that fails shows the reason
 **/
std::string valueOf(const Run& run) {
    return run ? *run : "stopped: " + run.error().reason;
}

BOOST_AUTO_TEST_SUITE(script_runtime_test)

/**
 * A run's value is its last statement's, as a person reads it: a string in quotes, an object as
 * JSON, and nothing for undefined.
 **/
BOOST_AUTO_TEST_CASE(a_run_gives_its_last_value) {
    Runtime runtime;
    BOOST_CHECK_EQUAL(valueOf(runtime.run("1 + 2", "console")), "3");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("'a' + 'b'", "console")), "\"ab\"");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("({ a: [1, true, null] })", "console")), R"({"a":[1,true,null]})");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("let nothing = 1", "console")), "");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("undefined", "console")), "");
    BOOST_CHECK(runtime.run("1", "console").has_value());
}

/**
 * What one run declares, the next can use, and a run's types are stripped before it runs.
 **/
BOOST_AUTO_TEST_CASE(runs_share_one_scope) {
    Runtime runtime;
    BOOST_CHECK(runtime.run("let count: number = 2;\nfunction twice(x: number): number { return x * 2; }", "first").has_value());
    BOOST_CHECK_EQUAL(valueOf(runtime.run("twice(count) as number", "second")), "4");
}

/**
 * A bound function is reached by its path, with its arguments as JSON, and its value returns.
 **/
BOOST_AUTO_TEST_CASE(a_bound_function_is_called_by_its_path) {
    Runtime runtime;
    std::vector<boost::json::array> calls;
    BOOST_CHECK(runtime.bind("timeline.set", [&calls](const boost::json::array& arguments) {
        calls.push_back(arguments);
        return boost::json::value(42);
    }));
    BOOST_CHECK(runtime.bind("timeline.play", [](const boost::json::array&) { return boost::json::value("playing"); }));
    BOOST_CHECK_EQUAL(valueOf(runtime.run("timeline.set({ items: ['Cube'], frame: 24 }, undefined, () => 1)", "console")), "42");
    BOOST_REQUIRE_EQUAL(calls.size(), 1U);
    BOOST_CHECK_EQUAL(boost::json::serialize(calls.front()), R"([{"items":["Cube"],"frame":24},null,null])");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("timeline.play()", "console")), "\"playing\"");

    // a null returned is undefined, so a call with nothing to return comes to nothing
    BOOST_CHECK(runtime.bind("timeline.stop", [](const boost::json::array&) { return boost::json::value(); }));
    BOOST_CHECK_EQUAL(valueOf(runtime.run("timeline.stop()", "console")), "");
    BOOST_CHECK_EQUAL(valueOf(runtime.run("typeof timeline.stop()", "console")), "\"undefined\"");
}

/**
 * A path that is empty, holds an empty name, or passes through something that is not an object
 * binds nothing.
 **/
BOOST_AUTO_TEST_CASE(a_path_that_cannot_hold_a_function_is_refused) {
    Runtime runtime;
    const auto nothing = [](const boost::json::array&) { return boost::json::value(); };
    BOOST_CHECK(!runtime.bind("", nothing));
    BOOST_CHECK(!runtime.bind("a..b", nothing));
    BOOST_CHECK(!runtime.bind("a.", nothing));
    BOOST_CHECK(runtime.run("var number = 1", "console").has_value());
    BOOST_CHECK(!runtime.bind("number.b", nothing));
    BOOST_CHECK(runtime.bind("a", nothing));
}

/**
 * A function that refuses a call throws an Error the script can catch, with its message.
 **/
BOOST_AUTO_TEST_CASE(a_refusal_is_an_error_in_the_script) {
    Runtime runtime;
    BOOST_CHECK(runtime.bind("edit.key", [](const boost::json::array&) -> boost::json::value {
        throw v3d::script::Refused("set key: there is no item called Sphere");
    }));
    BOOST_CHECK_EQUAL(valueOf(runtime.run("try { edit.key(); } catch (e) { e.message }", "console")),
        "\"set key: there is no item called Sphere\"");
    const Stopped problem = stoppedBy(runtime.run("\n  edit.key();", "console"));
    BOOST_CHECK_EQUAL(problem.reason, "Error: set key: there is no item called Sphere");
    BOOST_CHECK_EQUAL(problem.line, 2U);
}

/**
 * An error a script throws is reported with where it arose in the source, and so is one the
 * engine finds reading it.
 **/
BOOST_AUTO_TEST_CASE(an_error_names_where_it_arose) {
    Runtime runtime;
    const Stopped thrown = stoppedBy(runtime.run("let a = 1;\nlet b = 2;\n    missing();", "console"));
    BOOST_CHECK_EQUAL(thrown.reason, "ReferenceError: missing is not defined");
    BOOST_CHECK_EQUAL(thrown.line, 3U);
    BOOST_CHECK_EQUAL(thrown.column, 5U);

    // a source that does not read is found by the stripper, and one that reads but breaks a rule
    // of the language by the engine
    const Stopped unread = stoppedBy(runtime.run("let ok = 1;\nlet x = {;", "console"));
    BOOST_CHECK_EQUAL(unread.reason, "the script cannot be read here");
    BOOST_CHECK_EQUAL(unread.line, 2U);
    const Stopped syntax = stoppedBy(runtime.run("let twice = 1;\nlet twice = 2;", "console"));
    BOOST_CHECK(syntax.reason.starts_with("SyntaxError"));
    BOOST_CHECK_EQUAL(syntax.line, 2U);

    const Stopped plain = stoppedBy(runtime.run("throw 'just text'", "console"));
    BOOST_CHECK_EQUAL(plain.reason, "uncaught \"just text\"");
}

/**
 * Where a run stopped names the source by the name it was run under, whether the engine or the
 * stripper found the fault.
 **/
BOOST_AUTO_TEST_CASE(where_a_run_stopped_names_its_source) {
    Runtime runtime;
    BOOST_CHECK_EQUAL(stoppedBy(runtime.run("\nmissing();", "startup.ts")).source, "startup.ts");
    BOOST_CHECK_EQUAL(stoppedBy(runtime.run("enum E { A }", "startup.ts")).source, "startup.ts");
}

/**
 * A source that cannot be stripped does not run, and says where and why.
 **/
BOOST_AUTO_TEST_CASE(a_source_that_cannot_be_stripped_does_not_run) {
    Runtime runtime;
    int calls = 0;
    BOOST_CHECK(runtime.bind("touch", [&calls](const boost::json::array&) {
        calls++;
        return boost::json::value();
    }));
    const Stopped problem = stoppedBy(runtime.run("touch();\nenum E { A }", "console"));
    BOOST_CHECK(problem.reason.starts_with("an enum cannot be erased"));
    BOOST_CHECK_EQUAL(problem.line, 2U);
    BOOST_CHECK_EQUAL(calls, 0);
}

/**
 * A run past its time limit is stopped, and the runtime runs again after it.
 **/
BOOST_AUTO_TEST_CASE(a_run_past_its_time_is_stopped) {
    Runtime runtime;
    runtime.limit(std::chrono::milliseconds(50));
    const Stopped problem = stoppedBy(runtime.run("for (;;) {}", "console"));
    BOOST_CHECK(problem.reason.starts_with("the script was stopped"));
    BOOST_CHECK_EQUAL(valueOf(runtime.run("2 * 3", "console")), "6");
}

/**
 * A run that recurses without end is stopped at the runtime's stack limit.
 **/
BOOST_AUTO_TEST_CASE(a_run_past_its_stack_is_stopped) {
    Runtime runtime;
    const Stopped problem = stoppedBy(runtime.run("function down(n) { return down(n + 1) + 1; } down(0)", "console"));
    BOOST_CHECK(problem.reason.starts_with("RangeError") || problem.reason.starts_with("InternalError") ||
        problem.reason.starts_with("the script was stopped"));
    BOOST_CHECK_EQUAL(valueOf(runtime.run("'still here'", "console")), "\"still here\"");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
