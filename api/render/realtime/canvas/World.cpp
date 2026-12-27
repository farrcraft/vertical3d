/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "World.h"

#include <api/animation/rig/PolygonClip.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::canvas {

namespace {

/**
 * @return a vertex of text or a picture at a point of a triangle, its fields mixed by the
 *         point's weights
 **/
World::Vertex mixed(const std::array<const World::Vertex*, 3>& corners, const animation::rig::PolygonClip::Weights& weights) {
    World::Vertex blended = *corners[0];
    blended.position = (corners[0]->position * weights.x) + (corners[1]->position * weights.y) + (corners[2]->position * weights.z);
    blended.uv = (corners[0]->uv * weights.x) + (corners[1]->uv * weights.y) + (corners[2]->uv * weights.z);
    blended.colour = (corners[0]->colour * weights.x) + (corners[1]->colour * weights.y) + (corners[2]->colour * weights.z);
    return blended;
}

/**
 * @return a vertex of a two-coloured picture at a point of a triangle, its fields mixed by the
 *         point's weights
 **/
World::DarkVertex mixed(const std::array<const World::DarkVertex*, 3>& corners, const animation::rig::PolygonClip::Weights& weights) {
    World::DarkVertex blended = *corners[0];
    blended.position = (corners[0]->position * weights.x) + (corners[1]->position * weights.y) + (corners[2]->position * weights.z);
    blended.uv = (corners[0]->uv * weights.x) + (corners[1]->uv * weights.y) + (corners[2]->uv * weights.z);
    blended.colour = (corners[0]->colour * weights.x) + (corners[1]->colour * weights.y) + (corners[2]->colour * weights.z);
    blended.dark = (corners[0]->dark * weights.x) + (corners[1]->dark * weights.y) + (corners[2]->dark * weights.z);
    return blended;
}

};  // namespace

/**
 **/
World::Batch::Batch() noexcept :
field(false),
blend(Blend::Normal),
dark(false),
firstIndex(0),
indices(0) {
}

/**
 **/
World::World() :
    toClip_(1.0F),
    tint_(1.0F) {
}

/**
 **/
void World::clear() {
    vertices_.clear();
    darkVertices_.clear();
    indices_.clear();
    batches_.clear();
    transforms_.reset();
    tint_ = glm::vec4(1.0F);
    clip_.reset();
}

/**
 **/
void World::push() {
    transforms_.push();
}

/**
 **/
void World::pop() {
    transforms_.pop();
}

/**
 **/
void World::transform(const glm::mat4& applied) {
    transforms_.top() = transforms_.top() * applied;
}

/**
 **/
void World::translate(const glm::vec3& offset) {
    transforms_.top() = glm::translate(transforms_.top(), offset);
}

/**
 **/
const glm::mat4& World::transform() const noexcept {
    return transforms_.top();
}

void World::tint(const glm::vec4& colour) {
    tint_ = colour;
}

const glm::vec4& World::tint() const noexcept {
    return tint_;
}

/**
 **/
bool World::clip(std::span<const glm::vec2> polygon, animation::rig::PolygonClip::Keep keep, const glm::mat4& plane) {
    clip_.reset();
    const glm::mat4 toWorld = transforms_.top() * plane;
    if (glm::determinant(toWorld) == 0.0F || !clip_.set(polygon, keep)) {
        return false;
    }
    toClip_ = glm::inverse(toWorld);
    return true;
}

/**
 **/
void World::unclip() noexcept {
    clip_.reset();
}

/**
 **/
void World::quad(const Corners& corners, const glm::vec4& colour) {
    // the whole of the white texture, so the sample is opaque white wherever it lands
    quad(corners, glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), colour, resource::TextureHandle());
}

/**
 **/
void World::quad(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
    const glm::vec4& colour, const resource::TextureHandle& texture) {
    quad(corners, uv0, uv1, Paint{.colour = colour}, texture);
}

/**
 **/
void World::quad(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
    const Paint& paint, const resource::TextureHandle& texture) {
    open(texture, resource::TextureHandle(), false, paint.blend, paint.dark.has_value());

    const Start from = start();
    const uint32_t first = static_cast<uint32_t>(from.vertex);
    const Shade shaded = shade(paint);
    picture(corners[0], glm::vec2(uv0.x, uv0.y), shaded);
    picture(corners[1], glm::vec2(uv1.x, uv0.y), shaded);
    picture(corners[2], glm::vec2(uv1.x, uv1.y), shaded);
    picture(corners[3], glm::vec2(uv0.x, uv1.y), shaded);
    fan(first);
    cut(from);
}

