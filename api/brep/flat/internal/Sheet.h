/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/flat/Cut.h>
#include <api/brep/flat/Recut.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::brep::flat::internal {

/**
 * A flat mesh as what it is cut from: its points, its outlines and its fixed edges, which can be
 * changed and cut again.
 *
 * A point is named by its vertex, and an added one by the numbers after the last vertex. The mesh
 * is only read until rebuild(), and must outlive this.
 **/
class Sheet final {
 public:
    /**
     * @return the mesh as a sheet, or why it cannot be cut again
     **/
    static std::expected<Sheet, v3d::type::Failure> of(const BRep& mesh);

    /**
     * Which way every triangle of a mesh in the plane z = 0 winds.
     *
     * @param flattened whether a triangle with no area is allowed
     * @return 1 from x toward y, -1 the other way, or nothing when two differ or none has an area
     **/
    static std::optional<int> facing(const BRep& mesh, bool flattened);

    /**
     * Whether fixed edges can be marked on a mesh: its FIXED attribute is a Bool on edges, or not
     * there.
     **/
    static std::expected<void, v3d::type::Failure> markable(const BRep& mesh);

    /**
     * @return nothing, or a refusal when the point is not one a face of the mesh uses
     **/
    std::expected<void, v3d::type::Failure> has(Index point) const;

    /**
     * @return the numbered edge that joins two points of the mesh, or nothing
     **/
    std::optional<Index> edgeBetween(Index first, Index second) const;

    /**
     * Add a point inside.
     * @param from the vertices its values are blended from, and their shares
     **/
    Index add(const glm::vec2& place, const std::vector<Attributes::Weight>& from);

    /**
     * Add a point on an edge of the mesh, whose values are blended from the edge's ends.
     **/
    Index addOn(const std::array<Index, 2>& ends, float share);

    void move(Index point, const glm::vec2& to);

    /**
     * Take a point away, with its place in an outline.
     * @return how many fixed edges went with it
     **/
    std::size_t remove(Index point);

    void fix(const std::array<Index, 2>& ends);

    /**
     * Cut the sheet into triangles.
     *
     * @return the cut, whose points are those standing() gives in their order, or why there is none
     **/
    std::expected<Cut, v3d::type::Failure> cut() const;

    /**
     * Whether a place is on an outline, or inside the outlines and not in a hole. It is exact where
     * no two cross.
     **/
    bool covers(const glm::vec2& place) const;

    /**
     * @return the points there are, in order: the vertices that stay and those added
     **/
    std::vector<Index> standing() const;

    /**
     * Replace the parts of the mesh the sheet is of with a cut, and give them their values.
     *
     * @param mesh the mesh the sheet was made from
     * @param made what cut() gave
     **/
    std::expected<Recut, v3d::type::Failure> rebuild(BRep* mesh, const Cut& made) const;

    /**
     * @return a refusal of an edit
     **/
    static std::unexpected<v3d::type::Failure> refuse(std::string_view reason);

 private:
    /**
     * The two points an edge joins, the lower first.
     **/
    using Ends = std::pair<Index, Index>;

    explicit Sheet(const BRep& mesh);

    /**
     * Read the faces: which points they use, a corner at each, and which points each edge joins.
     * @param next receives the point that follows each point of an outline
     **/
    std::expected<void, v3d::type::Failure> readFaces(std::map<Index, Index>* next);

    /**
     * Whether every corner at a point has the same values.
     **/
    std::expected<void, v3d::type::Failure> oneValueEach() const;

    /**
     * Follow the outlines round, and find which are holes.
     **/
    std::expected<void, v3d::type::Failure> readOutlines(std::map<Index, Index> next);

    void readFixed();

    /**
     * Whether a place is inside an outline.
     **/
    bool within(const glm::vec2& place, const std::vector<Index>& outline) const;

    /**
     * Whether each outline is still inside as many others as makes it a hole, or not one.
     **/
    std::expected<void, v3d::type::Failure> nested() const;

    /**
     * Give each new part a value in every attribute of its domain. Each takes the mesh's own
     * attributes, and leaves in them the values of the parts of the mesh that is built.
     *
     * @param built the new mesh, whose vertices are those standing() gives
     **/
    void carryPoints(Attributes* attributes, const std::vector<Index>& standing) const;
    void carryCorners(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const;
    void carryEdges(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const;
    void carryFaces(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const;

    const BRep* mesh_;
    int facing_ = 1;
    std::vector<glm::vec2> points_;
    std::vector<std::uint8_t> there_;                           // 1 for each point there is
    std::vector<Index> corners_;                                // a half edge that ends at each vertex
    std::vector<std::vector<Attributes::Weight>> blends_;       // what each added point is made from
    std::vector<std::vector<Index>> outlines_;
    std::vector<std::uint8_t> holes_;                           // 1 for each outline that is a hole
    std::vector<std::array<Index, 2>> fixed_;
    std::map<Ends, Index> edges_;                               // the numbered edge between two vertices
};

};  // namespace v3d::brep::flat::internal
