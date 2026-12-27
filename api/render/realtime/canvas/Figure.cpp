/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>
#include <api/animation/rig/Slot.h>
#include <api/render/realtime/resource/Handle.h>

#include "DepthOrder.h"
#include "World.h"

#include <cstddef>
#include <cstdint>
#include <span>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::canvas {

namespace {

using Part = animation::rig::Part;

// a region gives its four corners in order around its edge
constexpr std::size_t REGION_CORNERS = 4;

World::Blend blendOf(animation::rig::Slot::Blend blend) noexcept {
    switch (blend) {
    case animation::rig::Slot::Blend::Additive:
        return World::Blend::Additive;
    case animation::rig::Slot::Blend::Multiply:
        return World::Blend::Multiply;
    case animation::rig::Slot::Blend::Screen:
        return World::Blend::Screen;
    case animation::rig::Slot::Blend::Normal:
        break;
    }
    return World::Blend::Normal;
}

World::Paint paintOf(const Part& part) {
    return World::Paint{ .colour = part.colour, .dark = part.dark, .blend = blendOf(part.blend) };
}

resource::TextureHandle textureOf(const Part& part, std::span<const resource::TextureHandle> textures) {
    return part.image < textures.size() ? textures[part.image] : resource::TextureHandle();
}

animation::rig::PolygonClip::Keep keepOf(const Part& part) noexcept {
    return part.outside ? animation::rig::PolygonClip::Keep::Outside : animation::rig::PolygonClip::Keep::Inside;
}

};  // namespace

/**
 **/
void Figure::draw(std::span<const Part> parts, std::span<const resource::TextureHandle> textures, const glm::mat4& place, World* canvas) {
    canvas->unclip();
    for (const Part& part : parts) {
        switch (part.kind) {
        case Part::Kind::ClipStart:
            canvas->clip(part.positions, keepOf(part), place);
            break;
        case Part::Kind::ClipEnd:
            canvas->unclip();
            break;
        case Part::Kind::Region:
            if (convert(part, place) && points_.size() == REGION_CORNERS) {
                canvas->quad(corners(), points_[0].uv, points_[2].uv, paintOf(part), textureOf(part, textures));
            }
            break;
        case Part::Kind::Mesh:
            if (convert(part, place)) {
                canvas->triangles(points_, indices_, paintOf(part), textureOf(part, textures));
            }
            break;
        }
    }
    canvas->unclip();
}

/**
 **/
void Figure::draw(float key, std::span<const Part> parts, std::span<const resource::TextureHandle> textures, const glm::mat4& place,
                  DepthOrder* order) {
    order->group(key);
    for (const Part& part : parts) {
        switch (part.kind) {
        case Part::Kind::ClipStart:
            order->clip(part.positions, keepOf(part), place);
            break;
        case Part::Kind::ClipEnd:
            order->unclip();
            break;
        case Part::Kind::Region:
            if (convert(part, place) && points_.size() == REGION_CORNERS) {
                order->quad(key, corners(), points_[0].uv, points_[2].uv, paintOf(part), textureOf(part, textures));
            }
            break;
        case Part::Kind::Mesh:
            if (convert(part, place)) {
                order->triangles(key, points_, indices_, paintOf(part), textureOf(part, textures));
            }
            break;
        }
    }
    order->close();
}

/**
 **/
bool Figure::convert(const Part& part, const glm::mat4& place) {
    points_.clear();
    indices_.clear();
    if (part.positions.empty() || part.uvs.size() != part.positions.size()) {
        return false;
    }
    for (std::size_t point = 0; point < part.positions.size(); point++) {
        const glm::vec4 placed = place * glm::vec4(part.positions[point], 0.0F, 1.0F);
        points_.push_back(World::Point{ .position = glm::vec3(placed), .uv = part.uvs[point] });
    }
    indices_.assign(part.indices.begin(), part.indices.end());
    return true;
}

/**
 **/
World::Corners Figure::corners() const {
    return World::Corners{ points_[0].position, points_[1].position, points_[2].position, points_[3].position };
}

};  // namespace v3d::render::realtime::canvas
