/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Skinning.h>

#include <cstdint>

namespace v3d::editor::scene::exchange {

/**
 * How a scene is made for a format that has no deformers but skins and blend shapes, and that may
 * have no figures.
 **/
struct Baking final {
    /**
     * What a motion is baked into when a format does not have what makes it: the mesh's points at
     * each frame, or targets fitted to it with keyed weights.
     **/
    enum class Motion : std::uint8_t { Points, Targets };

    Motion motion = Motion::Points;

    /**
     * @return whether the format says how a skin blends its joints. USD does, which is given points
     *         at each frame. glTF, which is given targets, has only the linear method
     **/
    bool methods() const noexcept {
        return motion == Motion::Points;
    }

    /**
     * @return whether the format holds a cut-out figure as a rig. glTF does, and USD does not
     **/
    bool figures() const noexcept {
        return motion == Motion::Targets;
    }

    /**
     * @return the method a skin of some method is written with
     **/
    deform::Skinning::Method method(deform::Skinning::Method own) const noexcept {
        return methods() ? own : deform::Skinning::Method::Linear;
    }
};

};  // namespace v3d::editor::scene::exchange
