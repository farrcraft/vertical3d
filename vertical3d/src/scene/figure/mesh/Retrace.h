/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/flat/Recut.h>
#include <api/image/Image.h>
#include <api/image/outline/Settings.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>

/**
 * The geometry of a figure's meshes: made from the images they show, and where the joints bend it.
 **/
namespace v3d::editor::scene::figure::mesh {

/**
 * What tracing an image did to the mesh that shows it.
 **/
struct Retraced final {
    v3d::brep::flat::Recut recut;
    bool speckled = false;      /**< whether an island of paint was left out as a speck **/
};

/**
 * Give a flat mesh the outlines of what its image has painted, in place of the points it has. The
 * image stays where the mesh shows it. A new point takes its other values from the nearest place on
 * the old mesh, as brep::flat::replaceOutlines() has it.
 *
 * @param mesh the mesh to change, whose UVs place the image
 * @param image the pixels it shows
 * @param spacing how far apart the points added inside are, or nothing to add none
 * @return what was done, or why nothing was. That is when nothing or only specks are painted, when
 *         the UVs cover no area, or when an outline cannot be traced or cut
 **/
[[nodiscard]] std::expected<Retraced, v3d::type::Failure> retrace(v3d::brep::BRep* mesh, const v3d::image::Image& image,
    const v3d::image::outline::Settings& settings, const std::optional<float>& spacing = std::nullopt);

};  // namespace v3d::editor::scene::figure::mesh
