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
#include <stdexcept>
#include <string>
#include <vector>

#include "Picture.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

namespace {

/**
 * Hold an image file in a scene, in the place of its record or as a new one.
 **/
void put(scene::Scene* scene, const scene::image::File& file, const boost::filesystem::path& project) {
    scene::image::File named = file;
    named.path = store::entryOf(file.path, project);
    const scene::Scene::Imaged taken = scene->image(file.id) ? scene->replace(named) : scene->add(named);
    if (!taken) {
        throw std::logic_error("a figure's kept image is refused: " + taken.error().reason);
    }
}

};  // namespace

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
    const auto found = std::ranges::find_if(parts, [](const scene::image::Part& each) { return !each.area && !each.layer; });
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
std::expected<std::int64_t, v3d::type::Failure> Records::part(const scene::image::File& file, const scene::image::Part& part, bool measured, std::int64_t* next) {
    const boost::filesystem::path path(file.path);
    Change* held = named(path);
    if (held == nullptr) {
        held = &files_.emplace_back(Change{ .after = { .id = v3d::material::Id::make(), .name = file.name, .path = path.generic_string(), .size = file.size,
            .pixelsPerUnit = file.pixelsPerUnit } });
    }
    const glm::uvec2 size = measured ? file.size : held->after.size;
    std::vector<scene::image::Part>& parts = held->after.parts;
    std::int64_t id = 0;
    const auto found = std::ranges::find_if(parts, [&part](const scene::image::Part& each) { return !each.layer && each.area == part.area; });
    if (found == parts.end()) {
        id = (*next)++;
        parts.push_back({ .id = id, .name = part.name, .area = part.area });
    } else {
        id = found->id;
    }
    const std::expected<void, v3d::type::Failure> taken = resize({ .file = path, .size = size });
    return taken.transform([id]() { return id; });
}

/**
 **/
std::expected<std::vector<std::int64_t>, v3d::type::Failure> Records::painted(const scene::image::File& file, std::int64_t* next) {
    const boost::filesystem::path path(file.path);
    Change* held = named(path);
    if (held == nullptr) {
        held = &files_.emplace_back(Change{ .after = { .id = v3d::material::Id::make(), .name = file.name, .path = path.generic_string() } });
    }
    std::vector<scene::image::Part>& parts = held->after.parts;
    std::erase_if(parts, [](const scene::image::Part& each) { return each.layer.has_value(); });
    std::vector<std::int64_t> ids;
    for (scene::image::Part part : file.parts) {
        part.id = (*next)++;
        ids.push_back(part.id);
        parts.push_back(part);
    }
    held->after.pixelsPerUnit = file.pixelsPerUnit;
    const std::expected<void, v3d::type::Failure> taken = resize({ .file = path, .size = file.size });
    return taken.transform([&ids]() { return ids; });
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
            return glm::vec2(found->size(each.after.size)) / each.after.pixelsPerUnit;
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

/**
 **/
void hold(scene::Scene* scene, const std::vector<Records::Change>& changes, const boost::filesystem::path& project) {
    for (const Records::Change& change : changes) {
        put(scene, change.after, project);
    }
}

/**
 **/
void letGo(scene::Scene* scene, const std::vector<Records::Change>& changes, const boost::filesystem::path& project) {
    for (const Records::Change& change : changes) {
        if (change.before) {
            put(scene, *change.before, project);
        } else if (!scene->removeImage(change.after.id)) {
            throw std::logic_error("an image a change added is still shown once it is undone");
        }
    }
}

};  // namespace v3d::editor::command::figure
