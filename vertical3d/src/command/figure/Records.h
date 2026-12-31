/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include "Picture.h"

#include <boost/filesystem/path.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

/**
 * The image files of a scene as a change leaves them, worked out without changing the scene.
 *
 * Each names its file by the whole path here, so that what a command keeps still names the file
 * once the project is saved in another place. A layer's PNG keeps its path from the project's
 * directory, because each project has its own copy.
 **/
class Records final {
 public:
    /**
     * One image file from before a change and from after it, each by its whole path. Before is
     * nothing for one the change adds.
     **/
    struct Change final {
        std::optional<scene::image::File> before{};
        scene::image::File after;

        bool operator==(const Change& other) const = default;
    };

    /**
     * @param project the directory of the scene's project
     **/
    Records(const scene::Scene& scene, const boost::filesystem::path& project);

    /**
     * The part that is the whole of a picture, and no layer of it. The record of its file is used
     * if there is one, and takes the size the picture has now. Otherwise one is added, named as the
     * file is.
     *
     * @param next the next document id to give, which is moved past one given
     * @return the part's id, or a failure when a rectangle of the file is no longer within it
     **/
    [[nodiscard]] std::expected<std::int64_t, v3d::type::Failure> whole(const Picture& picture, std::int64_t* next);

    /**
     * The same for each of some pictures, in their order.
     **/
    [[nodiscard]] std::expected<std::vector<std::int64_t>, v3d::type::Failure> wholes(const std::vector<Picture>& pictures, std::int64_t* next);

    /**
     * Take the size a picture has now, for a file that has a record.
     *
     * @return nothing, or a failure when a rectangle of the file is no longer within it
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> resize(const Picture& picture);

    /**
     * A part of an image file that an import read: the part of the file's record that is the same
     * area, or a new one. The record of the file is used if there is one, and takes the size read.
     * Otherwise one is added, with the name and the pixels to a unit of the file read.
     *
     * @param file the file by its whole path, and the part it is asked for
     * @param measured whether the file could be read. A record keeps its size when it could not
     * @return the part's id, or a failure when a rectangle of the file is not within it
     **/
    [[nodiscard]] std::expected<std::int64_t, v3d::type::Failure> part(const scene::image::File& file, const scene::image::Part& part, bool measured,
        std::int64_t* next);

    /**
     * Take the layers of a painted file that was read, with its size and its pixels to a unit. The
     * record of the file is used if there is one, and keeps its name and every part that is no
     * layer. The layers it had go, so nothing may show one of them. Otherwise a record is added.
     *
     * @param file the file by its whole path, whose parts are layers
     * @return the id of each part, in their order, or a failure when the record cannot be held
     **/
    [[nodiscard]] std::expected<std::vector<std::int64_t>, v3d::type::Failure> painted(const scene::image::File& file, std::int64_t* next);

    /**
     * Set the pixels to a unit of a file.
     *
     * @param image the id of a file the scene has a record of
     * @return nothing, or a failure when the number is not one a file can have
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> scale(const v3d::material::Id& image, float pixelsPerUnit);

    /**
     * How large a part is at its file's pixels to a unit.
     * @return the width and the height, or 1 by 1 for a part no file has
     **/
    glm::vec2 units(std::int64_t part) const;

    /**
     * @return each file that differs from the scene's
     **/
    std::vector<Change> changes() const;

 private:
    /**
     * @return the change of a file by its whole path, or null
     **/
    Change* named(const boost::filesystem::path& file);

    std::vector<Change> files_;
};

/**
 * Hold image files in a scene as some changes leave them, each named as a project names it.
 *
 * @param project the directory of the scene's project
 * @throws std::logic_error when the scene refuses one
 **/
void hold(scene::Scene* scene, const std::vector<Records::Change>& changes, const boost::filesystem::path& project);

/**
 * Take the changes back. Nothing shows a file they added by then.
 * @throws std::logic_error when a file they added is still shown
 **/
void letGo(scene::Scene* scene, const std::vector<Records::Change>& changes, const boost::filesystem::path& project);

};  // namespace v3d::editor::command::figure
