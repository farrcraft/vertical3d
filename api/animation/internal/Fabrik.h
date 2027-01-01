/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

/**
 * A chain of any number of joints that bends to put its tip at a distance, by FABRIK. The places of
 * the joints are moved along the chain from the tip and back from the start, keeping each length.
 * This is repeated until the tip is where it goes.
 *
 * The chain starts at the origin. It is first turned so that its tip stands on the line to the
 * target, and bends on that line. Where it bends therefore does not depend on which way it turned.
 **/
class Fabrik final {
 public:
    /**
     * One joint's length and the way it points.
     **/
    struct Segment final {
        double length;
        glm::dvec3 direction;  /**< of unit length **/
    };

    /**
     * How far the tip may stand from its place once the chain is solved, as a fraction of the
     * chain's full reach.
     **/
    static constexpr double TOLERANCE = 1e-6;

    /**
     * @param segments from the chain's start to its tip, at least one and each with a length
     **/
    explicit Fabrik(const std::vector<Segment>& segments);

    const std::vector<Segment>& segments() const noexcept;

    /**
     * @return the length of the straight chain
     **/
    double reach() const noexcept;

    /**
     * @return the direction from the start to the tip, or the first segment's when the tip stands
     *         on the start
     **/
    glm::dvec3 along() const;

    /**
     * @return the side of the line from the start to the tip that most of the chain stands on, or
     *         nothing for a straight chain and for one that stands as much on either side
     **/
    std::optional<glm::dvec3> side() const;

    /**
     * Turn the whole chain about its start.
     *
     * @param by of unit length
     **/
    void turn(const glm::dquat& by);

    /**
     * How far from its start a chain puts its tip, as Chain::softened() gives it. Without softness
     * it is the distance to the last bit, which a nearly straight chain needs.
     **/
    static double softened(double distance, double reach, float softness);

    /**
     * Bend the chain to put its tip at a distance. One that cannot reach it is straight when it is
     * too far, and folded back on itself when it is too near.
     *
     * @param onto the direction the tip stands in already and is put in, of unit length
     * @param distance from the start to where the tip goes
     * @param side the side a straight chain bends to, square to onto and of unit length
     **/
    void solve(const glm::dvec3& onto, double distance, const glm::dvec3& side);

 private:
    glm::dvec3 tip() const;

    /**
     * How far the chain stands from a line through its start, as a fraction of its reach.
     **/
    double spread(const glm::dvec3& line) const;

    /**
     * Give a chain that is almost a line the arc of the distance. Passes alone never bend a line.
     **/
    void arch(const glm::dvec3& onto, double distance, const glm::dvec3& side);

    /**
     * Move the joints' places once from the tip to the start, and once back.
     **/
    void pass(const glm::dvec3& goal);

    /**
     * Close what the passes left between the tip and its distance, which they do slowly near the
     * full reach and near the nearest the chain folds to.
     **/
    void fit(const glm::dvec3& onto, double distance);

    /**
     * Bend every segment by one share, chosen so that the tip is at a distance.
     *
     * @param bent gives a segment's direction at a share, by its place in the chain
     * @param open a share at which the tip is too far
     * @param closed a share at which it is not
     **/
    template <typename Bent>
    void search(const Bent& bent, double distance, double open, double closed);

    std::vector<Segment> segments_;
    double reach_{ 0.0 };
    std::size_t longest_{ 0 };
};

};  // namespace v3d::animation::internal
