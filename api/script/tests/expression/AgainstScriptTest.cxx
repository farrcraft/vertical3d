/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/script/Runtime.h>
#include <api/script/expression/Expression.h>
#include <api/type/Failure.h>

#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::script::Runtime;
using v3d::script::expression::Expression;

using Numbers = std::vector<double>;

constexpr double INFINITE = std::numeric_limits<double>::infinity();
constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();

/**
 * Numbers at the edges of what the operators and functions tell apart.
 **/
constexpr std::array<double, 22> EDGES{ 0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 0.49999999999999994, 1.5, -2.5, 3.0, -7.25, 0.1, 57.29577951308232, 1e-9, -1e9,
4503599627370495.5, 1e300, -1e300, std::numeric_limits<double>::denorm_min(), INFINITE, -INFINITE, NOT_A_NUMBER };

/**
 * Runs expressions over a, b and c both ways, as an expression and as a script on QuickJS.
 **/
class Both final {
 public:
    /**
     * @param numbers what each of a, b and c is given, in every combination
     **/
    explicit Both(const Numbers& numbers) :
        numbers_(numbers) {
        runtime_.limit(std::chrono::minutes(1));
        std::string given;
        for (const double number : numbers) {
            given += std::to_string(std::bit_cast<std::uint64_t>(number)) + "n,";
        }
        const std::expected<std::string, v3d::type::Failure> begun = runtime_.run(
            "const bits = new BigUint64Array([" + given + "]), numbers = new Float64Array(bits.buffer);\n"
            "const one = new Float64Array(1), oneBits = new BigUint64Array(one.buffer);\n"
            "function all(made) {\n"
            "    let out = '';\n"
            "    for (const a of numbers) for (const b of numbers) for (const c of numbers) {\n"
            "        one[0] = made(a, b, c);\n"
            "        out += (Number.isNaN(one[0]) ? 'nan' : oneBits[0].toString(16)) + ' ';\n"
            "    }\n"
            "    return out;\n"
            "}", "begin");
        BOOST_REQUIRE_MESSAGE(begun.has_value(), (begun ? "" : begun.error().reason));
    }

    /**
     * @return where an expression and QuickJS first differ for a text, or nothing when they agree
     **/
    std::string difference(const std::string& text) {
        const std::expected<Expression, v3d::type::Failure> parsed = Expression::parse(text, { "a", "b", "c" });
        if (!parsed) {
            return text + " is refused: " + parsed.error().describe();
        }
        const std::expected<std::string, v3d::type::Failure> script = runtime_.run("all((a, b, c) => " + text + ")", "script");
        if (!script) {
            return text + " is refused by QuickJS: " + script.error().describe();
        }
        std::size_t at = 1;     // past the quote
        for (const double a : numbers_) {           // NOLINT(readability-identifier-length) - the input's name
            for (const double b : numbers_) {       // NOLINT(readability-identifier-length)
                for (const double c : numbers_) {   // NOLINT(readability-identifier-length)
                    const std::size_t end = script->find(' ', at);
                    const std::string theirs = script->substr(at, end - at);
                    const std::string ours = bitsOf(parsed->run(Numbers{ a, b, c }).value);
                    if (ours != theirs) {
                        std::ostringstream out;
                        out << text << " at " << a << ", " << b << ", " << c << " gives " << ours << ": expected " << theirs;
                        return out.str();
                    }
                    at = end + 1;
                }
            }
        }
        return {};
    }

 private:
    /**
     * @return the bits of a number in hexadecimal, which tell 0 from -0, or nan for every NaN
     **/
    static std::string bitsOf(double number) {
        if (std::isnan(number)) {
            return "nan";
        }
        std::array<char, 16> digits{};
        const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), std::bit_cast<std::uint64_t>(number), 16);
        return { digits.data(), written.ptr };
    }

    Numbers numbers_;
    Runtime runtime_;
};

/**
 * Writes expressions at random, with few brackets, so that the precedences are tried.
 **/
class Author final {
 public:
    std::string number(int depth) {
        switch (depth == 0 ? 0 : pick(7)) {
            case 1:
                return number(depth - 1) + any({ " + ", "-", " * ", " / ", "%" }) + leaf();
            case 2:
                return leaf() + any({ "+ ", " - ", "*", "/", " % " }) + number(depth - 1);
            case 3:
                // a sign may not stand before the left side of a second power
                return leaf() + " ** " + (pick(2) == 0 ? "-" + leaf() + any({ " * ", "+" }) : leaf() + any({ " * ", " ** ", " + " })) + leaf();
            case 4:
                return "(" + condition(depth - 1) + " ? " + number(depth - 1) + " : " + condition(depth - 1) + " ? " + number(depth - 1) + " : " +
                    number(depth - 1) + ")";
            case 5:
                return any({ "-", "+" }) + "(" + (pick(2) == 0 ? number(depth - 1) : condition(depth - 1)) + ")";
            case 6:
                return any({ "Math.max", "Math.min", "Math.hypot" }) + "(" + number(depth - 1) + ", " + number(depth - 1) + "," + leaf() + ")";
            default:
                return leaf();
        }
    }

