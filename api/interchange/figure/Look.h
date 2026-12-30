/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>

#include <cstddef>

namespace v3d::interchange::figure {

/**
 * What a part of a cut-out figure needs of its material beside the material itself.
 **/
struct Look {
    std::size_t material = 0;   /**< the material, by its index in the scene **/

    /**
     * Whether what passes through the surface goes straight on, tinted, as moya's mark for a
     * blended material asks. Without the mark a surface that passes light is a sheet of glass.
     **/
    bool blended = false;

    /**
     * A plainer material that stands for it in a tool that does not read MaterialX. Its surface is
     * OpenPBR Surface, and no pattern feeds its inputs.
     **/
    v3d::material::Material preview {};
};

};  // namespace v3d::interchange::figure
