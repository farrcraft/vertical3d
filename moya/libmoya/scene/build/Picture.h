/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>

#include <optional>
#include <string>

#include <glm/vec2.hpp>

namespace v3d::moya::scene::build {

/** The size of a picture and how it is sampled. Each term left empty keeps the fallback. **/
struct Picture {
    std::optional<glm::ivec2> resolution{};
    std::optional<float> pixelAspect{};
    /** The samples along each axis of a pixel. A pixel takes the two multiplied. **/
    std::optional<glm::uvec2> samples{};
    /** Whether the beauty is written denoised beside it. **/
    std::optional<bool> denoise{};
    /** The device that renders it, `cpu` or `gpu`. **/
    std::optional<std::string> device{};

    /** The options' parameters, but for the camera they look through. **/
    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
