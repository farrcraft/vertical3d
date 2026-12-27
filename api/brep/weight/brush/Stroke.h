/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <vector>

#include "Brush.h"
#include "Eye.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush {

namespace internal {
class Dabs;
};  // namespace internal

/**
 * A brush drawn over a mesh, and how much of it has reached each point.
 *
 * The stroke is one or more lines of places in space. The brush is set down on the mesh's surface
 * at each place, and at steps of a small part of its radius between them. Each time its middle is
 * the nearest place on the surface, which is no farther than the radius or the brush reaches
 * nothing. A point's share is the greatest any of these gave it. A point the stroke crosses twice
 * therefore counts once, and neither the speed of a drag nor the number of its places changes the
 * result.
 *
 * Unless the brush goes through, it follows the surface: it reaches a point only across triangles
 * that touch within its radius. A finger beside the one that is painted is then not reached. With
 * an eye it crosses only the triangles that face it. A brush that goes through reaches every point
 * within its radius, and with an eye its middle is still on a triangle that faces it.
 **/
class Stroke final {
 public:
    /**
     * How many times the brush is set down in the length of its radius.
     **/
    static constexpr float STEPS = 8.0F;

    /**
     * How many times the brush can be set down between two places.
     **/
    static constexpr int MOST_STEPS = 100000;

    /**
     * Begin a stroke.
     *
     * @param shown the mesh as it is shown, such as after a skin bends it
     * @param world takes a point of the mesh to the space the stroke is drawn in
     * @param brush the brush, whose radius is in that space
     * @param eye where the stroke is seen from, or nothing to reach triangles whichever way they
     *        face
     * @return the stroke, or why there is none: a setting of the brush is out of its range, the
     *         mesh has no face, or it or the eye is at no finite place
     **/
    [[nodiscard]] static std::expected<Stroke, v3d::type::Failure> on(const BRep& shown, const glm::mat4& world, const Brush& brush,
        const std::optional<Eye>& eye);

    ~Stroke();
    Stroke(const Stroke&) = delete;
    Stroke& operator=(const Stroke&) = delete;
    Stroke(Stroke&& other) noexcept;
    Stroke& operator=(Stroke&& other) noexcept;

    /**
     * Draw the stroke on to a place, in a straight line from the last one.
     *
     * @return nothing, or why it was not drawn: the place is not finite, or is too many steps away
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> to(const glm::vec3& place);

    /**
     * Lift the brush off the mesh. The next place begins a new line, and nothing between it and the
     * last one is reached.
     **/
    void lift() noexcept;

    /**
     * @return each vertex's share of the brush so far, 0 for one it has not reached
     **/
    const std::vector<float>& shares() const noexcept;

    /**
     * @return how many vertices the stroke has reached
     **/
    std::size_t reached() const;

 private:
    explicit Stroke(std::unique_ptr<internal::Dabs> dabs);

    std::unique_ptr<internal::Dabs> dabs_;
    std::optional<glm::vec3> last_;
};

};  // namespace v3d::brep::weight::brush
