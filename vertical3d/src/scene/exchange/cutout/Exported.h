/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/interchange/figure/Figure.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * The figures of a scene as cut-out rigs of a file, for a format that holds them.
 *
 * Each is the rig its Translation makes, with one clip of its joints' keys. It is made before the
 * scene's nodes are, since a joint of a figure is a node without keys of its own.
 **/
class Exported final {
 public:
    /** What the clip of each figure is called. **/
    static constexpr const char* CLIP = "animation";

    /**
     * Translate every figure of a scene. One that cannot be a rig is left out, and so is one with
     * no joint, each with a note.
     *
     * @param locate gives the whole path of an image file, from the path the scene names it by
     * @param notes gains what a rig cannot hold of its figure
     **/
    Exported(const Scene& scene, const Locate& locate, std::vector<std::string>* notes);

    /**
     * @return whether an item is a joint of one of the rigs
     **/
    bool joint(const item::Item& item) const;

    /**
     * The figures with the node of each of their joints.
     *
     * @param nodes the node of each item, by its document id
     **/
    std::vector<v3d::interchange::figure::Figure> figures(const std::unordered_map<std::int64_t, std::size_t>& nodes) const;

 private:
    struct Made final {
        figure::Translation translation;
        v3d::animation::rig::Clip clip;     /**< with no channel when no joint is keyed or posed **/
    };

    /**
     * The channels of one joint of a rig: of each part that a curve drives, or that is posed away
     * from the joint's rest.
     *
     * @param place the joint's place in the rig
     **/
    void addKeys(const item::flat::Joint& joint, std::size_t place, v3d::animation::rig::Clip* clip) const;

    const Scene& scene_;
    std::vector<Made> made_;
    std::unordered_set<std::int64_t> joints_;
};

};  // namespace v3d::editor::scene::exchange::cutout
