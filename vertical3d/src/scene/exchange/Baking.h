/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Kind.h>

#include <cstdint>
#include <functional>

namespace v3d::editor::scene::exchange {

/**
 * How a scene is made for a format that has no deformers but skins and blend shapes.
 **/
struct Baking final {
    /**
     * What a motion is baked into when a format does not have what makes it: the mesh's points at
     * each frame, or targets fitted to it with keyed weights.
     **/
    enum class Motion : std::uint8_t { Points, Targets };

    Motion motion = Motion::Points;
    /**
     * Whether a kind of deformer is a blend shape, which every format holds as a target. Each of
     * its numbers is then the weight of an offset it adds to every point, wherever the point is.
     * An empty function says none is.
     **/
    std::function<bool(const deform::Kind&)> blends{};

    /**
     * @return whether the format says how a skin blends its joints. USD does, which is given points
     *         at each frame. glTF, which is given targets, has only the linear method
     **/
    bool methods() const noexcept {
        return motion == Motion::Points;
    }
};

};  // namespace v3d::editor::scene::exchange
