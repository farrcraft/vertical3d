/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DepthOrder.h"

#include <api/animation/rig/PolygonClip.h>

#include "World.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

namespace v3d::render::realtime::canvas {

/**
 **/
void DepthOrder::clear() {
    entries_.clear();
    points_.clear();
    indices_.clear();
    polygons_.clear();
    marks_ = 0;
    open_.reset();
    groups_ = 0;
}

/**
 **/
void DepthOrder::quad(float key, const World::Corners& corners, const glm::vec4& colour) {
    // what World does with an untextured quad, so the two draw it the same way
    quad(key, corners, glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), colour, resource::TextureHandle());
}

/**
 **/
void DepthOrder::quad(float key, const World::Corners& corners, const glm::vec2& uv0,
    const glm::vec2& uv1, const glm::vec4& colour, const resource::TextureHandle& texture) {
    quad(key, corners, uv0, uv1, World::Paint{.colour = colour}, texture);
}

/**
 **/
void DepthOrder::quad(float key, const World::Corners& corners, const glm::vec2& uv0,
    const glm::vec2& uv1, const World::Paint& paint, const resource::TextureHandle& texture) {
    add(Entry{.key = key, .corners = corners, .uv0 = uv0, .uv1 = uv1, .paint = paint, .texture = texture});
}

/**
 **/
void DepthOrder::triangles(float key, std::span<const World::Point> points, std::span<const uint32_t> indices,
    const glm::vec4& colour, const resource::TextureHandle& texture) {
    triangles(key, points, indices, World::Paint{.colour = colour}, texture);
}

/**
 **/
void DepthOrder::triangles(float key, std::span<const World::Point> points, std::span<const uint32_t> indices,
    const World::Paint& paint, const resource::TextureHandle& texture) {
    // refused here as World refuses it, so a dropped list leaves no entry in a group
    const auto outside = [&points](uint32_t index) {
        return index >= points.size();
    };
    if (points.empty() || indices.empty() || indices.size() % 3 != 0 || std::ranges::any_of(indices, outside)) {
        return;
    }
    Entry entry{.key = key, .corners = {}, .uv0 = glm::vec2(0.0F), .uv1 = glm::vec2(0.0F), .paint = paint, .texture = texture};
    entry.firstPoint = points_.size();
    entry.pointCount = points.size();
    entry.firstIndex = indices_.size();
    entry.indexCount = indices.size();
    points_.insert(points_.end(), points.begin(), points.end());
    indices_.insert(indices_.end(), indices.begin(), indices.end());
    add(entry);
}

/**
 **/
void DepthOrder::group(float key) {
    open_ = key;
    groups_++;
}

/**
 **/
void DepthOrder::close() noexcept {
    open_.reset();
}

/**
 **/
bool DepthOrder::clip(std::span<const glm::vec2> polygon, animation::rig::PolygonClip::Keep keep, const glm::mat4& plane) {
    animation::rig::PolygonClip check;
    if (!open_ || glm::determinant(plane) == 0.0F || !check.set(polygon, keep)) {
        return false;
    }
    Entry entry{.key = *open_, .corners = {}, .uv0 = glm::vec2(0.0F), .uv1 = glm::vec2(0.0F), .paint = {.colour = glm::vec4(0.0F)}};
    entry.firstPoint = polygons_.size();
    entry.pointCount = polygon.size();
    entry.clip = keep;
    entry.plane = plane;
    polygons_.insert(polygons_.end(), polygon.begin(), polygon.end());
    marks_++;
    add(entry);
    return true;
}

/**
 **/
void DepthOrder::unclip() {
    if (!open_) {
        return;
    }
    Entry entry{.key = *open_, .corners = {}, .uv0 = glm::vec2(0.0F), .uv1 = glm::vec2(0.0F), .paint = {.colour = glm::vec4(0.0F)}};
    entry.unclip = true;
    marks_++;
    add(entry);
}

/**
 **/
void DepthOrder::glyph(float key, const World::Corners& corners, const World::Glyph& glyph, const glm::vec4& colour) {
    add(Entry{.key = key, .corners = corners, .uv0 = glm::vec2(0.0F), .uv1 = glm::vec2(0.0F), .paint = {.colour = colour}, .texture = glyph.curveTexture,
        .glyph = glyph});
}

/**
 **/
void DepthOrder::field(float key, uint32_t layer, const World::Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
    const glm::vec4& colour, const resource::TextureHandle& texture, uint32_t ramp, float contrast) {
    add(Entry{.key = key, .corners = corners, .uv0 = uv0, .uv1 = uv1, .paint = {.colour = colour}, .texture = texture, .ramp = ramp, .layer = layer,
        .contrast = contrast});
}

