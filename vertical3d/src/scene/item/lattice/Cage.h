/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

/**
 * The lattice item, a box of control points that bends the meshes inside it.
 **/
namespace v3d::editor::scene::item::lattice {

/**
 * How the offsets of a cage's points are blended between them. Trilinear blends the eight points
 * round a place, and reaches each point's offset at the point. BSpline blends the four nearest
 * along each axis by a uniform cubic B-spline. It is smooth across the points and does not reach
 * them.
 **/
enum class Interpolation : std::uint8_t { Trilinear, BSpline };

/**
 * Every interpolation, in the order a list offers them.
 **/
constexpr std::array<Interpolation, 2> INTERPOLATIONS = { Interpolation::Trilinear, Interpolation::BSpline };

/**
 * @return an interpolation's name in a document and in a script: "trilinear" or "bspline"
 **/
std::string_view name(Interpolation interpolation) noexcept;

/**
 * @return the interpolation a name gives, or nothing for a name that is not one of them
 **/
std::optional<Interpolation> interpolationNamed(std::string_view text) noexcept;

/**
 * How many points a cage has along x, y and z.
 **/
using Counts = std::array<int, 3>;

/**
 * The control points of a lattice: how many there are along each axis, how far each is from its
 * rest, and how the offsets are blended between them.
 *
 * The points rest on an even grid that fills a box of size 1 round the origin, and the lattice
 * item's placement gives the box its size. They are numbered from 0 along x, then along y, then
 * along z, from the least of each.
 *
 * An offset is what is held and what a curve drives, so a cage whose offsets are all 0 moves
 * nothing at all. Each number of an offset has a path: "point.", the point's number, a dot and the
 * axis, such as "point.13.y".
 *
 * It is a value: an item holds one, and a change is made by giving the item another.
 **/
class Cage final {
 public:
    static constexpr int LEAST = 2;             /**< the fewest points along an axis **/
    static constexpr int MOST = 16;             /**< the most points along an axis **/
    static constexpr Counts INITIAL = { 3, 3, 3 };

    /**
     * One number of one point's offset, along 0 for x, 1 for y or 2 for z.
     **/
    struct Part final {
        std::size_t point = 0;
        int axis = 0;
    };

    /**
     * A cage at rest.
     *
     * @param counts what valid() takes
     **/
    explicit Cage(const Counts& counts = INITIAL, Interpolation interpolation = Interpolation::BSpline);

    bool operator==(const Cage& other) const = default;

    /**
     * @return whether a cage can have these counts, each from LEAST to MOST
     **/
    static bool valid(const Counts& counts) noexcept;

    /**
     * @return whether every offset is finite
     **/
    bool valid() const noexcept;

    const Counts& counts() const noexcept;

    Interpolation interpolation() const noexcept;
    void interpolation(Interpolation interpolation) noexcept;

    /**
     * @return how many points there are
     **/
    std::size_t size() const noexcept;

    /**
     * How far a point is from its rest, in the lattice's own space.
     **/
    const glm::vec3& offset(std::size_t point) const;
    void offset(std::size_t point, const glm::vec3& offset);

    /**
     * @return where a point rests, in the lattice's own space
     **/
    glm::vec3 rest(std::size_t point) const;

    /**
     * @return where a point is, in the lattice's own space
     **/
    glm::vec3 position(std::size_t point) const;

    /**
     * @return the number of the point at a place in the grid, counted from 0 along each axis
     **/
    std::size_t at(const Counts& place) const noexcept;

    /**
     * @return whether every point is at its rest
     **/
    bool resting() const noexcept;

    /**
     * How far the cage moves a place. It is the sum of the offsets of the points near it, each
     * times the product of its three weights.
     *
     * @param place in the lattice's own space. One outside the box is moved as the nearest place in
     *        the box is
     **/
    glm::dvec3 displacement(const glm::dvec3& place) const;

    /**
     * A cage with other counts, each of whose points is moved as this one moves the place it rests
     * at.
     *
     * With trilinear blending, a grid that has every point of this one bends the same. A B-spline
     * comes out a little flatter.
     *
     * @param counts what valid() takes
     **/
    Cage resized(const Counts& counts) const;

    /**
     * The path of one number of a point's offset.
     **/
    static std::string path(const Part& part);

    /**
     * @return what a path names, or nothing for one that is not a point's. The cage may not have
     *         the point
     **/
    static std::optional<Part> partAt(std::string_view path) noexcept;

 private:
    Counts counts_;
    Interpolation interpolation_;
    std::vector<glm::vec3> offsets_;
};

};  // namespace v3d::editor::scene::item::lattice
