/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reads.h"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Declaration.h"
#include "Value.h"

namespace v3d::editor::scene::graph {

/**
 **/
Reads::Reads(const Declaration& declaration, std::vector<std::optional<Value>> values, float frame) :
    declaration_(declaration),
    values_(std::move(values)),
    frame_(frame) {
}

/**
 **/
bool Reads::has(std::size_t input) const {
    if (input >= values_.size()) {
        throw std::out_of_range(declaration_.output.describe() + " read input " + std::to_string(input) + ", which it did not declare");
    }
    return values_[input].has_value();
}

/**
 **/
const Value& Reads::value(std::size_t input) const {
    if (!has(input)) {
        throw std::logic_error(declaration_.output.describe() + " read " + declaration_.inputs.at(input).from.describe() +
            " before the first frame it is read at");
    }
    return *values_[input];
}

/**
 **/
float Reads::frame() const {
    if (!declaration_.frame) {
        throw std::logic_error(declaration_.output.describe() + " read the frame, which it did not declare");
    }
    return frame_;
}

};  // namespace v3d::editor::scene::graph