/**
 **/
void World::triangles(std::span<const Point> points, std::span<const uint32_t> indices, const glm::vec4& colour,
    const resource::TextureHandle& texture) {
    triangles(points, indices, Paint{.colour = colour}, texture);
}

/**
 **/
void World::triangles(std::span<const Point> points, std::span<const uint32_t> indices, const Paint& paint,
    const resource::TextureHandle& texture) {
    // an index past the list would name a point another entry added, and a partial triangle
    // would pair the indices of every entry after it wrongly
    const auto outside = [&points](uint32_t index) {
        return index >= points.size();
    };
    if (points.empty() || indices.empty() || indices.size() % 3 != 0 || std::ranges::any_of(indices, outside)) {
        return;
    }
    open(texture, resource::TextureHandle(), false, paint.blend, paint.dark.has_value());

    const Start from = start();
    const uint32_t first = static_cast<uint32_t>(from.vertex);
    const Shade shaded = shade(paint);
    for (const Point& point : points) {
        picture(point.position, point.uv, shaded);
    }
    for (const uint32_t index : indices) {
        indices_.push_back(first + index);
    }
    batches_.back().indices += static_cast<uint32_t>(indices.size());
    cut(from);
}

/**
 **/
void World::glyph(const Corners& corners, const Glyph& glyph, const glm::vec4& colour) {
    open(glyph.curveTexture, glyph.bandTexture);

    const uint32_t first = static_cast<uint32_t>(vertices_.size());
    const Start from = start();
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        vertex({.position = corners[corner], .uv = glyph.em[corner], .colour = colour, .glyph = glyph.bands, .contrast = glyph.contrast});
    }
    fan(first);
    cut(from);
}

/**
 **/
void World::field(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec4& colour,
    const resource::TextureHandle& texture, uint32_t ramp, float contrast) {
    open(texture, resource::TextureHandle(), true);

    const uint32_t first = static_cast<uint32_t>(vertices_.size());
    const Start from = start();
    vertex({.position = corners[0], .uv = glm::vec2(uv0.x, uv0.y), .colour = colour, .glyph = ramp, .contrast = contrast});
    vertex({.position = corners[1], .uv = glm::vec2(uv1.x, uv0.y), .colour = colour, .glyph = ramp, .contrast = contrast});
    vertex({.position = corners[2], .uv = glm::vec2(uv1.x, uv1.y), .colour = colour, .glyph = ramp, .contrast = contrast});
    vertex({.position = corners[3], .uv = glm::vec2(uv0.x, uv1.y), .colour = colour, .glyph = ramp, .contrast = contrast});
    fan(first);
    cut(from);
}

/**
 **/
const std::vector<World::Vertex>& World::vertices() const noexcept {
    return vertices_;
}

/**
 **/
const std::vector<World::DarkVertex>& World::darkVertices() const noexcept {
    return darkVertices_;
}

/**
 **/
const std::vector<uint32_t>& World::indices() const noexcept {
    return indices_;
}

/**
 **/
const std::vector<World::Batch>& World::batches() const noexcept {
    return batches_;
}

/**
 **/
bool World::empty() const noexcept {
    return indices_.empty();
}

/**
 **/
void World::open(const resource::TextureHandle& texture, const resource::TextureHandle& bands, bool field, Blend blend, bool dark) {
    // an additive picture is drawn by the normal pipeline with its alpha 0
    const Blend pipeline = blend == Blend::Additive ? Blend::Normal : blend;
    if (!batches_.empty()) {
        const Batch& last = batches_.back();
        if (last.texture == texture && last.bands == bands && last.field == field && last.blend == pipeline && last.dark == dark) {
            return;
        }
    }
    Batch batch;
    batch.texture = texture;
    batch.bands = bands;
    batch.field = field;
    batch.blend = pipeline;
    batch.dark = dark;
    batch.firstIndex = static_cast<uint32_t>(indices_.size());
    batch.indices = 0;
    batches_.push_back(batch);
}

