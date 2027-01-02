/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Solver.h>
#include <api/animation/Skeleton.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <map>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 * The joints of an engine's skeleton that stand for a scene's items, each after the one above it.
 * An item the scene does not have is a joint that nothing is above. None is placed, since they only
 * say which item is beneath which.
 **/
class Joints final {
 public:
    explicit Joints(const Scene& scene);

    /**
     * The joint of an item, which is made with those above it when there is none yet.
     * @param id the item's document id, which the scene may not have
     * @return its number, which has a meaning only while there are no more than the engine can
     *         number
     **/
    std::uint16_t of(std::int64_t id);

    /**
     * @return the document ids of the items the joints stand for, in the joints' order
     **/
    const std::vector<std::int64_t>& ids() const noexcept;

    /**
     * @return the joints made so far, with constraints over them
     **/
    v3d::animation::Skeleton constrained(const std::vector<boost::shared_ptr<const v3d::animation::constraint::Solver>>& constraints) const;

 private:
    /**
     * @param id the document id of an item
     * @param above the number of the joint above it, or -1
     * @return the number of the item's joint
     **/
    std::int32_t place(std::int64_t id, std::int32_t above);

    const Scene& scene_;
    std::map<std::int64_t, boost::shared_ptr<item::Item>> items_;
    std::map<std::int64_t, std::int32_t> numbers_;
    std::vector<std::int64_t> ids_;
    v3d::animation::Skeleton skeleton_;
};

};  // namespace v3d::editor::scene::constraint
