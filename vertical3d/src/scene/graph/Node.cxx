/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Node.h"

#include <cmath>
#include <stdexcept>

#include "Declaration.h"
#include "Input.h"

namespace v3d::editor::scene::graph {

/**
 **/
Node::Node(const Declaration& declaration) : declaration_(declaration) {
    for (const Input& input : declaration_.inputs) {
        if (!input.earlier) {
            continue;
        }
        if (!std::isfinite(input.earlier->frames) || input.earlier->frames <= 0.0F || !std::isfinite(input.earlier->first)) {
            throw std::invalid_argument(declaration_.output.describe() + " reads " + input.from.describe() + " at a time that is not earlier");
        }
    }
}

/**
 **/
const Declaration& Node::declaration() const noexcept {
    return declaration_;
}

/**
 **/
bool Node::heavy() const noexcept {
    return false;
}

};  // namespace v3d::editor::scene::graph