/**
 **/
void World::vertex(const Vertex& untransformed) {
    Vertex added = untransformed;
    added.position = glm::vec3(transforms_.top() * glm::vec4(untransformed.position, 1.0F));
    added.colour = untransformed.colour * tint_;
    vertices_.push_back(added);
}

/**
 **/
World::Shade World::shade(const Paint& paint) const {
    const glm::vec4 lit = paint.colour * tint_;
    Shade shaded{.colour = glm::vec4(glm::vec3(lit) * lit.a, paint.blend == Blend::Additive ? 0.0F : lit.a)};
    if (paint.dark) {
        // premultiplied by the light's alpha, which an additive picture's colour no longer holds
        shaded.dark = *paint.dark * glm::vec3(tint_) * lit.a;
    }
    return shaded;
}

/**
 **/
void World::picture(const glm::vec3& position, const glm::vec2& uv, const Shade& shade) {
    const glm::vec3 placed = glm::vec3(transforms_.top() * glm::vec4(position, 1.0F));
    if (shade.dark) {
        darkVertices_.push_back(DarkVertex{.position = placed, .uv = uv, .colour = shade.colour, .dark = *shade.dark});
    } else {
        vertices_.push_back(Vertex{.position = placed, .uv = uv, .colour = shade.colour});
    }
}

/**
 **/
void World::fan(uint32_t first) {
    const uint32_t order[QUAD_INDICES] = {0, 1, 2, 2, 3, 0};
    for (std::size_t index = 0; index < QUAD_INDICES; index++) {
        indices_.push_back(first + order[index]);
    }
    batches_.back().indices += QUAD_INDICES;
}

/**
 **/
World::Start World::start() const noexcept {
    const bool dark = !batches_.empty() && batches_.back().dark;
    return Start{.vertex = dark ? darkVertices_.size() : vertices_.size(), .index = indices_.size()};
}

/**
 **/
void World::cut(const Start& from) {
    if (!clip_.active()) {
        return;
    }
    if (batches_.back().dark) {
        cut(from, &darkVertices_);
    } else {
        cut(from, &vertices_);
    }
    // a batch this entry opened and the clip emptied draws nothing, so it goes
    if (batches_.back().indices == 0) {
        batches_.pop_back();
    }
}

/**
 **/
template <typename Stream>
void World::cut(const Start& from, std::vector<Stream>* stream) {
    const std::size_t firstVertex = from.vertex;
    const std::size_t firstIndex = from.index;
    const std::vector<Stream> added(stream->begin() + static_cast<std::ptrdiff_t>(firstVertex), stream->end());
    const std::vector<uint32_t> triangles(indices_.begin() + static_cast<std::ptrdiff_t>(firstIndex), indices_.end());
    stream->resize(firstVertex);
    indices_.resize(firstIndex);
    batches_.back().indices -= static_cast<uint32_t>(triangles.size());

    std::vector<std::vector<animation::rig::PolygonClip::Weights>> kept;
    for (std::size_t triangle = 0; triangle + 2 < triangles.size(); triangle += 3) {
        const std::array<const Stream*, 3> corners{&added[triangles[triangle] - firstVertex], &added[triangles[triangle + 1] - firstVertex],
            &added[triangles[triangle + 2] - firstVertex]};
        std::array<glm::vec2, 3> flat{};
        for (std::size_t corner = 0; corner < corners.size(); corner++) {
            flat[corner] = glm::vec2(toClip_ * glm::vec4(corners[corner]->position, 1.0F));
        }
        clip_.cut(flat, &kept);
        for (const std::vector<animation::rig::PolygonClip::Weights>& polygon : kept) {
            // the corners are already in the world and tinted, so they go straight in
            const uint32_t first = static_cast<uint32_t>(stream->size());
            for (const animation::rig::PolygonClip::Weights& weights : polygon) {
                stream->push_back(mixed(corners, weights));
            }
            for (uint32_t corner = 1; corner + 1 < polygon.size(); corner++) {
                indices_.push_back(first);
                indices_.push_back(first + corner);
                indices_.push_back(first + corner + 1);
            }
            batches_.back().indices += static_cast<uint32_t>((polygon.size() - 2) * 3);
        }
    }
}

};  // namespace v3d::render::realtime::canvas
