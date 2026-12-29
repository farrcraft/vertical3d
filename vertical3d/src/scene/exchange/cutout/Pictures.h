/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Image.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/Into.h>
#include <vertical3d/src/scene/image/Area.h>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * The image files the figures of an import show, each once, with the parts of them that are shown.
 *
 * A rig names a part of a texture by any two corners. The editor's parts are whole pixels, so one
 * that is not is either rounded or, for a mesh, widened with the mesh's UVs drawn in to match.
 *
 * Parts are numbered from 1 across all the files.
 **/
class Pictures final {
 public:
    /**
     * Takes a UV across a rig's image to one across the part that holds it, with v running down.
     **/
    struct Stretch final {
        glm::vec2 scale{ 1.0F };
        glm::vec2 offset{ 0.0F };
    };

    /**
     * @param notes gains a line for each file that cannot be measured, and for each with a part
     *        that was rounded. It outlives this
     **/
    Pictures(const Into::Measure& measure, std::vector<std::string>* notes);

    /**
     * The part nearest to an image of a rig. For a file that cannot be measured it is the whole.
     *
     * @param name what the part is called if it is new
     * @return the part's number, or nothing for an image that names no texture
     **/
    std::optional<std::int64_t> nearest(const v3d::animation::rig::Image& image, const std::string& name);

    /**
     * The smallest part that holds all of an image of a rig. For a file that cannot be measured it
     * is the whole.
     *
     * @param stretch receives what takes the image's UVs to the part's
     **/
    std::optional<std::int64_t> around(const v3d::animation::rig::Image& image, const std::string& name, Stretch* stretch);

    /**
     * The image to show through UVs that were stretched, so that they show what they did of the one
     * given.
     **/
    static v3d::animation::rig::Image drawn(const v3d::animation::rig::Image& image, const Stretch& stretch);

    /**
     * Give a file the pixels to a unit that a region of a size shows one of its parts at. The
     * first region of a file decides it.
     **/
    void show(std::int64_t part, const glm::vec2& size);

    /**
     * The files with only some of their parts, in the order they were first shown. A file with none
     * of the parts is left out.
     **/
    std::vector<Import::Picture> files(const std::set<std::int64_t>& parts) const;

 private:
    /**
     * The file of a texture, measured when it is first asked for.
     * @return its place in files_, or nothing for an image that names none or is not finite
     **/
    std::optional<std::size_t> fileOf(const v3d::animation::rig::Image& image);

    /**
     * The number of a part of a file, which is added if it is new.
     **/
    std::int64_t part(std::size_t file, const std::string& name, const glm::dvec2& corner, const glm::dvec2& end);

    Into::Measure measure_;
    std::vector<std::string>* notes_;
    std::vector<Import::Picture> files_;
    std::map<std::string, std::size_t> places_;     // by texture
    std::set<std::size_t> rounded_;                 // the files with a note of a part that was rounded
    std::set<std::size_t> scaled_;                  // the files whose pixels to a unit are known
    std::int64_t next_ = 1;
};

};  // namespace v3d::editor::scene::exchange::cutout
