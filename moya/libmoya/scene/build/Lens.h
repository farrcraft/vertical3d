/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>

#include <array>
#include <cstdint>
#include <optional>

#include <glm/vec2.hpp>

namespace v3d::moya::scene::build {

/** What a camera sees. Each term left empty keeps the camera's fallback. **/
struct Lens {
    enum class Projection : std::uint8_t { Perspective, Orthographic };

    /** What a camera focuses on. **/
    struct Focus {
        float fstop{};
        float focalLength{};
        float focalDistance{};
    };

    std::optional<Projection> projection{};
    /** A perspective camera's field of view, in degrees. An orthographic camera has none. **/
    std::optional<float> fov{};
    /** The screen window: left, right, bottom and top. **/
    std::optional<std::array<float, 4>> screen{};
    /** The near and the far clipping distance. **/
    std::optional<glm::vec2> clipping{};
    std::optional<Focus> focus{};
    /** When the shutter opens and closes. **/
    std::optional<glm::vec2> shutter{};

    /**
     * A camera's parameters, but for its transformation. An orthographic camera has no field of
     * view, so its fov is left out.
     **/
    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
