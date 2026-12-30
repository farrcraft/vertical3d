/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Project.h"

#include <api/asset/File.h>
#include <api/asset/Json.h>
#include <api/asset/Migration.h>
#include <api/asset/Writer.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "Layers.h"
#include "Scene.h"

#include <boost/filesystem.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 **/
bool Project::inside(const std::string& entry) {
    const boost::filesystem::path path(entry);
    if (path.empty() || !path.is_relative() || path.has_root_name() || !path.has_filename()) {
        return false;
    }
    return std::none_of(path.begin(), path.end(),
        [](const boost::filesystem::path& part) { return part == ".." || part == "."; });
}

/**
 **/
std::expected<Project::Manifest, v3d::type::Failure> Project::readManifest(const boost::filesystem::path& path) {
    const std::optional<std::string> text = v3d::asset::readFile(path.string());
    if (!text || text->empty()) {
        return v3d::type::fail("No project manifest to read at " + path.string());
    }
    boost::system::error_code error;
    const boost::json::value document = boost::json::parse(*text, error);
    if (error || !document.is_object()) {
        return v3d::type::fail(path.string() + " is not a project manifest: " + error.message());
    }

    // an older manifest is migrated one version at a time. The format has one version, so the
    // migration chain is empty
    boost::json::object root = document.as_object();
    switch (v3d::asset::readForward(&root, Project::VERSION, {})) {
        case v3d::asset::Reading::Current:
        case v3d::asset::Reading::Migrated:
            break;
        case v3d::asset::Reading::Newer:
            return v3d::type::fail(path.string() + " was written by a later build, which this one cannot read");
        case v3d::asset::Reading::Refused:
            return v3d::type::fail(path.string() + " has no version this build can read");
    }

    if (v3d::asset::readString(root, "format") != std::optional<std::string>(FORMAT)) {
        return v3d::type::fail(path.string() + " is not a project manifest");
    }
    Manifest manifest;
    const std::optional<std::string> name = v3d::asset::readString(root, "name");
    if (!name) {
        return v3d::type::fail(path.string() + " does not name its project");
    }
    manifest.name = *name;
    const boost::json::array* scenes = v3d::asset::readArray(root, "scenes");
    if (scenes == nullptr || scenes->empty()) {
        return v3d::type::fail(path.string() + " lists no scenes");
    }
    for (const boost::json::value& entry : *scenes) {
        const std::string scene = entry.is_string() ? std::string(entry.as_string()) : std::string();
        if (!inside(scene)) {
            return v3d::type::fail(path.string() + " lists a scene that is not a path inside the project");
        }
        manifest.scenes.push_back(scene);
    }
    return manifest;
}

/**
 **/
const int Project::VERSION = 1;

/**
 **/
const char* const Project::MANIFEST = "project.json";

/**
 **/
const std::vector<std::string>& Project::layout() {
    static const std::vector<std::string> directories{ "scenes", "assets", "cache", "renders", "autosave" };
    return directories;
}

/**
 **/
