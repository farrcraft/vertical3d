/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Retrace.h"

#include <api/brep/BRep.h>
#include <api/brep/flat/Chart.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/flat/Recut.h>
#include <api/image/Image.h>
#include <api/image/outline/Settings.h>
#include <api/image/outline/Trace.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace outline = v3d::image::outline;
using Outlines = std::vector<outline::Polygon>;

/**
 * The outlines of an image's paint, in pixels.
 * @param speckled receives whether an island was left out as a speck
 **/
std::expected<Outlines, v3d::type::Failure> outlinesOf(const v3d::image::Image& image, const outline::Settings& settings, bool* speckled) {
    std::expected<Outlines, v3d::type::Failure> outlines = outline::trace(image, settings);
    if (!outlines) {
        return outlines;
    }
    outline::Settings every = settings;
    every.speck = 0;
    const std::expected<Outlines, v3d::type::Failure> all = outline::trace(image, every);
    *speckled = all && *all != *outlines;
    if (outlines->empty()) {
        return v3d::type::fail(*speckled ? "its image has only specks of paint" : "nothing is painted on its image");
    }
    return outlines;
}

/**
 * Take outlines from the pixels of an image to where a mesh shows them.
 **/
std::expected<Outlines, v3d::type::Failure> placed(const Outlines& outlines, const v3d::image::Image& image, const brep::BRep& mesh) {
    const std::expected<brep::flat::Chart, v3d::type::Failure> chart = brep::flat::Chart::of(mesh);
    if (!chart) {
        return std::unexpected(chart.error());
    }
    const glm::vec2 size(image.width(), image.height());
    Outlines made = outlines;
    for (outline::Polygon& polygon : made) {
        for (glm::vec2& point : polygon) {
            const glm::vec2 along = point / size;
            const std::optional<glm::vec2> place = chart->placeAt(glm::vec2(along.x, 1.0F - along.y));
            if (!place) {
                return v3d::type::fail("its UVs cover no area of the image");
            }
            point = *place;
        }
    }
    return made;
}

};  // namespace

/**
 **/
std::expected<Retraced, v3d::type::Failure> retrace(brep::BRep* mesh, const v3d::image::Image& image, const outline::Settings& settings,
    const std::optional<float>& spacing) {
    bool speckled = false;
    return outlinesOf(image, settings, &speckled)
        .and_then([&](const Outlines& outlines) { return placed(outlines, image, *mesh); })
        .and_then([&](const Outlines& outlines) { return brep::flat::replaceOutlines(*mesh, outlines, spacing); })
        .transform([&speckled](const brep::flat::Recut& recut) { return Retraced{ .recut = recut, .speckled = speckled }; });
}

};  // namespace v3d::editor::scene::figure::mesh
