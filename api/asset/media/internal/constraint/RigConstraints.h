/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <utility>

#include <boost/json.hpp>

#include "Fields.h"
#include "Joints.h"
#include "Kind.h"
#include "Listed.h"

namespace v3d::asset::media::internal::constraint {

/**
 * Reads the constraints V3D_rig gives a rig, and which skins own them.
 **/
class RigConstraints final {
 public:
    using Found = Listed<v3d::animation::rig::constraint::Slider::Settings>;

    /**
     * Read the constraints, in the order listed. A slider among them has no clip until it is made
     * again with one.
     *
     * @param data the file
     * @param source the rig in the extension, whose constraints may be absent
     * @param nodes each joint's node, to its index in the rig
     * @param rig read with everything but its constraints, and given them
     * @return what the clips need of them, or why not: a constraint is broken, or a skin owns one
     *         the rig lacks
     **/
    static std::expected<Found, v3d::type::Failure> read(const cgltf_data& data, const boost::json::object& source,
        const std::map<const cgltf_node*, std::uint16_t>& nodes, v3d::animation::rig::Rig* rig);

 private:
    using Reader = void (RigConstraints::*)(Fields*);

    RigConstraints(const cgltf_data& data, const Joints& joints, v3d::animation::rig::Rig* rig);

    /**
     * Each kind's fields that can be keyed, and what reads one, by its type.
     **/
    static const std::map<std::string, std::pair<Kind, Reader>, std::less<>>& readers();

    /**
     * Give each skin the constraints it owns.
     **/
    static std::expected<void, v3d::type::Failure> owned(const boost::json::object& source, v3d::animation::rig::Rig* rig);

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
     * @return whether some skin gives a slot a path to show
     **/
    bool showsPath(std::uint16_t slot) const;

    const cgltf_data& data_;
    const Joints& joints_;
    v3d::animation::rig::Rig* rig_;
    v3d::animation::rig::Solved rest_;  /**< the rig in its setup pose, before any constraint **/
    Found found_;
};

};  // namespace v3d::asset::media::internal::constraint
