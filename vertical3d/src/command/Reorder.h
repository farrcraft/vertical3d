/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>

namespace v3d::editor::command {

/**
 * Items given another rotation order.
 *
 * An item's angles are its rotation read in its order, and its rotation keys hold angles. A
 * change of order keeps one of two things. Keeping the angles leaves every key as it is and
 * turns the item through its own angles, read closest to zero, in the new order, so the item
 * turns. Keeping the pose leaves the item's rotation as it is. It keys each frame any of its
 * rotation curves has a key on with the angles of the same rotation in the new order, on all
 * three curves. Each frame's angles are read closest to the last frame's, so the curves do not
 * jump a whole turn between keys. A key keeps its interpolation and slopes, and an angle that
 * had no curve takes one. The motion between keys is not kept, since angles in another order
 * turn along another path.
 *
 * An item given that already turns in the order is left alone. Everything is worked out when
 * the command is made, and redo() and undo() only put each end back.
 **/
class Reorder final : public Command {
 public:
    /**
     * What a change of order keeps.
     **/
    enum class Keep : std::uint8_t { Angles, Pose };

    Reorder(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, scene::item::Item::Order order, Keep keep);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the command changes nothing, since every item given turns in the order
     **/
    bool empty() const noexcept;

    /**
     * @return how many items take the order
     **/
    std::size_t size() const noexcept;

 private:
    /**
     * One rotation curve of an item, before and after. An empty curve is no curve.
     **/
    struct Curve final {
        std::string path;
        v3d::animation::Curve before;
        v3d::animation::Curve after;
    };

    /**
     * One item, its order and rotation before and after, and its rotation curves.
     **/
    struct Entry final {
        boost::shared_ptr<scene::item::Item> item;
        scene::item::Item::Order before;
        glm::quat from;
        glm::quat to;
        std::vector<Curve> curves;
    };

    /**
     * The rotation curves an item has after its keys are given the angles of its pose in another
     * order, or none when it has no rotation keys.
     **/
    static std::vector<Curve> rekeyed(const scene::Scene& scene, const scene::item::Item& item, scene::item::Item::Order order);

    boost::shared_ptr<scene::Scene> scene_;
    scene::item::Item::Order order_;
    std::vector<Entry> entries_;
};

};  // namespace v3d::editor::command
