/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <unordered_map>
#include <vector>

#include "Mirror.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::command::chain {

/**
 * Makes the images of the joints of a scene.
 **/
class Images final {
 public:
    Images(const scene::Scene& scene, Across across);

    /**
     * Make the image of a joint and of every joint beneath it.
     * @return the image of the joint, or why there is none
     **/
    std::expected<boost::shared_ptr<scene::item::Item>, v3d::type::Failure> of(const boost::shared_ptr<scene::item::Item>& top);

    /**
     * @return the images so far, a parent before what is beneath it
     **/
    const std::vector<Insert::Entry>& entries() const noexcept;

    /**
     * @return the image of an item, or an empty pointer for one that has none so far
     **/
    boost::shared_ptr<scene::item::Item> imageOf(const scene::item::Item& item) const;

    /**
     * Where an item stands with every joint above it, and itself if it is one, at its rest.
     **/
    scene::evaluation::Placed atRest(const scene::item::Item& item) const;

    /**
     * What takes a place in the world to the other side of the plane a joint is mirrored across.
     **/
    glm::mat4 across(const scene::item::Item& joint) const;

    /**
     * The space the skeleton of a joint is in.
     **/
    glm::mat4 spaceOf(const scene::item::Item& joint) const;

    /**
     * The joint across from the one a chain is beneath, by its name, or what it is beneath.
     **/
    boost::shared_ptr<scene::item::Item> beside(const boost::shared_ptr<scene::item::Item>& parent) const;

    /**
     * The image of the nearest joint above one, which has been made.
     **/
    boost::shared_ptr<scene::item::Item> imageAbove(const scene::item::Item& joint) const;

    /**
     * The image of one joint.
     * @param space the space of its skeleton
     * @param above what the image goes beneath, or an empty pointer
     * @param under where that is, or null
     **/
    std::expected<boost::shared_ptr<scene::item::Item>, v3d::type::Failure> image(const scene::item::Item& joint, const glm::mat4& space,
        const boost::shared_ptr<scene::item::Item>& above, const scene::evaluation::Placed* under) const;

    /**
     * Give an image the rest that puts it at a world matrix.
     **/
    static std::expected<boost::shared_ptr<scene::item::Item>, v3d::type::Failure> put(const boost::shared_ptr<scene::item::Item>& image,
        const glm::mat4& world, const scene::evaluation::Placed* under);

    const scene::Scene& scene_;
    scene::evaluation::Evaluation shown_;
    glm::mat4 plane_{ 1.0F };
    std::vector<Insert::Entry> entries_;
    // the image of each joint so far, by the joint's id
    std::unordered_map<unsigned int, boost::shared_ptr<scene::item::Item>> images_;
    // where each image is with all at rest, by the image's id
    std::unordered_map<unsigned int, scene::evaluation::Placed> placed_;
};

};  // namespace v3d::editor::command::chain
