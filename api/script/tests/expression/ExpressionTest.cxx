/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/script/expression/Expression.h>

#include <api/script/expression/Result.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::script::expression::Expression;
using v3d::script::expression::Result;

using Names = std::vector<std::string>;
using Parsed = std::expected<Expression, v3d::type::Failure>;

/**
 * A text that is refused over a and b, why, and the column it is refused at.
 **/
struct Refusal final {
    std::string text;
    std::string reason;
    std::size_t column = 0;
};

/**
 * @return why a text was refused and where, as line:column: reason, or nothing when it was read
 **/
std::string refusedBy(const Parsed& parsed) {
    if (parsed) {
        return {};
    }
    const v3d::type::Place place = parsed.error().place.value_or(v3d::type::Place{});
    return std::to_string(place.line) + ":" + std::to_string(place.column) + ": " + parsed.error().reason;
}

/**
 * Check that each text is refused for its reason, at its column of the first line.
 **/
void refuses(const std::vector<Refusal>& refusals) {
    for (const Refusal& each : refusals) {
        BOOST_TEST_CONTEXT(each.text) {
            BOOST_CHECK_EQUAL(refusedBy(Expression::parse(each.text, { "a", "b" })), "1:" + std::to_string(each.column) + ": " + each.reason);
        }
    }
}

/**
 * @return a text written many times over
 **/
std::string times(std::size_t count, const std::string& text) {
    std::string out;
    for (std::size_t each = 0; each < count; ++each) {
        out += text;
    }
    return out;
}

BOOST_AUTO_TEST_SUITE(script_expression_test)

/**
 * An expression runs on a value for each input, and names the inputs it reads.
 **/
BOOST_AUTO_TEST_CASE(an_expression_runs_on_its_inputs) {
    const Parsed parsed = Expression::parse("0.5 * turn + Math.max(left, right) - turn", { "left", "unused", "right", "turn" });
    BOOST_REQUIRE_EQUAL(refusedBy(parsed), "");
    BOOST_TEST(parsed->reads() == (Names{ "turn", "left", "right" }), boost::test_tools::per_element());
    const Result result = parsed->run(std::array<double, 4>{ 3.0, 100.0, 7.0, 4.0 });
    BOOST_CHECK_EQUAL(result.value, 5.0);
    BOOST_CHECK(result.finite);

    const Parsed constant = Expression::parse("2", {});
    BOOST_REQUIRE_EQUAL(refusedBy(constant), "");
    BOOST_CHECK(constant->reads().empty());
    BOOST_CHECK_EQUAL(constant->run({}).value, 2.0);
}

/**
 * A run with a value too few or too many throws.
 **/
BOOST_AUTO_TEST_CASE(a_run_needs_a_value_for_each_input) {
    const Parsed parsed = Expression::parse("a", { "a", "b" });
    BOOST_REQUIRE_EQUAL(refusedBy(parsed), "");
    BOOST_CHECK_THROW(std::ignore = parsed->run(std::array<double, 1>{ 1.0 }), std::invalid_argument);
    BOOST_CHECK_THROW(std::ignore = parsed->run(std::array<double, 3>{ 1.0, 2.0, 3.0 }), std::invalid_argument);
}

/**
 * A division by zero gives an infinity or NaN, as TypeScript does, and the result says that it is
 * not finite. A part that is not finite does not matter when the value is.
 **/
BOOST_AUTO_TEST_CASE(a_result_that_is_not_finite_says_so) {
    const Parsed divides = Expression::parse("a / b", { "a", "b" });
    BOOST_REQUIRE_EQUAL(refusedBy(divides), "");
    BOOST_CHECK_EQUAL(divides->run(std::array<double, 2>{ 1.0, 0.0 }).value, std::numeric_limits<double>::infinity());
    BOOST_CHECK(!divides->run(std::array<double, 2>{ 1.0, 0.0 }).finite);
    BOOST_CHECK_EQUAL(divides->run(std::array<double, 2>{ -1.0, 0.0 }).value, -std::numeric_limits<double>::infinity());
    BOOST_CHECK(!divides->run(std::array<double, 2>{ -1.0, 0.0 }).finite);
    BOOST_CHECK(std::isnan(divides->run(std::array<double, 2>{ 0.0, 0.0 }).value));
    BOOST_CHECK(!divides->run(std::array<double, 2>{ 0.0, 0.0 }).finite);
    BOOST_CHECK(divides->run(std::array<double, 2>{ 1.0, 2.0 }).finite);

    const Parsed held = Expression::parse("Math.min(a / b, 3)", { "a", "b" });
    BOOST_REQUIRE_EQUAL(refusedBy(held), "");
    BOOST_CHECK_EQUAL(held->run(std::array<double, 2>{ 1.0, 0.0 }).value, 3.0);
    BOOST_CHECK(held->run(std::array<double, 2>{ 1.0, 0.0 }).finite);
}

/**
 * What is not arithmetic is refused at the place it begins: a call, an assignment, a string, a
 * comment, and a name that is not an input.
 **/
