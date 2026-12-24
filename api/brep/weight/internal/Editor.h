/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <vector>

namespace v3d::brep::weight::internal {

/**
 * One change to the weights of some points of a mesh. It checks what the change is given, holds
 * which groups are locked, and writes the new lists.
 **/
class Editor final {
 public:
    /**
     * @param mesh the mesh to change, which outlives the editor
     * @param points the vertices to change, which outlive the editor
     * @param locked the groups whose weights stay
     * @return the editor, or why the change is refused: the mesh does not hold a point or a group,
     *         or its WEIGHTS attribute does not hold weights
     **/
    static std::expected<Editor, v3d::type::Failure> of(BRep* mesh, const std::vector<Index>& points, const std::vector<Index>& locked);

    /**
     * Whether one group may change, or why it may not: the mesh has no such group, or it is locked.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> changeable(Index group) const;

    /**
     * @return whether a group's weights stay as they are
     **/
    bool isLocked(Index group) const;

    /**
     * @return a point's groups and weights as they stand
     **/
    const Influences& held(Index point) const;

    /**
     * @return the points to change, in the order they were given
     **/
    const std::vector<Index>& points() const noexcept;

    /**
     * A point's list with the weights of the groups that change taken from another.
     *
     * @param held the point's list, which the locked groups' weights come from
     * @param made the list the other groups' weights come from
     * @param only the one group that changes, or nothing for every group that is not locked
     **/
    Influences merged(const Influences& held, const Influences& made, const std::optional<Index>& only) const;

    /**
     * Give each point a list of its own, and count one change to the mesh when any list differs.
     *
     * @param made a list for each entry of points(). Where a point is given twice, its last is kept
     * @return whether a list changed
     **/
    Assigned write(const std::vector<Influences>& made);

 private:
    Editor(BRep* mesh, const std::vector<Index>* points, const std::vector<bool>& locked);

    BRep* mesh_;
    const std::vector<Index>* points_;
    std::vector<bool> locked_;
    Influences none_;
};

};  // namespace v3d::brep::weight::internal
