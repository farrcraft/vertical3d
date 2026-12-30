/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>
#include <vector>

#include "Scene.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 * The project being edited: a directory holding a manifest, its scenes, and the directories
 * the rest of a project's files go in.
 *
 * The manifest, project.json, is a JSON document written atomically. It holds the format
 * version, the project's name and the paths of its scenes, each relative to the directory.
 * The editor edits the first scene. A save makes every directory of the layout that is
 * missing, writes the scene, and then the manifest.
 *
 * A save that succeeds then removes the PNGs of layers that neither the scene, its history nor any
 * other document of the project names, as Layers::removeUnused() does.
 *
 * Reading replaces everything the scene holds. The history describes a scene that is being
 * thrown away, so the caller clears it.
 *
 * **Autosave.** autosave() writes the scene's changes into a recovery database in the
 * autosave directory, under the scene's own file name, and never into the scene's document.
 * It has a store of its own, so it writes only what changed since the last autosave. A save
 * removes the recovery database, and so does discardRecovery(). One that is newer than the
 * scene's document, or that has no document beside it, holds changes no save kept, and
 * recoverable() says so.
 *
 * A call that reads or writes returns why it could not, naming the file. Each is given the scene
 * the editor edits, and throws std::invalid_argument for a null one.
 **/
class Project final {
 public:
    /**
     * The manifest's format version. read() migrates an older manifest forward one version at
     * a time, and refuses a later one.
     **/
    static const int VERSION;

    /**
     * The manifest's name within the project directory.
     **/
    static const char* const MANIFEST;

    /**
     * The directories every project has, relative to the project directory.
     **/
    static const std::vector<std::string>& layout();

    /**
     * @param directory the project a save writes to until one is opened or saved elsewhere
     **/
    Project(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& directory);

    /**
     * Open a project by its manifest, and read its first scene into the scene.
     *
     * Nothing changes, the scene and this project included, unless the manifest and the scene
     * are both read whole.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> open(const boost::filesystem::path& manifest,
        const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Write the scene into this project's directory.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> save(const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Write the scene as a new project, which becomes this project if the write succeeds. The PNG
     * of each layer the scene and its history name is copied into it.
     *
     * @param directory where the new project goes. It must not exist yet
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> saveAs(const boost::filesystem::path& directory,
        const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Write the scene's changes into the recovery database.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> autosave(const boost::shared_ptr<scene::Scene>& scene);

    /**
     * @return where the recovery database for the scene is
     **/
    boost::filesystem::path recovery() const;

    /**
     * @return whether there is a recovery database newer than the scene's document, or one
     *         with no document beside it
     **/
    bool recoverable() const;

    /**
     * Replace the scene with what the recovery database holds. The database stays until the
     * next save or discardRecovery(), so recovering again gives the same scene.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> recover(const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Remove the recovery database, as a save does, or as discarding the changes does.
     **/
    void discardRecovery();

    /**
     * @return what the last autosave wrote
     **/
    const Scene::Written& autosaved() const noexcept;

    /**
     * @return the project's directory
     **/
    const boost::filesystem::path& directory() const noexcept;

    /**
     * @return the scene the editor edits, inside the directory
     **/
    boost::filesystem::path scene() const;

    /**
     * @return what the last save wrote of the scene
     **/
    const Scene::Written& written() const noexcept;

    /**
     * @return what the project is called, which the manifest holds
     **/
    const std::string& name() const noexcept;

    /**
     **/
    void name(const std::string& title);

 private:
    /**
     * What the manifest's "format" says, so a JSON file that is not a manifest is refused.
     **/
    static constexpr const char* FORMAT = "v3d-project";

    /**
     * The scene a new project has.
     **/
    static constexpr const char* FIRST_SCENE = "scenes/main.v3d";

    /**
     * What a manifest holds.
     **/
    struct Manifest {
        std::string name;
        std::vector<std::string> scenes;
    };

    /**
     * Whether a path in the manifest names a file inside the project. An absolute path, or one
     * that climbs out with "..", would let a manifest write a scene anywhere.
     **/
    static bool inside(const std::string& entry);

    /**
     * Read a manifest.
     * @return the manifest, or why it is not one this build can read
     **/
    static std::expected<Manifest, v3d::type::Failure> readManifest(const boost::filesystem::path& path);

    /**
     * Write the layout, the scene and the manifest into a directory.
     **/
    std::expected<void, v3d::type::Failure> write(const boost::filesystem::path& directory, const boost::shared_ptr<scene::Scene>& scene);

    boost::shared_ptr<v3d::log::Logger> logger_;
    Scene store_;
    Scene recoveryStore_;
    boost::filesystem::path directory_;
    std::string name_;
    std::vector<std::string> scenes_;
};

};  // namespace v3d::editor::store
