/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DisplayColours.h"

#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Shader.h>

#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::render {

namespace {

/**
 * The space the display's colours are in.
 **/
const char* const DISPLAY = "srgb_rec709_scene";

/**
 * The value an input of a surface has: the constant set on it, or its default on OpenPBR Surface.
 **/
v3d::material::Constant constantOf(const std::optional<v3d::material::Shader>& surface, std::string_view name) {
    if (surface) {
        const auto found = surface->inputs.find(std::string(name));
        if (found != surface->inputs.end()) {
            if (const v3d::material::Constant* const set = std::get_if<v3d::material::Constant>(&found->second)) {
                return *set;
            }
        }
    }
    const v3d::material::Parameter* const input = v3d::material::openPbrInput(name);
    return input == nullptr ? v3d::material::Constant() : v3d::material::Constant{ .type = input->type, .value = input->value };
}

};  // namespace

/**
 **/
DisplayColours::DisplayColours() :
    inputs_(config_),
    display_(config_.outputIn(DISPLAY).value_or(config_.output())) {
}

/**
 **/
glm::vec3 DisplayColours::shown(const glm::vec3& colour, const std::string& space) {
    return glm::clamp(display_.apply(inputs_.from(space).apply(colour)), 0.0F, 1.0F);
}

/**
 **/
glm::vec3 DisplayColours::baseOf(const v3d::material::Material& material) {
    const v3d::material::Constant colour = constantOf(material.surface, "base_color");
    const v3d::material::Constant weight = constantOf(material.surface, "base_weight");
    const glm::vec3* const held = std::get_if<glm::vec3>(&colour.value);
    const float* const scale = std::get_if<float>(&weight.value);
    const glm::vec3 linear = inputs_.from(colour.colourSpace).apply(held == nullptr ? glm::vec3(1.0F) : *held) * (scale == nullptr ? 1.0F : *scale);
    return glm::clamp(display_.apply(linear), 0.0F, 1.0F);
}

};  // namespace v3d::editor::render
