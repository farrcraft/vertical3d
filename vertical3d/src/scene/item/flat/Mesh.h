/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * A flat mesh that shows an image and can bend with several joints of its figure.
 *
 * Its geometry is a brep::BRep, as an item's mesh is. Every point has z = 0, and is in the space of
 * the joint its slot stands on. The UV attribute says where on the image each corner is, from 0 to
 * 1 with v running up.
 *
 * A mesh with no binds moves with its slot's joint alone. In one with binds, a point follows the
 * joints its weight groups are bound to, by its weights in them. A point in no group that is bound
 * follows the slot's joint.
 **/
struct Mesh final {
    /**
     * How many points a mesh can have, since the engine numbers them in 16 bits. A point whose
     * corners have different UVs counts once for each.
     **/
    static constexpr std::size_t MOST = 65536;

    /**
     * The joint that a weight group follows, and where it stood when the mesh was bound.
     **/
    struct Bind final {
        std::string group;              /**< the group's name in the geometry **/
        std::int64_t joint = 0;         /**< the joint's document id **/
        glm::mat3 matrix{ 1.0F };       /**< from the space of the points to the joint's own **/

        bool operator==(const Bind& other) const = default;
    };

    boost::shared_ptr<v3d::brep::BRep> geometry;
    std::vector<Bind> binds{};              /**< one for each joint at most, and for each group **/
    glm::vec4 colour{ 1.0F };               /**< multiplied by the slot's, in straight RGBA **/
    std::vector<std::int64_t> images{};     /**< the id of each image::Part of the sequence, which is often one **/
    std::size_t shown = 0;                  /**< the index into images of the one shown at rest **/

    /**
     * Two meshes are equal when they have one geometry between them, not copies of one.
     **/
    bool operator==(const Mesh& other) const = default;

    /**
     * Whether the geometry is one a figure can show, the binds agree with it, every number is
     * finite and there is an image to show.
     *
     * @return nothing, or a failure that says what is wrong, to follow the mesh's name
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check() const;
};

};  // namespace v3d::editor::scene::item::flat
