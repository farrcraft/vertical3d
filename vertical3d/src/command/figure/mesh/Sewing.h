/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Seam.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <cstddef>
#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>

namespace v3d::editor::command::figure::mesh {

/**
 * A mesh that takes weights from the sources of its welds, one weld after another.
 **/
class Sewing final {
 public:
    /**
     * @param mesh the mesh, which is copied and left as it is
     **/
    explicit Sewing(const scene::item::flat::Mesh& mesh);

    /**
     * Take what one weld gives to the points that none has held yet.
     *
     * @return what the weld holds, or why no weight could be taken
     **/
    std::expected<Seam, v3d::type::Failure> take(const scene::item::flat::Mesh::Weld& weld, const scene::item::flat::Mesh& source);

    /**
     * The mesh as the welds leave it, with the geometry it had when no weight changed.
     **/
    scene::item::flat::Mesh finished() const;

 private:
    /**
     * The weight group of the joint a source is bound to. A joint that the mesh is not bound to is
     * bound, with a new group.
     *
     * @param to what takes the points of the mesh to the source's
     **/
    std::expected<v3d::brep::Index, v3d::type::Failure> groupOf(const scene::item::flat::Mesh::Bind& bind, const glm::mat3& to);

    /**
     * The groups that follow no joint, which a weld does not change.
     **/
    std::vector<v3d::brep::Index> unbound() const;

    /**
     * Take out the joints bound since there were so many, and their groups, where no point has a
     * weight on them.
     **/
    std::expected<void, v3d::type::Failure> unbindUnused(std::size_t bound);

    scene::item::flat::Mesh mesh_;
    boost::shared_ptr<v3d::brep::BRep> geometry_;
    std::vector<v3d::brep::Index> free_;    // the points that no weld has held yet
};

};  // namespace v3d::editor::command::figure::mesh
