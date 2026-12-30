/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/look/EachInput.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "Scene.h"

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::store {

namespace {

/**
 * Whether a path is a file with a name the editor gives a layer's PNG.
 **/
bool ours(const boost::filesystem::path& file) {
    static constexpr std::size_t SHORTEST = 32;
    const std::string stem = file.stem().string();
    boost::system::error_code error;
    return boost::filesystem::is_regular_file(file, error) && file.extension() == ".png" &&
        stem.size() >= SHORTEST && stem.find_first_not_of("0123456789abcdef") == std::string::npos;
}

/**
 * Whether a path has nothing at it. One that cannot be looked at is not known to have nothing.
 **/
bool absent(const boost::filesystem::path& path) {
    boost::system::error_code error;
    return boost::filesystem::status(path, error).type() == boost::filesystem::file_not_found;
}

/**
 * What a directory and those beneath it hold that passes a test, or why they cannot be listed. A
 * directory that is not there holds nothing.
 **/
template <typename Test>
std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> filesOf(const boost::filesystem::path& directory, const Test& test) {
    std::vector<boost::filesystem::path> files;
    if (absent(directory)) {
        return files;
    }
    boost::system::error_code error;
    boost::filesystem::recursive_directory_iterator each(directory, error);
    while (!error && each != boost::filesystem::recursive_directory_iterator()) {
        if (test(each->path())) {
            files.push_back(each->path());
        }
        each.increment(error);
    }
    if (error) {
        return v3d::type::fail(directory.string() + " cannot be listed: " + error.message());
    }
    return files;
}

/**
 * Add the file name of everything a scene shows or paints with. A layer's PNG is named by its
 * content, so its file name alone says which it is, however a path to it is written.
 **/
void addNames(const scene::Scene& scene, std::set<std::string>* names) {
    const auto add = [names](const std::string& path) { names->insert(boost::filesystem::path(path).filename().string()); };
    for (const boost::shared_ptr<const scene::image::File>& file : scene.images()) {
        add(file->path);
        for (const scene::image::Part& part : file->parts) {
            if (part.layer) {
                add(part.layer->image);
            }
        }
    }
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        v3d::material::Material read = *material;
        scene::look::eachInput(&read, [&add](const std::string& /*definition*/, const std::string& /*name*/, const v3d::material::Input* input) {
            if (const auto* const texture = std::get_if<v3d::material::Texture>(input)) {
                add(texture->file);
            } else if (const auto* const constant = std::get_if<v3d::material::Constant>(input)) {
                if (const auto* const named = std::get_if<std::string>(&constant->value)) {
                    add(*named);
                }
            }
            return true;
        });
    }
}

};  // namespace

/**
 **/
Layers::Layers(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& project) :
    logger_(logger),
    project_(project) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Layers::copyTo(const std::set<std::string>& layers, const boost::filesystem::path& to) const {
    for (const std::string& layer : layers) {
        boost::system::error_code error;
        if (!boost::filesystem::is_regular_file(project_ / layer, error)) {
            logger_->get()->warn("the layer {} is not copied, because {} does not hold it", layer, project_.string());
            continue;
        }
        const boost::filesystem::path file = to / layer;
        boost::filesystem::create_directories(file.parent_path(), error);
        if (!error) {
            boost::filesystem::copy_file(project_ / layer, file, boost::filesystem::copy_options::overwrite_existing, error);
        }
        if (error) {
            return v3d::type::fail("Cannot copy a layer to " + file.string() + ": " + error.message());
        }
    }
    return {};
}

/**
 **/
std::expected<std::size_t, v3d::type::Failure> Layers::removeUnused(const scene::Scene& scene, const boost::filesystem::path& document,
    const std::set<boost::filesystem::path>& others) const {
    std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> unused = filesOf(project_ / DIRECTORY, ours);
    if (!unused) {
        return std::unexpected(unused.error());
    }
    std::set<std::string> names;
    for (const std::string& layer : scene.layersNamed()) {
        names.insert(boost::filesystem::path(layer).filename().string());
    }
    addNames(scene, &names);
    const auto drop = [&unused, &names]() {
        std::erase_if(*unused, [&names](const boost::filesystem::path& file) { return names.contains(file.filename().string()); });
    };
    drop();
    // the other documents are read only when there is a file to ask them about
    if (unused->empty()) {
        return std::size_t{ 0 };
    }
    if (const std::expected<void, v3d::type::Failure> added = addOthers(document, others, &names); !added) {
        return std::unexpected(added.error());
    }
    drop();
    std::size_t removed = 0;
    for (const boost::filesystem::path& file : *unused) {
        boost::system::error_code error;
        if (boost::filesystem::remove(file, error)) {
            removed++;
        } else {
            logger_->get()->warn("the layer {} is not used, and cannot be removed: {}", file.string(), error.message());
        }
    }
    return removed;
}

/**
 **/
std::expected<void, v3d::type::Failure> Layers::addOthers(const boost::filesystem::path& document, std::set<boost::filesystem::path> documents,
    std::set<std::string>* names) const {
    for (const char* const directory : { "scenes", "autosave" }) {
        const std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> found =
            filesOf(project_ / directory, [](const boost::filesystem::path& file) { return file.extension() == ".v3d"; });
        if (!found) {
            return std::unexpected(found.error());
        }
        documents.insert(found->begin(), found->end());
    }
    for (const boost::filesystem::path& each : documents) {
        boost::system::error_code error;
        if (absent(each) || boost::filesystem::equivalent(each, document, error)) {
            continue;
        }
        scene::Scene other;
        if (std::expected<void, v3d::type::Failure> read = Scene(logger_).read(each.string(), &other); !read) {
            return read;
        }
        addNames(other, names);
    }
    return {};
}

};  // namespace v3d::editor::store
