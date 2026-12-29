/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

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
     **/
    void draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh);

 private:
    /**
     * What the rows were last drawn for, and the groups that had one. A group whose weight is
     * dragged to 0 keeps its row until the selection or the mesh's groups change.
     **/
    struct Listed final {
        unsigned int mesh = 0;
        std::vector<v3d::brep::Index> points;
        std::vector<std::string> groups;
        std::set<v3d::brep::Index> rows;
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
     * Draw the number of one group.
     * @param mean the mean of the points' weights in it
     **/
    void number(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh, v3d::brep::Index group, float mean);

    Parts parts_;
    Listed listed_;
    std::optional<Dragged> dragged_;
};

};  // namespace v3d::editor::control::rig
