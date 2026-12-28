/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Records.h"

#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Picture.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

/**
 **/
Records::Records(const scene::Scene& scene, const boost::filesystem::path& project) {
    for (const boost::shared_ptr<const scene::image::File>& file : scene.images()) {
        scene::image::File held = *file;
        held.path = store::fileOf(file->path, project).generic_string();
        files_.push_back({ .before = held, .after = held });
    }
}

/**
 **/
Records::Change* Records::named(const boost::filesystem::path& file) {
    const std::string path = file.generic_string();
    const auto found = std::ranges::find_if(files_, [&path](const Change& each) { return each.after.path == path; });
    return found == files_.end() ? nullptr : &*found;
}

/**
 **/
std::expected<void, v3d::type::Failure> Records::resize(const Picture& picture) {
    Change* const held = named(picture.file);
    if (held == nullptr) {
        return v3d::type::fail("there is no image " + picture.file.generic_string());
    }
    held->after.size = picture.size;
    if (const auto checked = held->after.check(); !checked) {
        return v3d::type::fail(picture.file.filename().string() + " cannot be used: " + checked.error().reason);
    }
    return {};
}

/**
 **/
std::expected<std::int64_t, v3d::type::Failure> Records::whole(const Picture& picture, std::int64_t* next) {
    const std::string name = picture.file.stem().string();
    if (named(picture.file) == nullptr) {
        files_.push_back({ .after = { .id = v3d::material::Id::make(), .name = name, .path = picture.file.generic_string() } });
    }
    if (const auto taken = resize(picture); !taken) {
        return std::unexpected(taken.error());
    }
    std::vector<scene::image::Part>& parts = named(picture.file)->after.parts;
    const auto found = std::ranges::find_if(parts, [](const scene::image::Part& each) { return !each.area; });
    if (found != parts.end()) {
        return found->id;
    }
    parts.push_back({ .id = (*next)++, .name = name });
    return parts.back().id;
}

/**
 **/
std::expected<std::vector<std::int64_t>, v3d::type::Failure> Records::wholes(const std::vector<Picture>& pictures, std::int64_t* next) {
    std::vector<std::int64_t> parts;
    for (const Picture& picture : pictures) {
        const std::expected<std::int64_t, v3d::type::Failure> part = whole(picture, next);
        if (!part) {
            return std::unexpected(part.error());
        }
        parts.push_back(*part);
    }
    return parts;
}

/**
 **/
std::expected<void, v3d::type::Failure> Records::scale(const v3d::material::Id& image, float pixelsPerUnit) {
    const auto found = std::ranges::find_if(files_, [&image](const Change& each) { return each.after.id == image; });
    if (found == files_.end()) {
        return v3d::type::fail("there is no such image");
    }
    found->after.pixelsPerUnit = pixelsPerUnit;
    if (const auto checked = found->after.check(); !checked) {
        return v3d::type::fail(found->after.name + " cannot be used: " + checked.error().reason);
    }
    return {};
}

/**
 **/
glm::vec2 Records::units(std::int64_t part) const {
    for (const Change& each : files_) {
        const auto found = std::ranges::find(each.after.parts, part, &scene::image::Part::id);
        if (found != each.after.parts.end()) {
            return glm::vec2(found->area ? found->area->size : each.after.size) / each.after.pixelsPerUnit;
        }
    }
    return glm::vec2(1.0F);
}

/**
 **/
std::vector<Records::Change> Records::changes() const {
    std::vector<Change> changed;
    for (const Change& each : files_) {
        if (each.before != each.after) {
            changed.push_back(each);
        }
    }
    return changed;
}

};  // namespace v3d::editor::command::figure
