/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>

namespace v3d::editor::selection {

/**
 * The material chosen in the materials panel, which every materials panel shows and shares with
 * the material editor. It is one of the scene's materials, or none.
 **/
class ChosenMaterial final {
 public:
    /**
     * @return the chosen material's id, or the nil id when none is chosen. A material deleted after
     *         it was chosen is one the scene does not hold
     **/
    const v3d::material::Id& id() const noexcept;

    /**
     * Choose a material, or none with the nil id.
     **/
    void choose(const v3d::material::Id& id);

 private:
    v3d::material::Id id_;
};

};  // namespace v3d::editor::selection
