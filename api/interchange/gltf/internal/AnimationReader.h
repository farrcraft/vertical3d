/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ConstraintReader.h"
#include "Figures.h"

#include <glm/vec4.hpp>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Reads the keys of some of a file's animations as those of one clip, once the scene's nodes are
 * read. Where two channels key one part of a node, the first is read. A reader reads once.
 **/
class AnimationReader final {
 public:
    /**
     * glTF gives a point or spot light in candela and a distant one in lux. Dividing by the
     * luminous efficacy of light at 555 nanometres gives watts per steradian or per square metre.
     **/
    static constexpr float LUMENS_PER_WATT = 683.0F;

    /**
     * The index in the scene of each node, camera and light of the file that was read.
     **/
    struct Indices {
        const std::unordered_map<const cgltf_node*, std::size_t>& nodes;
        const std::unordered_map<const cgltf_camera*, std::size_t>& cameras;
        const std::unordered_map<const cgltf_light*, std::size_t>& lights;
    };

    /**
     * @param figures the figures of the file, whose keys are left to them
     * @param constraints the constraints of the file, which read their own keys
     * @param scene the scene, whose nodes, meshes, cameras and lights are read
     * @param notes gains a line for each thing the animations hold that is left out
     **/
    AnimationReader(const cgltf_data& data, const Figures& figures, const ConstraintReader& constraints, const Scene& scene, const Indices& indices,
        std::vector<std::string>* notes);

    /**
     * @return the keys of every one of the animations together, with no name
     **/
    clip::Clip read(std::span<const cgltf_animation* const> animations);

 private:
    void addAnimation(const cgltf_animation& animation);

    /**
     * Read the keyed weights of a node's targets. Those of a node that has some already are left
     * out, and so are keys with no weight for each target, each with a note.
     **/
    void addWeightKeys(const cgltf_animation_sampler& sampler, std::size_t node);

    /**
     * @return the node whose weights a pointer keys, all of them together, or nothing when it keys
     *         anything else
     **/
    std::optional<std::size_t> weighedBy(std::string_view pointer) const;

    static Channel::Interpolation interpolationOf(const cgltf_animation_sampler& sampler);

    /**
     * The keys of width of the numbers of one part of a node, from first, which a channel through
     * KHR_animation_pointer gives, before they join the part's channel. Each key's value holds
     * them from x.
     **/
    struct Pointed {
        std::size_t node;
        Channel::Path path;
        std::size_t first;
        std::size_t width;
        Channel keys;
    };

    /**
     * What a KHR_animation_pointer keys: a node's placement, or one of a camera's or a light's
     * properties, as the part of every node that names it, from its first number for width
     * numbers, each times factor.
     **/
    struct Target {
        std::vector<std::size_t> nodes;
        Channel::Path path;
        std::size_t first;
        std::size_t width;
        float factor;
    };

    /**
     * @return the JSON pointer a channel keys through KHR_animation_pointer, or nothing when it
     *         names none
     **/
    static std::optional<std::string> pointerOf(const cgltf_animation_channel& channel);

    /**
     * @return the whole number a part of a pointer spells, or nothing when it spells none
     **/
    static std::optional<std::size_t> indexOf(std::string_view text);

    /**
     * @return what a pointer keys, or nothing when it is no part of the scene
     **/
    std::optional<Target> targetOf(std::string_view pointer) const;

    /**
     * @param parts the parts of a pointer after "nodes": the node's index and its property
     **/
    std::optional<Target> nodeTarget(std::span<const std::string_view> parts) const;

    /**
     * @param parts the parts of a pointer after "cameras": the camera's index, its projection
     *        and its property
     **/
    std::optional<Target> cameraTarget(std::span<const std::string_view> parts) const;

    /**
     * @param parts the parts of a pointer after the lights of KHR_lights_punctual: the light's
     *        index and its property
     **/
    std::optional<Target> lightTarget(std::span<const std::string_view> parts) const;

    /**
     * Read the keys of a channel that KHR_animation_pointer targets, for the part of each node
     * the pointer names.
     **/
    void addPointer(const cgltf_animation_channel& channel, std::string_view pointer);

    /**
     * Join the numbers of each part that pointers key into one channel for the part. A number no
     * pointer keys holds its value at rest.
     **/
    void joinPointers();

    /**
     * Put the numbers a pointer keys into the channel of its part, from its first number on.
     **/
    static void place(const Pointed& part, Channel* channel);

    /**
     * The value at rest of a camera's or light's part of a node.
     **/
    glm::vec4 restOf(std::size_t node, Channel::Path path) const;

    /**
     * A cubic spline sampler stores three values a key: the tangent in, the value and the
     * tangent out.
     *
     * @param width how many numbers each value has, from x
     **/
    static void readKeys(const cgltf_animation_sampler& sampler, cgltf_size width, Channel* channel);

    const cgltf_data& data_;
    const Figures& figures_;
    const ConstraintReader& constraints_;
    const Scene& scene_;
    const std::unordered_map<const cgltf_node*, std::size_t>& nodes_;
    const std::unordered_map<const cgltf_camera*, std::size_t>& cameras_;
    const std::unordered_map<const cgltf_light*, std::size_t>& lights_;
    std::vector<std::string>* notes_;
    clip::Clip made_;
    std::set<std::pair<std::size_t, Channel::Path>> keyed_;
    std::vector<Pointed> pointed_;
};

};  // namespace v3d::interchange::gltf::internal
