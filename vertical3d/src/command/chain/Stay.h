/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <vector>

#include "Walk.h"

#include <boost/shared_ptr.hpp>

/**
 * The changes to the chains joints make, 2D or not.
 **/
namespace v3d::editor::command::chain {

/**
 * Joints that take another rest, while what follows them stays as it is.
 *
 * A joint keeps its own numbers and its keys, which are then measured from the new rest. Each skin
 * is bound again to the joints that move, and to those beneath them that move along, so that it
 * goes on giving the points it gives. A skin that was posed stays so. What a figure's slots hold on
 * a 2D joint, or bind to it, stays where it is in the same way. The welds of its meshes are then
 * applied, so a seam stays closed.
 *
 * Everything is worked out when the change is made, from the scene at the current frame. redo() and
 * undo() only apply it.
 **/
class Stay final : public Command {
 public:
    /**
     * A joint whose followers go to another joint of its kind.
     **/
    struct Hand final {
        boost::shared_ptr<scene::item::Item> from;
        boost::shared_ptr<scene::item::Item> to;
    };

    using Move = Walk::Move;
    using Made = std::expected<boost::shared_ptr<Stay>, v3d::type::Failure>;

    /**
     * @param moves one for each joint at most
     * @param name what the change is called, which begins a refusal
     * @return the change, which redo() makes, or why there is none: an item above a joint, or the
     *         joint itself, is scaled to nothing
     **/
    [[nodiscard]] static Made displace(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Move>& moves, const std::string& name);

    /**
     * The change that gives a joint's followers to another joint, and moves nothing.
     **/
    [[nodiscard]] static Made hand(const boost::shared_ptr<scene::Scene>& scene, const Hand& hand, const std::string& name);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const noexcept;

    /**
     * @return whether everything a figure shows stays where it is. Otherwise a part of an image
     *         would need a shear, which it cannot hold
     **/
    bool exact() const noexcept;

 private:
    Stay(const boost::shared_ptr<scene::Scene>& scene, const std::string& name);

    /**
     * Work out what the skins and the figures become.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> follow(const std::vector<Walk::Moved>& moved);

    /**
     * Bind the skins of the scene's meshes again.
     * @param joints each joint that skins may follow, by its document id
     **/
    void followSkins(const std::map<std::int64_t, Walk::Moved>& joints);

    /**
     * Carry what figures hold on their joints, or bind to them.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> followFigures(const std::vector<Walk::Moved>& joints);

    static void give(scene::item::Item* item, const Stand& stand, const Walk::Shape& shape);

    boost::shared_ptr<scene::Scene> scene_;
    std::string name_;
    std::vector<Walk::Entry> entries_;
    std::vector<skin::Held> meshes_;
    std::vector<figure::Held> figures_;
    bool exact_ = true;
};

};  // namespace v3d::editor::command::chain
