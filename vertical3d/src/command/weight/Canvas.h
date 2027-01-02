/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/figure/mesh/Joined.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::weight {

/**
 * What a stroke over a mesh of a figure reaches: the mesh, and every other that welds hold to it,
 * as one surface.
 *
 * The points of the meshes follow each other in the order of the figure's attachments, so they have
 * the same numbers whichever of the meshes is painted. The surface is joined where a weld holds a
 * point, and a brush that follows the surface goes on from one mesh to the other there.
 **/
class Canvas final {
 public:
    /**
     * A place for each point, or nothing for one that no face uses.
     **/
    using Places = std::vector<std::optional<glm::vec3>>;

    /**
     * One of the meshes.
     **/
    struct Piece final {
        std::int64_t attachment = 0;                            /**< its id **/
        std::size_t first = 0;                                  /**< the number of its first point **/
        boost::shared_ptr<const v3d::brep::BRep> geometry;
        glm::mat3 to{ 1.0F };                                   /**< takes its points to those of the mesh that is painted **/

        /**
         * By vertex, the id of the mesh whose weights a weld gives it, or 0 for none. It is empty
         * when no weld holds any.
         **/
        std::vector<std::int64_t> holders{};
    };

    /**
     * @param painted the id of the mesh that is painted
     * @param shown the ids of the meshes that can be seen. One that is not among them is no part of
     *        the canvas, unless it is the one that is painted
     **/
    Canvas(const scene::item::flat::Setup& setup, std::int64_t painted, const std::set<std::int64_t>& shown);

    const std::vector<Piece>& pieces() const noexcept;

    /**
     * @return the mesh that is painted
     **/
    const Piece& painted() const;

    /**
     * @return how many points the meshes have
     **/
    std::size_t size() const noexcept;

    /**
     * @return whether a stroke reaches a point that no weld holds
     * @param shares each point's share of the stroke
     **/
    bool free(const std::vector<float>& shares) const;

    /**
     * @return the surface as it is modelled, in the space of the mesh that is painted
     **/
    boost::shared_ptr<const v3d::brep::BRep> modelled() const;

    /**
     * @param places where each point is shown
     * @return the surface there
     **/
    boost::shared_ptr<const v3d::brep::BRep> at(const Places& places) const;

 private:
    using Triangle = std::array<v3d::brep::Index, 3>;

    /**
     * Make one surface of the pieces, joined where the welds of the meshes hold a point.
     **/
    void cover(const std::vector<figure::mesh::Joined>& meshes);

    /**
     * Join the surface of a mesh to another's at the points a weld holds.
     *
     * @param starts the place of each piece's first triangle
     * @param taker the place of the mesh whose points are held, among the pieces
     * @param source that of the mesh that weighs them
     **/
    void join(const std::vector<std::size_t>& starts, std::size_t taker, std::size_t source, const std::vector<v3d::brep::Index>& held);

    std::vector<Piece> pieces_;
    std::size_t painted_ = 0;
    std::size_t size_ = 0;
    std::vector<glm::vec3> points_;         // as modelled, in the space of the mesh that is painted
    std::vector<Triangle> triangles_;       // of them all, and none for a mesh alone
};

};  // namespace v3d::editor::command::weight
