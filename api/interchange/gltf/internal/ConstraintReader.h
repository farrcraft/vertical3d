/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/rig/constraint/SkeletonConstraints.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Reads the constraints V3D_rig gives the model of a file, and the keys its animations have of
 * them, as a game's loader does.
 *
 * The loader takes the first skin a mesh wears as the model's skeleton, and a constraint names
 * joints of that skin. A file the loader refuses for its constraints is refused here.
 **/
class ConstraintReader final {
 public:
    explicit ConstraintReader(const cgltf_data& data);

    /**
     * Read the constraints, and every key of them, once the scene's nodes are read. They are left
     * out, with a note, when a joint of the skin is outside the scene that is read.
     *
     * @param path the file, for the reason it is refused
     * @param roots the nodes of the scene that is read which have no parent there
     * @param nodes the index in the scene of each of the file's nodes that was read
     * @param scene the scene, whose nodes are read
     * @param notes gains a line for each thing that is left out or is not as a game has it
     * @return nothing, or why not: a constraint or a key is broken
     **/
    std::expected<void, v3d::type::Failure> read(const std::string& path, const std::vector<const cgltf_node*>& roots,
        const std::unordered_map<const cgltf_node*, std::size_t>& nodes, const Scene& scene, std::vector<std::string>* notes);

    /**
     * Whether a channel keys a constraint of the model, which keysOf() gives.
     **/
    bool keys(const cgltf_animation_channel& channel) const;

    /**
     * The keys some animations have of the constraints, played together. The first that keys a
     * number or a switch is read, and the resets of the first that has any.
     **/
    v3d::animation::constraint::Keys keysOf(std::span<const cgltf_animation* const> animations) const;

    /**
     * Give the scene the constraints, once its clips are read. A slider slides through the clip of
     * its animation, or through the timeline when that is the timeline's.
     *
     * @param clips the index among the scene's clips of each animation that was read as one
     * @param scene given the constraints
     * @return nothing, or why not: a slider's animation keys no joint
     **/
    std::expected<void, v3d::type::Failure> finish(const std::map<const cgltf_animation*, std::size_t>& clips, Scene* scene);

 private:
    /**
     * Read the keys and the resets one animation has.
     **/
    std::expected<v3d::animation::constraint::Keys, v3d::type::Failure> keysIn(const cgltf_animation& animation) const;

    /**
     * Note each joint that a constraint measures from its parent, where a game measures it from a
     * joint further up.
     **/
    void noteSpaces(const Scene& scene, std::vector<std::string>* notes) const;

    std::string why(const v3d::type::Failure& failure) const;

    const cgltf_data& data_;
    std::string path_;
    bool listed_{ false };                     /**< whether the file lists any constraint **/
    v3d::interchange::constraint::Skeleton skeleton_;
    std::vector<std::size_t> skin_;            /**< the nodes of the skin's joints, in its order **/
    v3d::interchange::rig::constraint::SkeletonConstraints::Found found_;
    std::vector<v3d::animation::constraint::Keys> keys_;  /**< by animation of the file **/
};

};  // namespace v3d::interchange::gltf::internal
