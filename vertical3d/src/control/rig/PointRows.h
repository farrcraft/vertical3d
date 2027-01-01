/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Target.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Parts.h"

namespace v3d::editor::control::rig {

/**
 * The weights of a mesh's selected points, as numbers.
 **/
class PointRows final {
 public:
    explicit PointRows(const Parts& parts);

    /**
     * Draw how many points the selected parts have, then a number for each group one of them is in
     * and for the group that is chosen. Each number is the mean of the points' weights.
     *
     * A drag gives every point the weight shown. Each point's other groups take the difference, and
     * a point with none that can take it keeps its weight. The other groups are left alone when
     * they are locked, or when the brush leaves the sums as they fall. A locked group's number
     * cannot be changed.
     *
     * The points a weld holds are left out of the numbers, and a line names the mesh that weighs
     * them. With none but those selected, the numbers are theirs and cannot be changed.
     *
     * @param target the mesh, whose weights are its own
     **/
    void draw(v3d::ui::Immediate* ui, const command::weight::Target& target);

 private:
    /**
     * What the rows were last drawn for, and the groups that had one. A group whose weight is
     * dragged to 0 keeps its row until the selection or the mesh's groups change.
     **/
    struct Listed final {
        std::string mesh;                       /**< keyOf() the mesh **/
        std::vector<v3d::brep::Index> points;
        std::vector<std::string> groups;
        std::set<v3d::brep::Index> rows{};
    };

    /**
     * Which of the points a drag changes, as it was found at a revision of the item.
     **/
    struct Free final {
        std::uint64_t revision = 0;
        std::vector<v3d::brep::Index> points;   /**< those no weld holds, or every one when it holds them all **/
        std::string held;                       /**< what to say of those a weld holds, or nothing **/
        bool any = true;                        /**< whether there is one no weld holds **/
    };

    /**
     * The number under a drag. The points' mean can differ from it, since a point may keep the
     * weight it has, so the drag goes on from here and not from the mean.
     **/
    struct Dragged final {
        v3d::brep::Index group = 0;
        float value = 0.0F;
        std::uint64_t revision = 0;     /**< the mesh's after the last step, which any other change moves **/
    };

    /**
     * Find which points a weld holds, when the points or the item have changed since.
     **/
    void release(const command::weight::Target& target, std::vector<v3d::brep::Index> points, const std::vector<std::string>& groups);

    /**
     * Draw the number of one group.
     * @param mean the mean of the points' weights in it
     **/
    void number(v3d::ui::Immediate* ui, const command::weight::Target& target, v3d::brep::Index group, float mean);

    Parts parts_;
    Listed listed_;
    Free free_;
    std::optional<Dragged> dragged_;
};

};  // namespace v3d::editor::control::rig
