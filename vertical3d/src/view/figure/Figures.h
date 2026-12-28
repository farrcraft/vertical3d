/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Images.h"
#include "Posed.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

/**
 * The figures of one scene as its views show them, with the images they show. What draws them, what
 * picks them and what turns a view to face one all read them here, so a click finds what is drawn.
 *
 * Each figure shows the skin it wears. One hidden from the views is left out, and so are the parts
 * on a hidden joint.
 **/
class Figures final {
 public:
    /**
     * @param report told of each image that cannot be drawn and each figure that has no rig
     **/
    Figures(const Images::Locate& locate, const Images::Report& report);

    /**
     * Each figure as the scene stands now, in the scene's order. They are worked out again only
     * when the scene has changed.
     *
     * @param scene the same one at each call
     **/
    const std::vector<Posed>& of(const scene::Scene& scene);

    /**
     * The pixels of the images the figures show.
     **/
    Images& images() noexcept;

 private:
    /**
     * Report a figure that has no rig, once for each reason.
     **/
    void refused(const scene::item::flat::Figure& figure, const std::string& reason);

    Images images_;
    Images::Report report_;
    scene::figure::Rigs rigs_;
    std::map<unsigned int, std::string> refused_;       /**< why each figure without a rig has none, by its id() **/
    std::optional<scene::Scene::Revision> revision_;    /**< the scene's when posed_ was made **/
    std::vector<Posed> posed_;
};

};  // namespace v3d::editor::view::figure
