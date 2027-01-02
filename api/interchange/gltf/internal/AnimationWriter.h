/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Solver.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Light.h>
#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/SkeletonConstraints.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "SkinWriter.h"

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * Writes the keys of a scene's timeline and of its clips as the animations of a document, once its
 * nodes, its meshes and its skins are written.
 **/
class AnimationWriter final {
 public:
    /**
     * glTF gives a point or spot light in candela and a distant one in lux, each the editor's
     * watts per steradian or per square metre times the luminous efficacy of light at 555
     * nanometres.
     **/
    static constexpr float LUMENS_PER_WATT = 683.0F;

    /**
     * The document as far as it is made. What it names outlives the writer.
     **/
    struct Made {
        boost::json::object* document;
        rig::write::Buffer* buffer;
        const SkinWriter& skins;
        const std::vector<std::optional<std::size_t>>& meshes;  /**< by the scene's mesh: the document's **/
        std::vector<std::string>* notes;
        std::function<void(std::string_view)> use;  /**< names an extension the file uses, before what uses it is added **/
    };

    /**
     * @param scene the scene, which outlives the writer
     * @param constraints the scene's constraints that are written
     * @param made what is added to
     **/
    AnimationWriter(const Scene& scene, const rig::write::SkeletonConstraints& constraints, const Made& made);

    /**
     * Add an animation of the timeline, which has no name, one of each clip, and one of each
     * slider's clip that is none of those.
     *
     * @return by constraint: the animation that each slider slides through
     **/
    std::map<std::size_t, std::size_t> run();

 private:
    /**
     * The keys one animation holds.
     **/
    struct Keyed {
        const std::vector<Channel>& channels;
        const std::vector<WeightKeys>& weightKeys;
        const v3d::animation::constraint::Keys& constraintKeys;
    };

    /**
     * Where a channel of a camera's or light's property points, and which of the channel's
     * numbers it takes, from the first.
     **/
    struct Pointer {
        std::string path;
        std::size_t first;
        std::size_t width;
        float factor;
    };

    /**
     * Add an animation of some keys.
     *
     * @param clip the name of the clip they are of, or empty for the scene's own timeline, whose
     *        animation has no name
     * @return the animation's index, or nothing when it would hold no key
     **/
    std::optional<std::size_t> addAnimation(const std::string& clip, const Keyed& keyed);

    /**
     * Find the animation a reader would give a slider the same clip from.
     *
     * @param slid the slider's clip
     * @param timeline the animation of the timeline
     * @param clips the animation of each of the scene's clips
     * @return the animation, or nothing when no clip of that name keys the joints as it does
     **/
    std::optional<std::size_t> playedBy(const v3d::animation::Clip& slid, const std::optional<std::size_t>& timeline,
        const std::vector<std::optional<std::size_t>>& clips);

    /**
     * Whether a game and the reader would pose the joints by some keys as a slider's clip does.
     **/
    bool same(const v3d::animation::Clip& slid, const std::vector<Channel>& channels) const;

    /**
     * Note a slider whose time depends on how long its clip lasts, when the file's lasts another
     * time.
     *
     * @param lasts how long the animation the clip is written as lasts
     **/
    void noteLength(const v3d::animation::constraint::Solver& constraint, float lasts);

    /**
     * Add a channel for the keyed weights of each node.
     *
     * @param where what a note says of the clip they are in
     **/
    void addWeightKeys(const std::vector<WeightKeys>& weightKeys, const std::string& where, boost::json::array* samplers, boost::json::array* channels);

    /**
     * Where a channel's numbers go when it keys a camera or a light, or nothing when the node
     * has no camera or light that holds the property.
     **/
    std::vector<Pointer> pointersOf(const Channel& channel) const;

    /**
     * @return where a channel of a camera's property goes, or nothing when the camera has no
     *         such property
     **/
    static std::vector<Pointer> lensPointersOf(Channel::Path path, const Camera& camera, std::size_t index);

    /**
     * @return where a channel of a light's property goes, or nothing when the light has no such
     *         property
     **/
    static std::vector<Pointer> emissionPointersOf(Channel::Path path, const Light& light, std::size_t index);

    /**
     * Add one sampler of a channel's keys, from its first number for width numbers, each times
     * factor.
     *
     * @return the sampler's index in samplers
     **/
    std::size_t addSampler(const Channel& channel, std::size_t times, std::size_t first, std::size_t width, float factor,
        boost::json::array* samplers);

    const Scene& scene_;
    const rig::write::SkeletonConstraints& constraints_;
    Made made_;
    std::set<std::size_t> moved_;  /**< the nodes whose keys a game's clips hold **/
};

};  // namespace v3d::interchange::gltf::internal