BOOST_AUTO_TEST_CASE(what_is_not_arithmetic_is_refused) {
    refuses({
        { "a + c", "c is not an input", 5 },
        { "1 + undefined", "undefined is not an input", 5 },
        { "print(a)", "Cannot call print: expected a function of Math, such as Math.max", 1 },
        { "2 * a(1)", "Cannot call a: expected a function of Math, such as Math.max", 5 },
        { "Math.random()", "An expression cannot use Math.random", 6 },
        { "a + Math.imul(a, b)", "An expression cannot use Math.imul", 10 },
        { "a = 1", "An expression cannot set a value with =", 3 },
        { "a += 1", "An expression cannot set a value with +=", 3 },
        { "a++", "An expression cannot set a value with ++", 2 },
        { "1 + --a", "An expression cannot set a value with --", 5 },
        { "a + 'b'", "An expression cannot hold a string", 5 },
        { "\"b", "An expression cannot hold a string", 1 },
        { "`b${a}`", "An expression cannot hold a string", 1 },
        { "a // half", "An expression cannot hold a comment", 3 },
        { "/* half */ a", "An expression cannot hold a comment", 1 },
        { "a /* half", "An expression cannot hold a comment", 3 },
        { "#!a", "Unexpected #: expected a value", 1 },
        { "a && b", "An expression does not have the operator &&", 3 },
        { "!a", "An expression does not have the operator !", 1 },
        { "a >> b", "An expression does not have the operator >>", 3 },
        { "a >>> b", "An expression does not have the operator >>>", 3 },
        { "a >>= b", "An expression cannot set a value with >>=", 3 },
        { "a, b", "Unexpected ,: expected an operator", 2 },
        { "a;", "Unexpected ;: expected an operator", 2 },
        { "a.b", "Unexpected .: expected an operator", 2 },
        { "a b", "Unexpected b: expected an operator", 3 },
        { "/b/ + a", "Unexpected /: expected a value", 1 },
    });
}

/**
 * Text that stops short or is put together wrongly is refused where it goes wrong.
 **/
BOOST_AUTO_TEST_CASE(what_does_not_read_is_refused) {
    refuses({
        { "", "The expression ends early: expected a value", 1 },
        { "a +", "The expression ends early: expected a value", 4 },
        { "(a", "The expression ends early: expected a )", 3 },
        { "a)", "Unexpected ): expected an operator", 2 },
        { "a ? b", "The expression ends early: expected the : of a choice", 6 },
        { "Math", "The expression ends early: expected the . of a member of Math", 5 },
        { "Math.1", "Unexpected .1: expected the . of a member of Math", 5 },
        { "Math.(a)", "Unexpected (: expected the name of a member of Math", 6 },
        { "Math.sin", "The expression ends early: expected the ( of a call", 9 },
        { "Math.sin(a b)", "Unexpected b: expected a , or a )", 12 },
        { "Math.sin()", "Math.sin is given 0 numbers: expected 1", 6 },
        { "Math.sin(a, b)", "Math.sin is given 2 numbers: expected 1", 6 },
        { "Math.atan2(a)", "Math.atan2 is given 1 numbers: expected 2", 6 },
        { "-a ** b", "A sign comes before a power: expected brackets, such as -(a ** b) or (-a) ** b", 4 },
        { "0x10", "Could not read the number 0x10: expected a decimal, such as 12, 0.5 or 1e-3", 1 },
        { "010", "Could not read the number 010: expected a decimal, such as 12, 0.5 or 1e-3", 1 },
        { "1_000", "Could not read the number 1_000: expected a decimal, such as 12, 0.5 or 1e-3", 1 },
        { "1n", "Could not read the number 1n: expected a decimal, such as 12, 0.5 or 1e-3", 1 },
        { "1 + 2e", "Could not read the number 2e: expected a decimal, such as 12, 0.5 or 1e-3", 5 },
        { "1.2.3", "Could not read the number 1.2.3: expected a decimal, such as 12, 0.5 or 1e-3", 1 },
        { "1e999", "1e999 is too large or too small for a number", 1 },
        { "1e-999", "1e-999 is too large or too small for a number", 1 },
    });
    BOOST_CHECK_EQUAL(refusedBy(Expression::parse("a +\n  c", { "a" })), "2:3: c is not an input");
}

/**
 * A comparison is refused where TypeScript's types take only a number.
 **/
BOOST_AUTO_TEST_CASE(a_comparison_is_not_a_number) {
    const std::string number = "A comparison is not a number: expected a choice, such as (a > b ? 1 : 0)";
    const std::string kinds = "A choice is between a number and a comparison: expected two of one kind";
    refuses({
        { "a > b", number, 1 },
        { "1 + (a > b)", number, 5 },
        { "(a > b) * 2", number, 1 },
        { "a < b < 1", number, 1 },
        { "(a > b) ** 2", number, 1 },
        { "2 ** (a > b)", number, 6 },
        { "Math.max(1, a > b)", number, 13 },
        { "(a > b) == 1", "A number is compared with a comparison: expected two of one kind", 9 },
        { "a ? 1 : a > b", kinds, 9 },
        { "a ? 1 : b ? a > b : 2", kinds, 13 },
    });
}

