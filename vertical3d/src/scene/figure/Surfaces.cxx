/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Surfaces.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Look.h"
#include "Paint.h"
#include "Shown.h"
#include "Surface.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace rig = v3d::animation::rig;

/**
 * Whether a part's light has to be marked as seen and lighting nothing.
 **/
bool lightless(const rig::Part& part, bool lit) {
    return !lit || part.blend == rig::Slot::Blend::Additive || part.blend == rig::Slot::Blend::Screen;
}

/**
 * The surface of the same slot of the same figure, or the end.
 **/
Surfaces::Made::const_iterator before(const Surfaces::Made& surfaces, const Surface& surface) {
    return std::ranges::find_if(surfaces, [&surface](const boost::shared_ptr<const Surface>& each) {
        return each->figure == surface.figure && each->slot == surface.slot;
    });
}

};  // namespace

/**
 **/
Surfaces::Surfaces(const Locate& locate) : locate_(locate) {
}

/**
 **/
const Surfaces::Made& Surfaces::of(const std::vector<Shown>& figures) {
    Made made;
    for (const Shown& shown : figures) {
        const rig::Rig& figure = *shown.rig;
        rig::PolygonClip clip;
        for (const rig::Part& part : shown.parts) {
            if (part.kind == rig::Part::Kind::ClipStart) {
                // a polygon that is refused leaves the parts uncut, as the views do
                clip.set(part.positions, part.outside ? rig::PolygonClip::Keep::Outside : rig::PolygonClip::Keep::Inside);
                continue;
            }
            if (part.kind == rig::Part::Kind::ClipEnd) {
                clip.reset();
                continue;
            }
            const boost::shared_ptr<Surface> surface = boost::make_shared<Surface>();
            surface->figure = shown.figure;
            surface->order = static_cast<std::int32_t>(std::ranges::find(shown.order, part.slot) - shown.order.begin());
            surface->owner = figure.name;
            surface->slot = figure.slots.at(part.slot).name;
            surface->lightless = lightless(part, figure.lit);
            shape(part, shown.world, clip, surface.get());
            if (surface->indices.empty()) {
                continue;
            }
            surface->look = look(Paint::of(part, locate_(figure.images.at(part.image).texture), figure.lit));
            const Made::const_iterator last = before(surfaces_, *surface);
            made.push_back(last != surfaces_.end() && **last == *surface ? *last : surface);
        }
    }
    surfaces_ = std::move(made);
    // a look that only this list holds is on no surface
    std::erase_if(looks_, [](const auto& each) { return each.second.use_count() == 1; });
    return surfaces_;
}

/**
 **/
std::size_t Surfaces::looks() const noexcept {
    return made_;
}

/**
 **/
void Surfaces::shape(const rig::Part& part, const glm::mat4& world, const rig::PolygonClip& clip, Surface* surface) {
    const auto add = [&](const glm::vec2& position, const glm::vec2& uv) {
        surface->points.emplace_back(world * glm::vec4(position, 0.0F, 1.0F));
        // the engine's v runs down the image
        surface->uvs.emplace_back(uv.x, 1.0F - uv.y);
    };
    if (!clip.active()) {
        for (std::size_t point = 0; point < part.positions.size(); point++) {
            add(part.positions[point], part.uvs[point]);
        }
        surface->indices.assign(part.indices.begin(), part.indices.end());
        return;
    }
    std::vector<std::vector<rig::PolygonClip::Weights>> kept;
    for (std::size_t first = 0; first + 2 < part.indices.size(); first += 3) {
        const std::array<std::uint16_t, 3> corners{ part.indices[first], part.indices[first + 1], part.indices[first + 2] };
        const std::array<glm::vec2, 3> triangle{ part.positions[corners[0]], part.positions[corners[1]], part.positions[corners[2]] };
        clip.cut(triangle, &kept);
        for (const std::vector<rig::PolygonClip::Weights>& polygon : kept) {
            const std::uint32_t start = static_cast<std::uint32_t>(surface->points.size());
            for (const rig::PolygonClip::Weights& weights : polygon) {
                add((triangle[0] * weights.x) + (triangle[1] * weights.y) + (triangle[2] * weights.z),
                    (part.uvs[corners[0]] * weights.x) + (part.uvs[corners[1]] * weights.y) + (part.uvs[corners[2]] * weights.z));
            }
            for (std::uint32_t corner = 2; corner < polygon.size(); corner++) {
                surface->indices.insert(surface->indices.end(), { start, start + corner - 1, start + corner });
            }
        }
    }
}

/**
 **/
boost::shared_ptr<const Look> Surfaces::look(const Paint& paint) {
    boost::shared_ptr<const Look>& held = looks_[paint.name()];
    if (!held) {
        held = boost::make_shared<const Look>(Look::of(paint));
        made_++;
    }
    return held;
}

};  // namespace v3d::editor::scene::figure
