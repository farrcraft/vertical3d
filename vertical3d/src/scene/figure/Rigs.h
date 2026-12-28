/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <map>

#include "Source.h"
#include "Translation.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::figure {

/**
 * Keeps the rig of each figure of a scene, and makes one again only when its Source has changed.
 *
 * Posing or keying a joint, playing the animation, moving the figure and wearing another of its
 * skins keep a rig. A change to a
 * joint's rest, its name or its place in the hierarchy makes a new one. A change to a slot, an
 * attachment, a skin or an image it shows does too. A reader can therefore keep what it makes from
 * a rig for as long as it is given the same pointer.
 **/
class Rigs final {
 public:
    /**
     * A figure's rig, or why Translation::of() can make none.
     **/
    using Made = std::expected<boost::shared_ptr<const Translation>, v3d::type::Failure>;

    /**
     * The rig of a figure as the scene is now.
     *
     * @param scene the scene the figure is in, which is the same one at each call
     **/
    Made of(const Scene& scene, const item::flat::Figure& figure);

    /**
     * @return how many times a rig was made
     **/
    std::size_t made() const noexcept;

 private:
    /**
     * What was last made for one figure.
     **/
    struct Kept final {
        Scene::Revision revision;   /**< the scene's when the source was last found to be the same **/
        Source source;
        Made translation;
    };

    std::map<unsigned int, Kept> kept_;     /**< by the figure's id() **/
    std::size_t made_ = 0;
};

};  // namespace v3d::editor::scene::figure
