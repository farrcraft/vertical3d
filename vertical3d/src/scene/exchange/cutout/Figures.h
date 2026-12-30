/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/figure/Figure.h>
#include <api/interchange/Scene.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/Into.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Pictures.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Makes the figures of an import from the cut-out rigs of an interchange scene.
 *
 * An importer makes the items, one for each node in the scene's order. It asks what a node is to a
 * rig, says which item each node became, and calls finish() once all are made.
 **/
class Figures final {
 public:
    /**
     * @param scene the file's scene, which outlives this
     * @param notes gains a line for all of a rig that is left out or changed. It outlives this
     **/
    Figures(const v3d::interchange::Scene& scene, const Into& into, std::vector<std::string>* notes);

    /**
     * The order in which the nodes become items: the file's, but for the joints of a rig, which
     * come in the rig's own order. Siblings then stand in the scene as the rig lists them. A
     * node comes after its parent.
     * @return every node once. Where rigs wait on each other's joints it is the file's order
     **/
    std::vector<std::size_t> order() const;

    /**
     * The item a node becomes for a rig, with its name and its rest: a 2D joint, or the figure when
     * the node stands above a rig's first joints.
     * @return the item, or null for a node that is neither
     **/
    boost::shared_ptr<item::Item> item(std::size_t node);

    /**
     * @return whether a node is a joint of a rig
     **/
    bool joint(std::size_t node) const;

    /**
     * What a joint's item goes beneath: the item of the joint above it, or else the figure's.
     * @return the place of that item, or nothing for a figure that has no item yet
     **/
    std::optional<std::size_t> above(std::size_t node) const;

    /**
     * The item of the figure a node is part of, for one that has none yet.
     **/
    boost::shared_ptr<item::Item> figure(std::size_t node) const;

    /**
     * Say which item a figure or a joint became.
     **/
    void became(const item::Item& item, std::size_t node, std::size_t place);

    /**
     * Give an import the setup of each figure, the images they show and the curves of their joints.
     **/
    void finish(Import* import);

 private:
    /**
     * A rig that is made into a figure.
     **/
    struct Made final {
        const v3d::interchange::figure::Figure* source = nullptr;
        std::string where;                          /**< begins a note, such as "the figure dog" **/
        std::vector<std::string> names{};           /**< each joint's, no two alike **/
        std::vector<item::flat::Placement> rests{}; /**< each joint's **/
        std::optional<std::size_t> item{};          /**< the figure's place in the import's items **/
        std::vector<std::size_t> joints{};          /**< each joint's **/
    };

    /**
     * What a node is to the rigs.
     **/
    struct Part final {
        enum class Is : std::uint8_t {
            Neither,
            Figure,
            Joint
        };

        Is is = Is::Neither;
        std::size_t figure = 0;
        std::size_t joint = 0;      /**< which of the figure's, for one of its joints **/
    };

    /**
     * Why a rig cannot be a figure, or an empty string when it can.
     **/
    std::string refusal(const v3d::interchange::figure::Figure& figure) const;

    /**
     * Take the nodes of a rig's joints.
     **/
    void take(const v3d::interchange::figure::Figure& figure);

    /**
     * Take the node above a rig's first joints for its figure, unless it is part of another or the
     * joints are beneath different ones.
     **/
    void stand(std::size_t figure);

    /**
     * Note what a rig holds that no figure does.
     **/
    void noteLeftOut(const Made& made);

    item::flat::Setup setupOf(const Made& made);
    void addCurves(const Made& made, Import* import);

    const v3d::interchange::Scene& scene_;
    float rate_;
    std::string clip_;
    std::vector<std::string>* notes_;
    Pictures pictures_;
    std::vector<Made> figures_;
    std::vector<Part> parts_;    // by node
};

};  // namespace v3d::editor::scene::exchange::cutout
