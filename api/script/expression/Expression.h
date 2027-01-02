/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Result.h"

namespace v3d::script::expression::internal {

struct Program;

};  // namespace v3d::script::expression::internal

/**
 * Arithmetic in TypeScript's syntax, parsed once and run on numbers.
 **/
namespace v3d::script::expression {

/**
 * One parsed expression over named inputs.
 *
 * It holds numbers, inputs, arithmetic, comparisons, a choice by ? : and functions and constants
 * of Math. Its value is what TypeScript gives for the same text, and depends only on the inputs.
 *
 * It never changes once parsed, so any number of threads may run one at once. A copy shares what
 * was parsed.
 **/
class Expression final {
 public:
    /**
     * Read an expression.
     *
     * @param text the expression
     * @param inputs the names it may read. Each is made of ascii letters, digits, _ and $, does
     *        not start with a digit, and is not a word that TypeScript reserves or Math
     * @return the expression, or why it was refused. The place is the line and column in the text,
     *         from 1 and the column in bytes. An input whose name cannot be used has no place
     **/
    [[nodiscard]] static std::expected<Expression, v3d::type::Failure> parse(std::string_view text, const std::vector<std::string>& inputs);

    /**
     * @return the inputs the text names, each once, in the order it first names them
     **/
    const std::vector<std::string>& reads() const noexcept;

    /**
     * @param values a number for each input parse() was given, in the same order
     * @return the expression's value, and whether it is finite
     * @throws std::invalid_argument when the count of values is not the count of inputs
     **/
    Result run(std::span<const double> values) const;

 private:
    explicit Expression(const boost::shared_ptr<const internal::Program>& program);

    boost::shared_ptr<const internal::Program> program_;
};

};  // namespace v3d::script::expression
