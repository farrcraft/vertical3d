/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <vector>

namespace v3d::editor::scene::constraint {

/**
 * Whether a scene's constraints are in an order that solves each after those it depends on, and an
 * order that does.
 *
 * A constraint reads what another writes when that one poses its target, its pole, or an item above
 * one of these or above an item it poses. Two constraints that pose one item have no order between
 * them, unless one follows another item the other poses. One that is off counts, since it can be
 * turned on, and so does an idle one.
 *
 * It is worked out from the scene as it is when this is made.
 **/
class Order final {
 public:
    /**
     * A constraint that reads what one after it in the list writes, so it follows an item that has
     * not been posed yet. Each is named by its document id.
     **/
    struct Late final {
        std::int64_t reader = 0;    /**< the constraint that is too early **/
        std::int64_t writer = 0;    /**< the constraint after it **/
        std::int64_t item = 0;      /**< the item the writer poses **/

        bool operator==(const Late& other) const = default;
    };

    explicit Order(const Scene& scene);

    /**
     * @return the ids of the constraints, each after those it reads. Constraints with no order
     *         between them stay as they are listed
     **/
    const std::vector<std::int64_t>& suggested() const noexcept;

    /**
     * @return what the list has in the wrong order, by reader and then by writer
     **/
    const std::vector<Late>& late() const noexcept;

 private:
    std::vector<std::int64_t> suggested_;
    std::vector<Late> late_;
};

};  // namespace v3d::editor::scene::constraint
