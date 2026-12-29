/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>

#include "Paint.h"

namespace v3d::editor::scene::figure {

/**
 * A paint as a material that a path tracer shows.
 *
 * The colours are worked out as the views work them out: from the image's values as they are
 * stored, mixed and multiplied as they are displayed. The result is then taken as light. What lies
 * behind a part is therefore blended with it as light, where a view blends what is displayed.
 *
 * A normal part is a surface cut out by its alpha. With c as its colour times its alpha, a, a part
 * of any other mode adds light and passes a share of each colour of what is behind it:
 *
 *     additive    adds c      passes 1
 *     multiply    adds none   passes c + 1 - a
 *     screen      adds c      passes 1 - c
 **/
struct Look final {
    v3d::material::Material material;

    /**
     * Whether what the surface passes goes straight through it, as moya's mark for a blended
     * material asks. Without the mark the surface is a sheet of glass.
     **/
    bool blended = false;

    /**
     * The same paint for a tool that reads no MaterialX: a surface that the paint's alpha cuts out,
     * with its colour a constant or one texture and no nodes. The two differ in two things. A part
     * of another mode than normal is shown as a normal one. The tint of an image multiplies light,
     * and not what is displayed, so a tinted part is a little lighter or darker.
     **/
    v3d::material::Material preview{};

    /**
     * The material of a paint, by the paint's name.
     **/
    static Look of(const Paint& paint);
};

};  // namespace v3d::editor::scene::figure
