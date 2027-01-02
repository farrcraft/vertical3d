/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Expression.h"

#include <api/script/expression/internal/Parser.h>
#include <api/script/expression/internal/Program.h>
#include <api/script/expression/internal/Step.h>
#include <api/type/Failure.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include "Result.h"

namespace v3d::script::expression {

/**
 **/
Expression::Expression(const boost::shared_ptr<const internal::Program>& program) :
    program_(program) {
}

/**
 **/
std::expected<Expression, v3d::type::Failure> Expression::parse(std::string_view text, const std::vector<std::string>& inputs) {
    std::expected<internal::Program, v3d::type::Failure> program = internal::Parser(text, inputs).run();
    if (!program) {
        return std::unexpected(std::move(program.error()));
    }
    return Expression(boost::make_shared<const internal::Program>(std::move(*program)));
}

/**
 **/
const std::vector<std::string>& Expression::reads() const noexcept {
    return program_->reads;
}

/**
 **/
Result Expression::run(std::span<const double> values) const {
    if (values.size() != program_->inputs) {
        throw std::invalid_argument("An expression was run with " + std::to_string(values.size()) + " values: expected " +
            std::to_string(program_->inputs));
    }
    std::array<double, internal::Program::SLOTS> held{};
    std::size_t height = 0;
    std::size_t at = 0;
    while (at < program_->steps.size()) {
        const internal::Step& step = program_->steps[at];
        ++at;
        switch (step.operation) {
            case internal::Operation::Number:
                held[height] = step.number;
                ++height;
                break;
            case internal::Operation::Input:
                held[height] = values[step.index];
                ++height;
                break;
            case internal::Operation::One:
                held[height - 1] = step.one(held[height - 1]);
                break;
            case internal::Operation::Two:
                --height;
                held[height - 1] = step.two(held[height - 1], held[height]);
                break;
            case internal::Operation::Unless:
                --height;
                if (held[height] == 0.0 || std::isnan(held[height])) {
                    at = step.index;
                }
                break;
            case internal::Operation::Jump:
                at = step.index;
                break;
        }
    }
    return Result{ .value = held[0], .finite = std::isfinite(held[0]) };
}

};  // namespace v3d::script::expression
