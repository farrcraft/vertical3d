/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Solver.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Buffer.h"

#include <boost/json.hpp>

namespace v3d::interchange::rig::write::internal::solver {

class Joints;

};  // namespace v3d::interchange::rig::write::internal::solver

namespace v3d::interchange::rig::write {

/**
 * Writes the constraints of a scene's nodes as the constraints V3D_rig gives a model.
 *
 * One that a reader would refuse is left out, since the whole file would be refused with it. A game
 * reads the constraints with the first skin of a file, so a file with no skin holds none.
 **/
class SkeletonConstraints final {
 public:
    /**
     * @param scene whose constraints are written, which outlives this
     **/
    explicit SkeletonConstraints(const Scene& scene);

    ~SkeletonConstraints();
    SkeletonConstraints(const SkeletonConstraints&) = delete;
    SkeletonConstraints& operator=(const SkeletonConstraints&) = delete;
    SkeletonConstraints(SkeletonConstraints&&) = delete;
    SkeletonConstraints& operator=(SkeletonConstraints&&) = delete;

    /**
     * Leave out every constraint.
     *
     * @param why follows "is left out, since" in the note of each
     **/
    void refuse(const std::string& why);

    /**
     * @return whether no constraint is written
     **/
    bool empty() const;

    /**
     * The joints that the skin a game reads needs, for the game to solve the constraints as they
     * are in the scene. They are each joint a constraint names, each node whose space one is
     * measured in, and each node above a joint that keys move.
     *
     * @param skin the nodes of the joints the skin has already
     * @param moved the nodes whose place some clip or the timeline keys
     * @return the nodes, some of which the skin can have
     **/
    std::set<std::size_t> needed(const std::vector<std::size_t>& skin, const std::set<std::size_t>& moved) const;

    /**
     * @return the clip a constraint slides through, or null for one that is left out or is not a
     *         slider
     **/
    const v3d::animation::Clip* clipOf(std::size_t constraint) const;

    /**
     * Add the keys a clip has of the constraints to an animation that is being made.
     *
     * @param keys the clip's keys
     * @param called what a note calls them, such as "the clip Walk's keys"
     * @param buffer given the keys
     * @param samplers the animation's samplers
     * @param channels the animation's channels, which are given one at least when there are resets
     * @param notes gains a line for each part of the keys that is left out
     * @return the animation's entry in V3D_rig, which is empty when the clip resets nothing
     **/
    boost::json::object addKeys(const v3d::animation::constraint::Keys& keys, const std::string& called, Buffer* buffer, boost::json::array* samplers,
        boost::json::array* channels, std::vector<std::string>* notes) const;

    /**
     * @param animations by constraint: the animation that each slider's clip was written as
     * @param buffer given the points of the paths
     * @return the constraints that are not left out
     **/
    boost::json::array write(const std::map<std::size_t, std::size_t>& animations, Buffer* buffer) const;

    /**
     * @return a line for each constraint that is left out, and for each whose rest a file cannot
     *         hold
     **/
    std::vector<std::string> notes() const;

 private:
    /**
     * Why a constraint cannot be written, or nothing when it can.
     **/
    std::optional<std::string> refused(const v3d::animation::constraint::Solver& held) const;

    /**
     * Note each constraint that is measured from a rest which is not where its joints stand.
     **/
    void noteRests();

    const Scene& scene_;
    std::unique_ptr<const internal::solver::Joints> joints_;
    std::vector<bool> held_{};  /**< by joint: whether its node is one of the scene's and no other joint's **/
    std::vector<std::optional<std::string>> refused_{};  /**< by constraint: why it is left out **/
    std::vector<std::string> rests_{};
};

};  // namespace v3d::interchange::rig::write
