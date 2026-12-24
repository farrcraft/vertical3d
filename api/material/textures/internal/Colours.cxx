/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Colours.h>

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

namespace v3d::material::textures::internal {

namespace {

/** The floats of a colour. **/
constexpr std::size_t THREE = 3;

};  // namespace

std::expected<void, v3d::type::Failure> convertColours(const v3d::colour::Config& colours, const Spaces& spaces, std::vector<float>* values) {
    if (spaces.from == spaces.to) {
        return {};
    }
    for (const std::string& space : { spaces.from, spaces.to }) {
        const std::expected<bool, v3d::type::Failure> data = colours.data(space);
        if (!data) {
            return std::unexpected(data.error());
        }
        if (*data) {
            return {};
        }
    }
    const std::expected<v3d::colour::Transform, v3d::type::Failure> into = colours.input(spaces.from);
    if (!into) {
        return std::unexpected(into.error());
    }
    const std::expected<v3d::colour::Transform, v3d::type::Failure> out = colours.outputIn(spaces.to);
    if (!out) {
        return std::unexpected(out.error());
    }
    into->apply(values->data(), values->size() / THREE, THREE);
    out->apply(values->data(), values->size() / THREE, THREE);
    return {};
}

};  // namespace v3d::material::textures::internal