/**
 **/
void DepthOrder::into(World* canvas) const {
    // an order over indices rather than over the entries, so the collection is left as it was
    // added and a caller can hand it to a second canvas
    std::vector<std::size_t> order = items();
    std::stable_sort(order.begin(), order.end(), [this](std::size_t left, std::size_t right) {
        return before(entries_[left], entries_[right]);
    });

    for (const std::size_t index : order) {
        // a group's entries follow one another, since groups do not nest
        const std::optional<std::size_t>& group = entries_[index].group;
        std::size_t member = index;
        bool clipped = false;
        do {
            draw(entries_[member], canvas);
            clipped = clipped || entries_[member].clip.has_value();
            member++;
        } while (group && member < entries_.size() && entries_[member].group == group);
        // a clip never reaches past its group
        if (clipped) {
            canvas->unclip();
        }
    }
}

/**
 **/
std::size_t DepthOrder::size() const noexcept {
    return entries_.size() - marks_;
}

/**
 **/
std::vector<std::size_t> DepthOrder::items() const {
    std::vector<std::size_t> items;
    items.reserve(entries_.size());
    for (std::size_t index = 0; index < entries_.size(); index++) {
        const std::optional<std::size_t>& group = entries_[index].group;
        if (!group || index == 0 || entries_[index - 1].group != group) {
            items.push_back(index);
        }
    }
    return items;
}

/**
 **/
bool DepthOrder::before(const Entry& first, const Entry& second) {
    // a key that is not a number goes last, because a sort given NaN compared as a number
    // has no consistent order and its result is undefined
    const bool firstMissing = std::isnan(first.key);
    const bool secondMissing = std::isnan(second.key);
    if (firstMissing != secondMissing) {
        return secondMissing;
    }
    if (!firstMissing && first.key != second.key) {
        return first.key > second.key;
    }
    // an effect lies beneath its glyph, and a glyph's effects in their order. A group sorts as
    // its first entry would but never as a field, so an effect that opens a figure cannot put
    // the whole figure beneath its neighbours' fields
    const bool firstField = first.ramp.has_value() && !first.group;
    const bool secondField = second.ramp.has_value() && !second.group;
    if (firstField != secondField) {
        return firstField;
    }
    if (firstField && first.layer != second.layer) {
        return first.layer < second.layer;
    }
    if (first.texture != second.texture) {
        return first.texture < second.texture;
    }
    if (pipeline(first.paint) != pipeline(second.paint)) {
        return pipeline(first.paint) < pipeline(second.paint);
    }
    const resource::TextureHandle firstBands = first.glyph ? first.glyph->bandTexture : resource::TextureHandle();
    const resource::TextureHandle secondBands = second.glyph ? second.glyph->bandTexture : resource::TextureHandle();
    return firstBands < secondBands;
}

/**
 **/
int DepthOrder::pipeline(const World::Paint& paint) noexcept {
    // additive is drawn by the normal pipeline, and a dark colour by pipelines of its own
    const World::Blend blend = paint.blend == World::Blend::Additive ? World::Blend::Normal : paint.blend;
    // past every blend, so each blend with a dark colour sorts after every blend without one
    const int twoColoured = static_cast<int>(World::Blend::Screen) + 1;
    return static_cast<int>(blend) + (paint.dark ? twoColoured : 0);
}

/**
 **/
void DepthOrder::add(Entry entry) {
    if (open_) {
        entry.key = *open_;
        entry.group = groups_ - 1;
    }
    entries_.push_back(entry);
}

/**
 **/
void DepthOrder::draw(const Entry& entry, World* canvas) const {
    if (entry.clip) {
        canvas->clip(std::span<const glm::vec2>(polygons_).subspan(entry.firstPoint, entry.pointCount), *entry.clip, entry.plane);
    } else if (entry.unclip) {
        canvas->unclip();
    } else if (entry.glyph) {
        canvas->glyph(entry.corners, *entry.glyph, entry.paint.colour);
    } else if (entry.ramp) {
        canvas->field(entry.corners, entry.uv0, entry.uv1, entry.paint.colour, entry.texture, *entry.ramp, entry.contrast);
    } else if (entry.pointCount > 0) {
        canvas->triangles(std::span<const World::Point>(points_).subspan(entry.firstPoint, entry.pointCount),
            std::span<const uint32_t>(indices_).subspan(entry.firstIndex, entry.indexCount), entry.paint, entry.texture);
    } else {
        canvas->quad(entry.corners, entry.uv0, entry.uv1, entry.paint, entry.texture);
    }
}

};  // namespace v3d::render::realtime::canvas
