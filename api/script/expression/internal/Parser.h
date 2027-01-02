/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/script/internal/Lexeme.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "Function.h"
#include "Operator.h"
#include "Program.h"
#include "Step.h"

namespace v3d::script::expression::internal {

/**
 * Reads an expression into a program, with TypeScript's own scanner and precedences.
 *
 * Each part of an expression is a number or a condition, as TypeScript types it. A condition
 * is what a comparison gives. Where TypeScript's types take only a number, a condition is refused.
 **/
class Parser final {
 public:
    Parser(std::string_view text, const std::vector<std::string>& inputs);

    /**
     * @return the program, or why the text or the name of an input was refused
     **/
    std::expected<Program, v3d::type::Failure> run();

 private:
    enum class Kind : std::uint8_t {
        Number,
        Condition,
    };

    /**
     * What a part of the text was read as, or why it was refused.
     **/
    using Read = std::expected<Kind, v3d::type::Failure>;

    /**
     * @return why an input cannot have its name, or nothing when every input can
     **/
    std::expected<void, v3d::type::Failure> named() const;

    /**
     * Split the text into tokens. The last is always an End or an Unclosed.
     **/
    std::expected<void, v3d::type::Failure> scan();

    /**
     * Count a level of nesting, which the caller takes off again once it is read.
     * @return why not, when the levels are at their limit
     **/
    std::expected<void, v3d::type::Failure> enter();

    /**
     * Read a value, and choices between values by ? :.
     **/
    Read choice();

    /**
     * Read operands joined by operators of a level or a higher one.
     **/
    Read joined(std::size_t level);

    /**
     * Read one operand with its signs and its power.
     * @param signedBefore whether a sign comes before it, where a power is refused
     **/
    Read operand(bool signedBefore);

    /**
     * Read the operand after a sign or a **, as one level of nesting.
     **/
    Read nested(bool signedBefore);

    /**
     * Read a number, a name, a member of Math or a value in brackets.
     **/
    Read primary();
    Read literal();
    Read name();
    Read member();
    Read call(const v3d::script::internal::Lexeme& called, const Function& function);

    /**
     * Read a value that has to be a number.
     **/
    Read number();

    /**
     * @return the kind two values make when an operator joins them, or why it cannot
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - each value's kind, then its place
    Read made(const Operator& joining, std::size_t place, Kind left, std::size_t leftPlace, Kind right, std::size_t rightPlace) const;

    /**
     * @return the failure for a condition where a number is needed
     **/
    std::unexpected<v3d::type::Failure> condition(std::size_t place) const;

    /**
     * @return the failure for the next token, where something else is expected
     **/
    std::unexpected<v3d::type::Failure> unexpected(std::string_view expected) const;
    std::unexpected<v3d::type::Failure> refused(const std::string& reason, std::size_t place) const;

    const v3d::script::internal::Lexeme& next() const;

    /**
     * Pass the next token when it is the punctuator written as some text.
     * @return whether it was
     **/
    bool take(std::string_view written);

    /**
     * @return the place of the step in the program
     **/
    std::size_t emit(const Step& step);

    std::string_view text_;
    const std::vector<std::string>& inputs_;
    std::vector<v3d::script::internal::Lexeme> tokens_;
    std::size_t at_ = 0;
    std::size_t depth_ = 0;
    Program program_;
};

};  // namespace v3d::script::expression::internal
