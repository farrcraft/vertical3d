/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::material {

/**
 * An output of one of the material's pattern nodes, by the node's name and the output's. An
 * empty output is the node's only one, which MaterialX names out.
 **/
struct Output {
    std::string node {};
    std::string output {};

    bool operator==(const Output&) const = default;
};

};  // namespace v3d::material
