/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::scene::build {

/** Curves that share a basis and a wrap: their points, and the count of each curve's. **/
struct Curves {
    Value points { Value::points({}) };
    std::vector<std::int32_t> vertices{};
    bool cubic{};
    bool periodic{};
    /** The basis a cubic curve is evaluated through, by its name. **/
    std::string basis { "bezier" };
    /** A width per varying value or per vertex, or none for the constant width. **/
    std::vector<float> widths{};
    std::optional<float> constantWidth{};
    /** Whether each curve is a tube, rather than a ribbon that faces the ray. **/
    bool round{};

    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
