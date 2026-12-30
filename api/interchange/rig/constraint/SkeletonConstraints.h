/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/Clip.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Slider.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec3.hpp>

#include "Fields.h"
#include "Joints.h"
#include "Kind.h"
#include "Listed.h"

namespace v3d::interchange::rig::constraint {

/**
 * Reads the constraints V3D_rig gives a model into its skeleton.
 **/
class SkeletonConstraints final {
 public:
    using Found = Listed<v3d::animation::constraint::Slider::Settings>;

    /**
     * Read the constraints, in the order listed. A slider among them has no clip until slide().
     *
     * @param data the file
     * @param holder the extension at the top of the file, whose constraints may be absent
     * @param nodes each joint's node, to its index in the skeleton
     * @param skeleton read with its joints, and given the constraints
     * @return what the clips need of them, or why not: a constraint is broken
     **/
    static std::expected<Found, v3d::type::Failure> read(const cgltf_data& data, const boost::json::object& holder,
        const std::map<const cgltf_node*, std::uint16_t>& nodes, v3d::animation::Skeleton* skeleton);

    /**
     * Give each slider its clip, once every key is read into the clips.
     *
     * @param found what read() gave
     * @param clips one for each of the file's animations, in its order
     * @param skeleton the one read() filled, whose sliders are given their clips
     * @return nothing, or why not: a slider's clip keys no joint
     **/
    static std::expected<void, v3d::type::Failure> slide(const Found& found, std::span<const v3d::animation::Clip> clips, v3d::animation::Skeleton* skeleton);

 private:
    using Reader = void (SkeletonConstraints::*)(Fields*);

    SkeletonConstraints(const cgltf_data& data, const Joints& joints, v3d::animation::Skeleton* skeleton);

    /**
     * Each kind's fields that can be keyed, and what reads one, by its type.
     **/
    static const std::map<std::string, std::pair<Kind, Reader>, std::less<>>& readers();

    /**
     * Read one constraint and put it after those already read.
     **/
    std::expected<void, v3d::type::Failure> readOne(const boost::json::object& object);

    void readIk(Fields* fields);
    void readTransform(Fields* fields);
    void readMapping(Fields* fields);
    void readPath(Fields* fields);
    void readPhysics(Fields* fields);
    void readSlider(Fields* fields);

    /**
     * The numbers of an accessor of points, or none when it is refused.
     **/
    std::vector<glm::vec3> points(Fields* fields) const;

    /**
     * A point along a joint's length, which the constraint has to give.
     **/
    static glm::vec3 tipOf(Fields* fields);

    const cgltf_data& data_;
    const Joints& joints_;
    v3d::animation::Skeleton* skeleton_;
    v3d::animation::Solved rest_;  /**< the skeleton at rest, before any constraint **/
    Found found_;
};

};  // namespace v3d::interchange::rig::constraint