/**
 * An input whose name could not be written in an expression is refused, and so is a name given
 * twice.
 **/
BOOST_AUTO_TEST_CASE(an_input_has_a_name_that_can_be_written) {
    for (const std::string name : { "", "2nd", "left arm", "a.b", "Math", "NaN", "class", "yield", "\xC3\xA9" }) {
        BOOST_CHECK_EQUAL(refusedBy(Expression::parse("1", { name })), "0:0: An input cannot be named \"" + name +
            "\": expected letters, digits, _ and $, not starting with a digit, that are not a word of TypeScript");
    }
    BOOST_CHECK_EQUAL(refusedBy(Expression::parse("1", { "a", "b", "a" })), "0:0: Two inputs are named a");
    BOOST_CHECK_EQUAL(refusedBy(Expression::parse("_2 + $ + of", { "_2", "$", "of" })), "");
}

/**
 * Text nested past the limit is refused, in each way it can nest, however long it is. Text that is
 * long without nesting is read.
 **/
BOOST_AUTO_TEST_CASE(text_nested_without_end_is_refused) {
    const std::string deep = "The expression nests too deep: expected at most 32 levels";
    BOOST_CHECK_EQUAL(refusedBy(Expression::parse(times(32, "(") + "a" + times(32, ")"), { "a" })), "");
    refuses({
        { times(33, "(") + "a" + times(33, ")"), deep, 34 },
        { times(200000, "("), deep, 34 },
        { times(200000, "- ") + "a", deep, 67 },
        { times(200000, "a ** ") + "a", deep, 166 },
        { times(200000, "a ? "), deep, 133 },
        { times(200000, "Math.sin("), deep, 298 },
    });

    const Parsed sum = Expression::parse(times(20000, "a + ") + "a", { "a" });
    BOOST_REQUIRE_EQUAL(refusedBy(sum), "");
    BOOST_CHECK_EQUAL(sum->run(std::array<double, 1>{ 1.0 }).value, 20001.0);
    const Parsed chain = Expression::parse(times(20000, "a == 1 ? 2 : ") + "3", { "a" });
    BOOST_REQUIRE_EQUAL(refusedBy(chain), "");
    BOOST_CHECK_EQUAL(chain->run(std::array<double, 1>{ 1.0 }).value, 2.0);
    BOOST_CHECK_EQUAL(chain->run(std::array<double, 1>{ 0.0 }).value, 3.0);
}

/**
 * The deepest expression, with a value waiting at every operator of every level, runs.
 **/
BOOST_AUTO_TEST_CASE(the_deepest_expression_runs) {
    const std::string level = "+(1 == 1 ? 1 < 2 : 1 > 2) + 1 * Math.max(1, ";
    const Parsed parsed = Expression::parse(times(30, level) + "a" + times(30, ")"), { "a" });
    BOOST_REQUIRE_EQUAL(refusedBy(parsed), "");
    BOOST_CHECK_EQUAL(parsed->run(std::array<double, 1>{ 5.0 }).value, 35.0);

    // a power, a sign and a bracket make each of these a level of three
    const std::string held = "1 < 2 == 1 < 1 + 1 * 1 ** +(";
    const Parsed waiting = Expression::parse("+(" + times(10, held) + "a" + times(10, ")") + ")", { "a" });
    BOOST_REQUIRE_EQUAL(refusedBy(waiting), "");
    BOOST_CHECK_EQUAL(waiting->run(std::array<double, 1>{ 5.0 }).value, 1.0);
}

/**
 * One expression runs on many threads at once, each with values of its own, and gives each what it
 * gives alone.
 *
 * Passes before the change: the threads share one expression, and the change adds expressions.
 **/
BOOST_AUTO_TEST_CASE(one_expression_runs_on_many_threads) {
    constexpr std::size_t THREADS = 8;
    constexpr int RUNS = 5000;
    const Parsed parsed = Expression::parse("a > b ? Math.hypot(a, b) * 2 : Math.max(a, b, 3) - a / 4", { "a", "b" });
    BOOST_REQUIRE_EQUAL(refusedBy(parsed), "");
    std::array<int, THREADS> wrong{};
    std::vector<std::thread> threads;
    threads.reserve(THREADS);
    for (std::size_t thread = 0; thread < THREADS; ++thread) {
        threads.emplace_back([&parsed, &wrong, copy = *parsed, thread]() {
            for (int each = 0; each < RUNS; ++each) {
                const double x = each % 100;
                const auto y = static_cast<double>(thread * 10);
                const double expected = x > y ? std::hypot(x, y) * 2.0 : std::fmax(std::fmax(x, y), 3.0) - (x / 4.0);
                const std::array<double, 2> values{ x, y };
                if (parsed->run(values).value != expected || copy.run(values).value != expected) {
                    ++wrong[thread];
                }
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    for (const int count : wrong) {
        BOOST_CHECK_EQUAL(count, 0);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
