/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Look.h"
#include "Paint.h"
#include "Shown.h"
#include "Surface.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::figure {

/**
 * The surfaces of a scene's figures, for the renders and the exports. They all start from here, so
 * they show the same meshes and materials.
 *
 * A surface that comes out as it was is the same pointer again, and so is a look. A reader can keep
 * what it made from either for as long as it is given the same pointer.
 **/
class Surfaces final {
 public:
    /**
     * Finds the file of an image as a render reads it, or nothing for one that cannot be read.
     *
     * @param texture the image as the rig names it
     **/
    using Locate = std::function<std::optional<Paint::Picture>(const std::string& texture)>;

    using Made = std::vector<boost::shared_ptr<const Surface>>;

    explicit Surfaces(const Locate& locate);

    /**
     * The surfaces of every figure that is shown, each figure's from the back to the front. A
     * part that a clip leaves nothing of has none. What an earlier call made and this one does not
     * is let go, so each call is given all the figures.
     **/
    const Made& of(const std::vector<Shown>& figures);

    /**
     * @return how many looks were made
     **/
    std::size_t looks() const noexcept;

 private:
    /**
     * Give a surface the points, UVs and triangles of a part, cut to the clip that is open.
     *
     * @param clip the clip that is open, or one that holds no polygon
     **/
    static void shape(const v3d::animation::rig::Part& part, const glm::mat4& world, const v3d::animation::rig::PolygonClip& clip, Surface* surface);

    /**
     * The look of a paint, which is made when no surface has it yet.
     **/
    boost::shared_ptr<const Look> look(const Paint& paint);

    Locate locate_;
    Made surfaces_;
    std::map<std::string, boost::shared_ptr<const Look>> looks_;    /**< by the paint's name **/
    std::size_t made_ = 0;
};

};  // namespace v3d::editor::scene::figure
