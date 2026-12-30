/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <api/animation/rig/Clip.h>
#include <api/image/Factory.h>
#include <api/image/Reader.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/usd/Usd.h>
#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Counted.h"
#include "HeldImages.h"
#include "Outcome.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::document {

namespace {

/**
 * Whether a figure has a clip of a name.
 **/
bool plays(const v3d::interchange::figure::Figure& figure, const std::string& clip) {
    return std::ranges::contains(figure.clips, clip, &v3d::animation::rig::Clip::name);
}

/**
 * How large an image is, which is one of those a file held within itself or a file of its own.
 **/
std::optional<glm::uvec2> measure(const std::vector<v3d::interchange::Image>& images, const std::string& texture) {
    v3d::image::Factory factory;
    const auto held = std::ranges::find(images, texture, &v3d::interchange::Image::name);
    const v3d::image::Decoded read = held == images.end() ? factory.read(texture)
        : factory.read(reinterpret_cast<const unsigned char*>(held->bytes.data()), held->bytes.size(), v3d::image::Factory::kind(texture));
    return read ? std::optional<glm::uvec2>(glm::uvec2((*read)->width(), (*read)->height())) : std::nullopt;
}

};  // namespace

Outcome Document::importScene(const boost::filesystem::path& file, const std::string& clip) {
    const std::string name = file.filename().string();
    std::string extension = file.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    // the renders' own libraries, which a file's materials are translated against
    const boost::filesystem::path materialx = v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory;
    v3d::interchange::Read read;
    if (extension == ".gltf" || extension == ".glb") {
        read = v3d::interchange::gltf::read(file.string(), materialx);
    } else if (extension == ".usd" || extension == ".usda" || extension == ".usdc" || extension == ".usdz") {
        read = v3d::interchange::usd::read(file.string(), materialx);
    } else {
        return v3d::type::fail("import: " + name + " is neither glTF nor USD");
    }
    if (!read) {
        return v3d::type::fail("import: " + read.error().describe());
    }
    const auto has = [&clip](const v3d::interchange::figure::Figure& each) { return plays(each, clip); };
    if (!clip.empty() && std::ranges::none_of(read->scene.figures, has)) {
        return v3d::type::fail("import: no figure in " + name + " has a clip called " + clip);
    }
    scene::exchange::Import imported = scene::exchange::importScene(read->scene, { .rate = scene_->timeline().rate, .metres = scene::metres(scene_->length()),
        .clip = clip, .measure = [&read](const std::string& texture) { return measure(read->scene.images, texture); } });
    for (const std::string& note : read->notes) {
        logger_->get()->warn("import {}: {}", name, note);
    }
    for (const std::string& note : imported.notes) {
        logger_->get()->warn("import {}: {}", name, note);
    }
    if (imported.items.empty() && imported.materials.empty()) {
        return v3d::type::fail("import: " + name + " holds nothing to import");
    }
    if (const std::expected<void, v3d::type::Failure> kept = keepImages(read->scene.images, project_->directory() / TEXTURES, &imported.materials, &imported.pictures);
        !kept) {
        return v3d::type::fail("import: " + kept.error().describe());
    }
    std::string message = "imported " + items(imported.items.size());
    if (!imported.materials.empty()) {
        message += " and " + counted(imported.materials.size(), "material", "materials");
    }
    message += " from " + name;
    const std::size_t left = read->notes.size() + imported.notes.size();
    if (left > 0) {
        message += " - " + counted(left, "thing", "things") + " left out, which the log lists";
    }
    const std::expected<boost::shared_ptr<command::Import>, v3d::type::Failure> command = command::Import::make(scene_, imported, name, project_);
    if (!command) {
        return v3d::type::fail("import: " + command.error().reason);
    }
    return commit(*command, message);
}

};  // namespace v3d::editor::document
