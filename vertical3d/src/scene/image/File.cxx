/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "File.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <limits>
#include <set>
#include <string>

#include "Area.h"
#include "Layer.h"
#include "Part.h"

#include <boost/filesystem/path.hpp>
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

/**
 * Whether a run of pixels along one axis is not empty, and ends where a signed number can say.
 **/
bool sound(glm::int32 first, glm::uint count) {
    return count > 0 && std::int64_t{ first } + count <= std::numeric_limits<glm::int32>::max();
}

/**
 * What is wrong with a layer, or an empty string.
 **/
std::string wrongWith(const Layer& layer) {
    if (!sound(layer.frame.corner.x, layer.frame.size.x) || !sound(layer.frame.corner.y, layer.frame.size.y)) {
        return "has a frame that is empty or too far from the canvas";
    }
    return File::inProject(layer.image) ? "" : "has no image of its own within the project";
}

};  // namespace

/**
 **/
bool File::inProject(const std::string& entry) {
    // boost reads a drive and a backslash on Windows alone, and every platform has to agree
    std::string slashed = entry;
    std::ranges::replace(slashed, '\\', '/');
    const bool rooted = slashed.starts_with('/') || (slashed.size() > 1 && slashed[1] == ':');
    const boost::filesystem::path path(slashed);
    return !rooted && path.has_filename() &&
        std::ranges::none_of(path, [](const boost::filesystem::path& step) { return step == ".." || step == "."; });
}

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
        if (part.layer && part.area) {
            return v3d::type::fail("its part '" + part.name + "' is both a rectangle and a layer");
        }
        if (const std::string wrong = part.layer ? wrongWith(*part.layer) : ""; !wrong.empty()) {
            return v3d::type::fail("its layer '" + part.name + "' " + wrong);
        }
        if (part.area && (!within(part.area->corner.x, part.area->size.x, size.x) || !within(part.area->corner.y, part.area->size.y, size.y))) {
            return v3d::type::fail("its part '" + part.name + "' is empty or is not within the image");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::image