Project::Project(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& directory) :
    logger_(logger),
    store_(logger),
    recoveryStore_(logger),
    directory_(directory),
    name_("untitled"),
    scenes_{ FIRST_SCENE } {
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::open(const boost::filesystem::path& manifest, const boost::shared_ptr<scene::Scene>& scene) {
    if (!scene) {
        throw std::invalid_argument("a project is opened into a scene");
    }
    const std::expected<Manifest, v3d::type::Failure> read = readManifest(manifest);
    if (!read) {
        return std::unexpected(read.error());
    }
    const boost::filesystem::path directory = manifest.parent_path();
    if (std::expected<void, v3d::type::Failure> document = store_.read((directory / read->scenes.front()).string(), scene.get()); !document) {
        return document;
    }
    directory_ = directory;
    name_ = read->name;
    scenes_ = read->scenes;
    logger_->get()->info("opened {} from {}", name_, directory_.string());
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::save(const boost::shared_ptr<scene::Scene>& scene) {
    if (std::expected<void, v3d::type::Failure> written = write(directory_, scene); !written) {
        return written;
    }
    // the document holds everything the recovery database did
    discardRecovery();
    std::set<boost::filesystem::path> others;
    for (const std::string& entry : scenes_) {
        others.insert(directory_ / entry);
    }
    // the scene is saved whether or not the files it no longer needs can be removed
    if (const std::expected<std::size_t, v3d::type::Failure> removed = Layers(logger_, directory_).removeUnused(*scene, this->scene(), others); !removed) {
        logger_->get()->warn("Unused layers are kept: {}", removed.error().describe());
    } else if (*removed > 0) {
        logger_->get()->info("removed {} unused layers", *removed);
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::saveAs(const boost::filesystem::path& directory, const boost::shared_ptr<scene::Scene>& scene) {
    boost::system::error_code error;
    if (boost::filesystem::exists(directory, error)) {
        return v3d::type::fail("A new project cannot go at " + directory.string() + ", which is already there");
    }
    if (!scene) {
        throw std::invalid_argument("a project writes a scene");
    }
    if (std::expected<void, v3d::type::Failure> copied = Layers(logger_, directory_).copyTo(scene->layersNamed(), directory); !copied) {
        return copied;
    }
    if (std::expected<void, v3d::type::Failure> written = write(directory, scene); !written) {
        return written;
    }
    discardRecovery();
    directory_ = directory;
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::autosave(const boost::shared_ptr<scene::Scene>& scene) {
    if (!scene) {
        throw std::invalid_argument("an autosave writes a scene");
    }
    const boost::filesystem::path path = recovery();
    boost::system::error_code error;
    boost::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        return v3d::type::fail("Cannot make " + path.parent_path().string() + ": " + error.message());
    }
    return recoveryStore_.write(path.string(), *scene);
}

/**
 **/
boost::filesystem::path Project::recovery() const {
    return directory_ / "autosave" / boost::filesystem::path(scenes_.front()).filename();
}

/**
 **/
bool Project::recoverable() const {
    boost::system::error_code error;
    const boost::filesystem::path path = recovery();
    if (!boost::filesystem::is_regular_file(path, error)) {
        return false;
    }
    const boost::filesystem::path document = scene();
    if (!boost::filesystem::exists(document, error)) {
        return true;
    }
    return boost::filesystem::last_write_time(path, error) > boost::filesystem::last_write_time(document, error);
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::recover(const boost::shared_ptr<scene::Scene>& scene) {
    if (!scene) {
        throw std::invalid_argument("a recovery is read into a scene");
    }
    // read through the recovery store, so the next autosave goes on from what it holds
    if (std::expected<void, v3d::type::Failure> read = recoveryStore_.read(recovery().string(), scene.get()); !read) {
        return read;
    }
    logger_->get()->info("recovered {} from {}", name_, recovery().string());
    return {};
}

/**
 **/
void Project::discardRecovery() {
    boost::system::error_code error;
    boost::filesystem::remove(recovery(), error);
}

/**
 **/
const Scene::Written& Project::autosaved() const noexcept {
    return recoveryStore_.written();
}

/**
 **/
const boost::filesystem::path& Project::directory() const noexcept {
    return directory_;
}

/**
 **/
boost::filesystem::path Project::scene() const {
    return directory_ / scenes_.front();
}

/**
 **/
const Scene::Written& Project::written() const noexcept {
    return store_.written();
}

/**
 **/
const std::string& Project::name() const noexcept {
    return name_;
}

/**
 **/
void Project::name(const std::string& title) {
    name_ = title;
}

/**
 **/
std::expected<void, v3d::type::Failure> Project::write(const boost::filesystem::path& directory, const boost::shared_ptr<scene::Scene>& scene) {
    if (!scene) {
        throw std::invalid_argument("a project writes a scene");
    }
    boost::system::error_code error;
    for (const std::string& part : layout()) {
        boost::filesystem::create_directories(directory / part, error);
        if (error) {
            return v3d::type::fail("Cannot make " + (directory / part).string() + ": " + error.message());
        }
    }
    const boost::filesystem::path scenePath = directory / scenes_.front();
    boost::filesystem::create_directories(scenePath.parent_path(), error);
    if (error) {
        return v3d::type::fail("Cannot make " + scenePath.parent_path().string() + ": " + error.message());
    }
    if (std::expected<void, v3d::type::Failure> written = store_.write(scenePath.string(), *scene); !written) {
        return written;
    }

    // written after the scene, so a manifest is never left naming a scene that was not written
    boost::json::array scenes;
    for (const std::string& entry : scenes_) {
        scenes.emplace_back(entry);
    }
    boost::json::object root;
    root["version"] = VERSION;
    root["format"] = FORMAT;
    root["name"] = name_;
    root["scenes"] = scenes;
    if (const std::expected<void, v3d::type::Failure> written = v3d::asset::writeDocument(directory / MANIFEST, root); !written) {
        return v3d::type::fail("Cannot write the project manifest: " + written.error().reason);
    }
    logger_->get()->info("saved {} to {}", name_, directory.string());
    return {};
}

};  // namespace v3d::editor::store
