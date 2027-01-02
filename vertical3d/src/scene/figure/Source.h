/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

/**
 * A cut-out figure in the form the engine plays.
 **/
namespace v3d::editor::scene::figure {

/**
 * Everything of a figure that its rig is made from. Two equal ones make the same rig.
 *
 * It leaves out what a rig does not hold: how the joints are posed and keyed, which skin the figure
 * wears, where it is and whether it is shown.
 **/
struct Source final {
    /**
     * A joint in its setup pose, which is its rest.
     **/
    struct Joint final {
        std::int64_t id = 0;        /**< its document id **/
        std::int64_t parent = 0;    /**< that of the joint above it, or 0 for a joint with none **/
        std::string name;           /**< its name in the rig **/
        item::flat::Placement rest{};
        item::flat::Inherit inherit = item::flat::Inherit::Normal;
        float length = 0.0F;

        bool operator==(const Joint& other) const = default;
    };

    /**
     * A part of an image file that an attachment shows.
     **/
    struct Image final {
        std::int64_t part = 0;      /**< the id of the image::Part **/
        std::string path;           /**< the image::File's, or the PNG of a layer **/
        glm::vec2 min{ 0.0F };      /**< the part's top left corner on that image, from 0 to 1 with y running down **/
        glm::vec2 max{ 1.0F };      /**< its bottom right corner **/

        /**
         * Find a part of an image file on the image that shows it. A layer has an image of its own,
         * all of it the layer's.
         * @param part the part's id. One the file does not hold is the whole image
         **/
        static Image of(const image::File& file, std::int64_t part);

        bool operator==(const Image& other) const = default;
    };

    std::string name;               /**< the figure item's **/
    bool lit = false;               /**< whether the scene's lights light it **/
    std::vector<Joint> joints{};    /**< each after its parent **/
    item::flat::Setup setup{};      /**< the figure's, but for the skin it wears **/
    std::vector<std::uint64_t> shapes{};    /**< how many times each geometry of its own has changed, in the attachments' order **/
    std::vector<Image> images{};    /**< each part an attachment shows, once, in the order they are first shown **/

    /**
     * Read a figure of a scene. An image the scene does not hold is left out, and a figure it does
     * not hold has no joints.
     **/
    static Source of(const Scene& scene, const item::flat::Figure& figure);

    bool operator==(const Source& other) const = default;
};

};  // namespace v3d::editor::scene::figure
