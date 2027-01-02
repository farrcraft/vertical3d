/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parser.h"

#include <api/script/internal/Lexeme.h>
#include <api/script/internal/Scanner.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Function.h"
#include "Operator.h"
#include "Program.h"
#include "Step.h"

namespace v3d::script::expression::internal {

namespace {

using v3d::script::internal::Lexeme;
using v3d::script::internal::Scanner;
using v3d::script::internal::Token;

/**
 * The words that cannot name an input: TypeScript's reserved words, those it reserves in strict
 * code, and the values and objects that every script has.
 **/
constexpr std::array<std::string_view, 53> RESERVED{ "Infinity", "Math", "NaN", "arguments", "await", "break", "case", "catch", "class",
"const", "continue", "debugger", "default", "delete", "do", "else", "enum", "eval", "export", "extends", "false", "finally", "for",
"function", "if", "implements", "import", "in", "instanceof", "interface", "let", "new", "null", "package", "private", "protected",
"public", "return", "static", "super", "switch", "this", "throw", "true", "try", "typeof", "undefined", "var", "void", "while", "with",
"yield", "globalThis" };

/**
 * The operators that set what is on their left.
 **/
constexpr std::array<std::string_view, 18> SETTERS{ "=", "+=", "-=", "*=", "/=", "%=", "**=", "<<=", ">>=", ">>>=", "&=", "|=", "^=", "&&=", "||=",
"?\?=", "++", "--" };

/**
 * The operators of TypeScript that an expression does not have and that set nothing.
 **/
constexpr std::array<std::string_view, 11> ABSENT{ "&&", "||", "??", "!", "~", "&", "|", "^", "<<", ">>", ">>>" };

/**
 * @return whether a byte is an ascii digit
 **/
bool digit(char letter) noexcept {
    return letter >= '0' && letter <= '9';
}

/**
 * @return whether an input may have a name
 **/
bool nameable(std::string_view name) {
    const bool spelled = std::ranges::all_of(name, [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || digit(letter) || letter == '_' || letter == '$';
    });
    return spelled && !name.empty() && !digit(name.front()) && !std::ranges::contains(RESERVED, name);
}

};  // namespace

/**
 **/
Parser::Parser(std::string_view text, const std::vector<std::string>& inputs) :
    text_(text),
    inputs_(inputs) {
}

/**
 **/
std::expected<Program, v3d::type::Failure> Parser::run() {
    if (std::expected<void, v3d::type::Failure> names = named(); !names) {
        return std::unexpected(std::move(names.error()));
    }
    if (std::expected<void, v3d::type::Failure> tokens = scan(); !tokens) {
        return std::unexpected(std::move(tokens.error()));
    }
    program_.inputs = inputs_.size();
    if (Read value = number(); !value) {
        return std::unexpected(std::move(value.error()));
    }
    if (next().kind != Token::End) {
        return unexpected("an operator");
    }
    return std::move(program_);
}

/**
 **/
std::expected<void, v3d::type::Failure> Parser::named() const {
    for (auto each = inputs_.begin(); each != inputs_.end(); ++each) {
        if (!nameable(*each)) {
            return v3d::type::fail("An input cannot be named \"" + *each +
                "\": expected letters, digits, _ and $, not starting with a digit, that are not a word of TypeScript");
        }
        if (std::find(inputs_.begin(), each, *each) != each) {
            return v3d::type::fail("Two inputs are named " + *each);
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Parser::scan() {
    // the scanner passes over a first line that opens with #!
    if (text_.starts_with("#!")) {
        return refused("Unexpected #: expected a value", 0);
    }
    Scanner scanner(text_);
    std::size_t end = 0;
    do {
        Lexeme token = scanner.next();
        // between two tokens there is only white space, unless there is a comment
        const std::size_t comment = text_.substr(end, token.begin - end).find('/');
        if (comment != std::string_view::npos) {
            return refused("An expression cannot hold a comment", end + comment);
        }
        if (token.kind == Token::Unclosed && text_.substr(token.begin).starts_with("/*")) {
            return refused("An expression cannot hold a comment", token.begin);
        }
        // the scanner gives each > alone
        if (token.is(">")) {
            token.end = std::min(text_.find_first_not_of('>', token.begin), text_.size());
            if (token.end < text_.size() && text_[token.end] == '=') {
                ++token.end;
            }
            token.text = text_.substr(token.begin, token.end - token.begin);
            scanner.position(token.end);
        }
        end = token.end;
        tokens_.push_back(token);
    } while (tokens_.back().kind != Token::End && tokens_.back().kind != Token::Unclosed);
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Parser::enter() {
    // the first level is the expression itself, which is not nested
    if (depth_ > Program::NESTING) {
        return refused("The expression nests too deep: expected at most " + std::to_string(Program::NESTING) + " levels", next().begin);
    }
    ++depth_;
    return {};
}

/**
 **/
Parser::Read Parser::choice() {
    if (std::expected<void, v3d::type::Failure> entered = enter(); !entered) {
        return std::unexpected(std::move(entered.error()));
    }
    std::optional<Kind> chosen;
    std::vector<std::size_t> jumps;
    while (true) {
        std::size_t place = next().begin;
        std::size_t unless = 0;
        Read value = joined(0);
        const bool tested = value && take("?");
        if (tested) {
            unless = emit({ .operation = Operation::Unless });
            place = next().begin;
            value = choice();
        }
        if (!value) {
            return value;
        }
        if (chosen && *chosen != *value) {
            return refused("A choice is between a number and a comparison: expected two of one kind", place);
        }
        if (!tested) {
            // the last value of the chain, where each choice before it goes when it is made
            for (const std::size_t jump : jumps) {
                program_.steps[jump].index = program_.steps.size();
            }
            --depth_;
            return value;
        }
        if (!take(":")) {
            return unexpected("the : of a choice");
        }
        jumps.push_back(emit({ .operation = Operation::Jump }));
        program_.steps[unless].index = program_.steps.size();
        chosen = *value;
    }
}

/**
 **/
Parser::Read Parser::joined(std::size_t level) {
    const std::size_t leftPlace = next().begin;
    Read left = operand(false);
    while (left) {
        const Operator* const joining = next().kind == Token::Punctuator ? Operator::named(next().text) : nullptr;
        if (joining == nullptr || joining->level < level) {
            break;
        }
        const std::size_t place = next().begin;
        ++at_;
        const std::size_t rightPlace = next().begin;
        const Read right = joined(joining->level + 1);
        if (!right) {
            return right;
        }
        left = made(*joining, place, *left, leftPlace, *right, rightPlace);
        emit({ .operation = Operation::Two, .two = joining->apply });
    }
    return left;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - each value's kind, then its place
Parser::Read Parser::made(const Operator& joining, std::size_t place, Kind left, std::size_t leftPlace, Kind right, std::size_t rightPlace) const {
    if (joining.equates) {
        if (left != right) {
            return refused("A number is compared with a comparison: expected two of one kind", place);
        }
        return Kind::Condition;
    }
    if (left == Kind::Condition) {
        return condition(leftPlace);
    }
    if (right == Kind::Condition) {
        return condition(rightPlace);
    }
    return joining.compares ? Kind::Condition : Kind::Number;
}

/**
 **/
Parser::Read Parser::operand(bool signedBefore) {
    const std::size_t place = next().begin;
    const bool minus = next().is("-");
    Read value = Kind::Number;
    if (take("-") || take("+")) {
        // a sign makes a number of a condition, as TypeScript's types allow
        value = nested(true);
        if (!value) {
            return value;
        }
        value = Kind::Number;
        if (minus) {
            emit({ .operation = Operation::One, .one = [](double x) { return -x; } });
        }
    } else {
        value = primary();
        if (!value) {
            return value;
        }
        if (next().is("**") && signedBefore) {
            return refused("A sign comes before a power: expected brackets, such as -(a ** b) or (-a) ** b", next().begin);
        }
        if (take("**")) {
            if (*value == Kind::Condition) {
                return condition(place);
            }
            const std::size_t exponentPlace = next().begin;
            const Read exponent = nested(false);
            if (!exponent) {
                return exponent;
            }
            if (*exponent == Kind::Condition) {
                return condition(exponentPlace);
            }
            emit({ .operation = Operation::Two, .two = Function::named("pow")->two });
        }
    }
    return value;
}

/**
 **/
Parser::Read Parser::nested(bool signedBefore) {
    if (std::expected<void, v3d::type::Failure> entered = enter(); !entered) {
        return std::unexpected(std::move(entered.error()));
    }
    Read value = operand(signedBefore);
    --depth_;
    return value;
}

/**
 **/
Parser::Read Parser::primary() {
    if (next().kind == Token::Number) {
        return literal();
    }
    if (next().kind == Token::Identifier) {
        return next().text == "Math" ? member() : name();
    }
    if (!take("(")) {
        return unexpected("a value");
    }
    Read value = choice();
    if (value && !take(")")) {
        return unexpected("a )");
    }
    return value;
}

/**
 **/
Parser::Read Parser::literal() {
    const Lexeme& token = next();
    double value = 0.0;
    const std::from_chars_result read = std::from_chars(token.text.data(), token.text.data() + token.text.size(), value);
    if (read.ec == std::errc::result_out_of_range) {
        return refused(std::string(token.text) + " is too large or too small for a number", token.begin);
    }
    // a 0 before another digit makes an octal number in old scripts
    if (read.ec != std::errc() || read.ptr != token.text.data() + token.text.size() || (token.text.size() > 1 && token.text[0] == '0' && digit(token.text[1]))) {
        return refused("Could not read the number " + std::string(token.text) + ": expected a decimal, such as 12, 0.5 or 1e-3", token.begin);
    }
    emit({ .operation = Operation::Number, .number = value });
    ++at_;
    return Kind::Number;
}

/**
 **/
Parser::Read Parser::name() {
    const Lexeme& token = next();
    const auto found = std::ranges::find(inputs_, token.text);
    ++at_;
    if (next().is("(")) {
        return refused("Cannot call " + std::string(token.text) + ": expected a function of Math, such as Math.max", token.begin);
    }
    if (found == inputs_.end()) {
        return refused(std::string(token.text) + " is not an input", token.begin);
    }
    if (!std::ranges::contains(program_.reads, token.text)) {
        program_.reads.emplace_back(token.text);
    }
    emit({ .operation = Operation::Input, .index = static_cast<std::size_t>(found - inputs_.begin()) });
    return Kind::Number;
}

/**
 **/
Parser::Read Parser::member() {
    ++at_;
    if (!take(".")) {
        return unexpected("the . of a member of Math");
    }
    if (next().kind != Token::Identifier) {
        return unexpected("the name of a member of Math");
    }
    const Lexeme& token = next();
    ++at_;
    if (const std::optional<double> constant = Function::constant(token.text)) {
        emit({ .operation = Operation::Number, .number = *constant });
        return Kind::Number;
    }
    if (const Function* const function = Function::named(token.text)) {
        return call(token, *function);
    }
    return refused("An expression cannot use Math." + std::string(token.text), token.begin);
}

/**
 **/
Parser::Read Parser::call(const Lexeme& called, const Function& function) {
    if (!take("(")) {
        return unexpected("the ( of a call");
    }
    std::size_t count = 0;
    if (!take(")")) {
        do {
            const Read argument = number();
            if (!argument) {
                return argument;
            }
            ++count;
            if (function.arguments == Function::ANY && count > 1) {
                emit({ .operation = Operation::Two, .two = function.two });
            }
        } while (take(","));
        if (!take(")")) {
            return unexpected("a , or a )");
        }
    }
    if (function.arguments != Function::ANY && count != function.arguments) {
        return refused("Math." + std::string(called.text) + " is given " + std::to_string(count) + " numbers: expected " +
            std::to_string(function.arguments), called.begin);
    }
    if (count == 0) {
        emit({ .operation = Operation::Number, .number = function.none });
    } else if (count == 1 && function.one != nullptr) {
        emit({ .operation = Operation::One, .one = function.one });
    } else if (function.arguments == 2) {
        emit({ .operation = Operation::Two, .two = function.two });
    }
    return Kind::Number;
}

/**
 **/
Parser::Read Parser::number() {
    const std::size_t place = next().begin;
    Read value = choice();
    if (value && *value == Kind::Condition) {
        return condition(place);
    }
    return value;
}

/**
 **/
std::unexpected<v3d::type::Failure> Parser::condition(std::size_t place) const {
    return refused("A comparison is not a number: expected a choice, such as (a > b ? 1 : 0)", place);
}

/**
 **/
std::unexpected<v3d::type::Failure> Parser::unexpected(std::string_view expected) const {
    const Lexeme& token = next();
    switch (token.kind) {
        case Token::End:
            return refused("The expression ends early: expected " + std::string(expected), token.begin);
        case Token::String:
        case Token::Template:
        case Token::TemplateHead:
        case Token::TemplateMiddle:
        case Token::Unclosed:
            return refused("An expression cannot hold a string", token.begin);
        case Token::Identifier:
        case Token::Private:
        case Token::Number:
        case Token::Regex:
        case Token::Punctuator:
            break;
    }
    if (std::ranges::contains(SETTERS, token.text)) {
        return refused("An expression cannot set a value with " + std::string(token.text), token.begin);
    }
    if (std::ranges::contains(ABSENT, token.text)) {
        return refused("An expression does not have the operator " + std::string(token.text), token.begin);
    }
    return refused("Unexpected " + std::string(token.text) + ": expected " + std::string(expected), token.begin);
}

/**
 **/
std::unexpected<v3d::type::Failure> Parser::refused(const std::string& reason, std::size_t place) const {
    const std::string_view before = text_.substr(0, place);
    const std::size_t line = static_cast<std::size_t>(std::ranges::count(before, '\n')) + 1;
    const std::size_t start = before.rfind('\n');
    const std::size_t column = place - (start == std::string_view::npos ? 0 : start + 1) + 1;
    return v3d::type::fail(reason, v3d::type::Place{ .source = {}, .line = line, .column = column });
}

/**
 **/
const Lexeme& Parser::next() const {
    return tokens_[at_];
}

/**
 **/
bool Parser::take(std::string_view written) {
    if (!next().is(written)) {
        return false;
    }
    ++at_;
    return true;
}

/**
 **/
std::size_t Parser::emit(const Step& step) {
    program_.steps.push_back(step);
    return program_.steps.size() - 1;
}

};  // namespace v3d::script::expression::internal
