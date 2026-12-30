/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pictures.h"

#include <api/animation/rig/Image.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/Into.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace rig = v3d::animation::rig;

/**
 * How far from a whole pixel an edge can be and still be on it. A UV is a float, so an edge read
 * from one is a little off in a large image.
 **/
constexpr double SAME_PIXEL = 0.02;

/**
 * Each number, or the whole one it stands for.
 **/
glm::dvec2 snapped(const glm::dvec2& at) {
    const glm::dvec2 whole = glm::round(at);
    return { std::abs(at.x - whole.x) <= SAME_PIXEL ? whole.x : at.x, std::abs(at.y - whole.y) <= SAME_PIXEL ? whole.y : at.y };
}

};  // namespace

/**
 **/
Pictures::Pictures(const Into::Measure& measure, std::vector<std::string>* notes) : measure_(measure), notes_(notes) {
}

/**
 **/
std::optional<std::size_t> Pictures::fileOf(const rig::Image& image) {
    if (image.texture.empty() || !std::isfinite(image.min.x) || !std::isfinite(image.min.y) || !std::isfinite(image.max.x) || !std::isfinite(image.max.y)) {
        return std::nullopt;
    }
    const auto [place, fresh] = places_.try_emplace(image.texture, files_.size());
    if (fresh) {
        const std::optional<glm::uvec2> size = measure_ ? measure_(image.texture) : std::nullopt;
        const bool measured = size && size->x > 0 && size->y > 0;
        const boost::filesystem::path file(image.texture);
        files_.push_back({ .file = { .id = {}, .name = file.stem().string(), .path = image.texture, .size = measured ? *size : glm::uvec2(1U) }, .measured = measured });
        if (!measured) {
            notes_->push_back("the image " + file.filename().string() + " cannot be read, so each region of it shows the whole");
        }
    }
    return place->second;
}

/**
 **/
std::int64_t Pictures::part(std::size_t file, const std::string& name, const glm::dvec2& corner, const glm::dvec2& end) {
    image::File& held = files_[file].file;
    std::optional<image::Area> area = image::Area{ .corner = glm::uvec2(corner), .size = glm::uvec2(end - corner) };
    if (area->size == held.size) {
        area.reset();
    }
    const auto found = std::ranges::find(held.parts, area, &image::Part::area);
    if (found != held.parts.end()) {
        return found->id;
    }
    held.parts.push_back({ .id = next_++, .name = area ? name : held.name, .area = area });
    return held.parts.back().id;
}

/**
 **/
std::optional<std::int64_t> Pictures::nearest(const rig::Image& image, const std::string& name) {
    const std::optional<std::size_t> file = fileOf(image);
    if (!file) {
        return std::nullopt;
    }
    const glm::dvec2 size(files_[*file].file.size);
    if (!files_[*file].measured) {
        return part(*file, name, glm::dvec2(0.0), size);
    }
    const glm::dvec2 low = snapped(glm::dvec2(image.min) * size);
    const glm::dvec2 high = snapped(glm::dvec2(image.max) * size);
    const glm::dvec2 corner = glm::clamp(glm::round(low), glm::dvec2(0.0), size - 1.0);
    const glm::dvec2 end = glm::clamp(glm::round(high), corner + 1.0, size);
    if ((corner != low || end != high) && rounded_.insert(*file).second) {
        notes_->push_back("the image " + files_[*file].file.name + " is shown by parts that are not whole pixels of it, so each shows the nearest that is");
    }
    return part(*file, name, corner, end);
}

/**
 **/
std::optional<std::int64_t> Pictures::around(const rig::Image& image, const std::string& name, Stretch* stretch) {
    *stretch = Stretch();
    const std::optional<std::size_t> file = fileOf(image);
    if (!file) {
        return std::nullopt;
    }
    const glm::dvec2 size(files_[*file].file.size);
    const glm::dvec2 low = snapped(glm::dvec2(image.min) * size);
    const glm::dvec2 high = snapped(glm::dvec2(image.max) * size);
    glm::dvec2 corner(0.0);
    glm::dvec2 end = size;
    if (files_[*file].measured) {
        corner = glm::clamp(glm::floor(low), glm::dvec2(0.0), size - 1.0);
        end = glm::clamp(glm::ceil(high), corner + 1.0, size);
    }
    if (corner != low || end != high) {
        *stretch = { .scale = glm::vec2((high - low) / (end - corner)), .offset = glm::vec2((low - corner) / (end - corner)) };
    }
    return part(*file, name, corner, end);
}

/**
 **/
rig::Image Pictures::drawn(const rig::Image& image, const Stretch& stretch) {
    if (stretch.scale.x == 0.0F || stretch.scale.y == 0.0F) {
        return image;
    }
    const glm::vec2 size = (image.max - image.min) / stretch.scale;
    const glm::vec2 min = image.min - (stretch.offset * size);
    return { .texture = image.texture, .min = min, .max = min + size };
}

/**
 **/
void Pictures::show(std::int64_t part, const glm::vec2& size) {
    for (std::size_t file = 0; file < files_.size(); file++) {
        image::File& held = files_[file].file;
        const auto found = std::ranges::find(held.parts, part, &image::Part::id);
        if (found == held.parts.end() || !files_[file].measured || scaled_.contains(file)) {
            continue;
        }
        const float pixels = static_cast<float>(found->area ? found->area->size.x : held.size.x) / size.x;
        if (std::isfinite(pixels) && pixels > 0.0F) {
            held.pixelsPerUnit = pixels;
            scaled_.insert(file);
        }
    }
}

/**
 **/
std::vector<Import::Picture> Pictures::files(const std::set<std::int64_t>& parts) const {
    std::vector<Import::Picture> kept;
    for (Import::Picture picture : files_) {
        std::erase_if(picture.file.parts, [&parts](const image::Part& each) { return !parts.contains(each.id); });
        if (!picture.file.parts.empty()) {
            kept.push_back(picture);
        }
    }
    return kept;
}

};  // namespace v3d::editor::scene::exchange::cutout
