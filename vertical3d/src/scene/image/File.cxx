/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "File.h"

#include <api/type/Failure.h>

#include <cmath>
#include <cstdint>
#include <expected>
#include <set>

#include "Area.h"
#include "Part.h"

#include <glm/vec2.hpp>

namespace v3d::editor::scene::image {

namespace {

/**
 * Whether a run of pixels along one axis lies within a length, and is not empty. It is worked out
 * so that no sum can wrap.
 **/
bool within(glm::uint first, glm::uint count, glm::uint length) {
    return count > 0 && count <= length && first <= length - count;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> File::check() const {
    if (path.empty()) {
        return v3d::type::fail("it names no file");
    }
    if (size.x == 0 || size.y == 0) {
        return v3d::type::fail("its size is not above zero");
    }
    if (!std::isfinite(pixelsPerUnit) || pixelsPerUnit <= 0.0F) {
        return v3d::type::fail("its pixels to a unit are not above zero");
    }
    std::set<std::int64_t> ids;
    for (const Part& part : parts) {
        if (part.id <= 0 || !ids.insert(part.id).second) {
            return v3d::type::fail("its part '" + part.name + "' has no id of its own");
        }
        if (part.area && (!within(part.area->corner.x, part.area->size.x, size.x) || !within(part.area->corner.y, part.area->size.y, size.y))) {
            return v3d::type::fail("its part '" + part.name + "' is empty or is not within the image");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::image
