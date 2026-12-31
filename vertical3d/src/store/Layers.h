/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <set>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 * The PNGs of a project's layers. Each is named by its content, as hexadecimal digits in lower
 * case, at least 32 of them.
 **/
class Layers final {
 public:
    /**
     * The directory that holds them, relative to the project's.
     **/
    static constexpr const char* DIRECTORY = "assets/layers";

    /**
     * @param project the project's directory
     **/
    Layers(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& project);

    /**
     * Write a layer's pixels as a PNG of the project. Its name is made from its size, its channel
     * type and its pixels, so layers that are alike share a file, and one that is there already is
     * left as it is.
     *
     * @param pixels an sRGB image of 8 or 16 bits a channel
     * @return the PNG's path from the project's directory, with "/" between directories, or why it
     *         was not written
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> keep(const v3d::image::Image& pixels) const;

    /**
     * Read a layer's PNG at the depth it was written with.
     *
     * @param layer its path from the project's directory
     * @return the pixels, or why it was not read
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> read(const std::string& layer) const;

    /**
     * Copy PNGs to another project, each to the same place in it. One that is not there is left
     * out with a warning, since what shows it is drawn plain in either project.
     *
     * @param layers their paths from the project's directory
     * @param to the other project's directory
     * @return nothing, or why one was not copied
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> copyTo(const std::set<std::string>& layers, const boost::filesystem::path& to) const;

    /**
     * Remove each PNG that nothing names any more.
     *
     * One is kept when the scene names it, or when it was a layer's at any time since the scene
     * was last cleared, since the history can put that layer back. One that any other document or
     * recovery database of the project names is kept as well. When one of those cannot be read,
     * nothing is removed. A file whose name is not one the editor gives is never removed.
     *
     * @param document the scene's own document, just saved, which is not read
     * @param others documents to read beside those in the project's scenes and autosave directories
     * @return how many were removed, or why none was
     **/
    [[nodiscard]] std::expected<std::size_t, v3d::type::Failure> removeUnused(const scene::Scene& scene, const boost::filesystem::path& document,
        const std::set<boost::filesystem::path>& others) const;

 private:
    /**
     * Add the name of every file that the project's other documents name.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> addOthers(const boost::filesystem::path& document,
        std::set<boost::filesystem::path> documents, std::set<std::string>* names) const;

    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::filesystem::path project_;
};

};  // namespace v3d::editor::store