 private:
    std::string leaf() {
        return any({ "a", "b", "c", "2", "0.5", ".25", "3.", "1e-3", "Math.PI", "(a - b)", "Math.sin(c)" });
    }

    std::string condition(int depth) {
        const std::string compared = number(depth) + any({ " < ", ">", " <= ", ">=", " == ", "!=", " === ", "!==" }) + number(depth);
        return pick(3) == 0 ? "a < b" + any({ " == ", " !== " }) + "(" + compared + ")" : compared;
    }

    std::string any(const std::vector<std::string>& choices) {
        return choices[pick(choices.size())];
    }

    std::size_t pick(std::size_t count) {
        return random_() % count;
    }

    // NOLINTNEXTLINE(bugprone-random-generator-seed) - each run writes the same expressions
    std::mt19937 random_{ 364 };
};

BOOST_AUTO_TEST_SUITE(script_expression_against_script_test)

/**
 * Each operator gives the bits QuickJS gives, for every pair of numbers at the edges.
 **/
BOOST_AUTO_TEST_CASE(each_operator_gives_what_quickjs_gives) {
    Both both({ EDGES.begin(), EDGES.end() });
    for (const std::string text : { "a + b", "a - b", "a * b", "a / b", "a % b", "a ** b", "-a", "+a", "a ? b : c" }) {
        BOOST_CHECK_EQUAL(both.difference(text), "");
    }
    for (const std::string compares : { "<", "<=", ">", ">=", "==", "!=", "===", "!==" }) {
        BOOST_CHECK_EQUAL(both.difference("a " + compares + " b ? 1 : 2"), "");
        BOOST_CHECK_EQUAL(both.difference("-(a" + compares + "b)"), "");
    }
}

/**
 * Each function and constant of Math gives the bits QuickJS gives.
 **/
BOOST_AUTO_TEST_CASE(each_function_gives_what_quickjs_gives) {
    Both both({ EDGES.begin(), EDGES.end() });
    for (const std::string name : { "abs", "acos", "acosh", "asin", "asinh", "atan", "atanh", "cbrt", "ceil", "cos", "cosh", "exp", "expm1",
        "floor", "log", "log10", "log1p", "log2", "round", "sign", "sin", "sinh", "sqrt", "tan", "tanh", "trunc" }) {
        BOOST_CHECK_EQUAL(both.difference("Math." + name + "(a)"), "");
        BOOST_CHECK_EQUAL(both.difference("Math." + name + "(a / 3 + b)"), "");
    }
    for (const std::string name : { "atan2", "pow" }) {
        BOOST_CHECK_EQUAL(both.difference("Math." + name + "(a, b)"), "");
    }
    for (const std::string name : { "hypot", "max", "min" }) {
        for (const std::string given : { "()", "(a)", "(a, b)", "(a, b, c)", "(c, 1, a, b)" }) {
            BOOST_CHECK_EQUAL(both.difference(std::string("Math.").append(name).append(given)), "");
        }
    }
    for (const std::string name : { "E", "LN10", "LN2", "LOG10E", "LOG2E", "PI", "SQRT1_2", "SQRT2" }) {
        BOOST_CHECK_EQUAL(both.difference("Math." + name), "");
    }
}

/**
 * Operators apply in TypeScript's order, and a literal is the number TypeScript reads.
 **/
BOOST_AUTO_TEST_CASE(precedence_is_typescripts) {
    Both both({ 0.0, -3.0, 0.7, 2.0, NOT_A_NUMBER });
    for (const std::string text : { "a - b - c", "a / b / c", "a ** b ** c", "a ** -b", "(-a) ** b", "-(a ** b)", "a - -b", "a+ +b", "- -a",
        "a + b * c", "a * b % c", "a < b == b < c ? 1 : 0", "a ? b : c ? a : 2", "a ? b ? 1 : 2 : 3", "a?.5:b", "a>=-1 ? b : c",
        "a > b ? b < c ? 1 : 2 : a >= c ? 3 : 4", "a\n + b", "0.1 + 0.2", "1e3 + .5 + 5. + 1E-2 + 2.5e+1", "0", "123456789012345678901234567890" }) {
        BOOST_CHECK_EQUAL(both.difference(text), "");
    }
}

/**
 * Expressions written at random give the bits QuickJS gives.
 **/
BOOST_AUTO_TEST_CASE(random_expressions_give_what_quickjs_gives) {
    Both both({ 0.0, -1.0, 0.3, 2.0, 45.5, INFINITE });
    Author author;
    for (int each = 0; each < 400; ++each) {
        BOOST_CHECK_EQUAL(both.difference(author.number(4)), "");
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
