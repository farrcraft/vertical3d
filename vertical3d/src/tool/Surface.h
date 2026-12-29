/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/geometry/Ray.h>

#include <array>
#include <optional>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 * A mesh's triangles where a view shows them, kept so that a tool can cast many rays at them.
 **/
class Surface final {
 public:
    /**
     * A place on the surface, and the unit normal of its triangle, which points outward.
     **/
    struct Place final {
        glm::vec3 point{ 0.0F };
        glm::vec3 normal{ 0.0F };
    };

    /**
     * @param shown the mesh as it is shown, such as after its deformers
     * @param world takes a point of the mesh to the scene
     **/
    Surface(const v3d::brep::BRep& shown, const glm::mat4& world);

    /**
     * @param ray a ray in the scene
     * @param facing whether to pass through the triangles whose backs the ray meets
     * @return the nearest place the ray meets, or nothing when it meets none
     **/
    std::optional<Place> under(const v3d::type::geometry::Ray& ray, bool facing) const;

    /**
     * The middle of what a ray passes through first: half way from where it enters the surface to
     * where it next leaves.
     *
     * @return the place, which is on the surface when the ray does not leave it, or nothing when it
     *         meets none
     **/
    std::optional<glm::vec3> middle(const v3d::type::geometry::Ray& ray) const;

    /**
     * @return the longest side of the box the surface fills, along the scene's axes
     **/
    float size() const noexcept;

 private:
    /**
     * Three corners, counter-clockwise seen from outside.
     **/
    using Triangle = std::array<glm::vec3, 3>;

    /**
     * A triangle's normal, whose length is twice its area.
     **/
    static glm::vec3 normal(const Triangle& triangle);

    std::vector<Triangle> triangles_;
    float size_ = 0.0F;
};

};  // namespace v3d::editor::tool
