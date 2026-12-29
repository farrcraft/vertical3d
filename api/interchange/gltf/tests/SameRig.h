/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Event.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/interchange/tests/Shapes.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

// Checks that a rig read from a file is the one that was written, field by field.
namespace fixtures {

namespace rigs = v3d::animation::rig;

/** How far apart two numbers may be, since a file holds an angle as a quaternion. **/
inline constexpr float NEAR = 1e-4F;

inline void same(float found, float expected) {
    BOOST_TEST(std::abs(found - expected) <= NEAR * std::max(1.0F, std::abs(expected)), "found " << found << ", expected " << expected);
}

inline void same(glm::vec2 found, glm::vec2 expected) {
    same(found.x, expected.x);
    same(found.y, expected.y);
}

inline void same(const std::vector<float>& found, const std::vector<float>& expected) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t index = 0; index < found.size(); index++) {
        same(found[index], expected[index]);
    }
}

inline void same(const std::vector<glm::vec2>& found, const std::vector<glm::vec2>& expected) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t index = 0; index < found.size(); index++) {
        same(found[index], expected[index]);
    }
}

inline void same(const glm::vec4& found, const glm::vec4& expected) {
    for (glm::length_t part = 0; part < 4; part++) {
        same(found[part], expected[part]);
    }
}

/** The images two attachments show, each by its rectangle. The file names the textures itself. **/
inline void sameImages(const rigs::Rig& found, const rigs::attachment::Images& shown, const rigs::Rig& expected, const rigs::attachment::Images& wanted) {
    BOOST_TEST(shown.setup == wanted.setup);
    BOOST_REQUIRE_EQUAL(shown.images.size(), wanted.images.size());
    for (std::size_t index = 0; index < shown.images.size(); index++) {
        const rigs::Image& image = found.images.at(shown.images[index]);
        const rigs::Image& other = expected.images.at(wanted.images[index]);
        same(image.min, other.min);
        same(image.max, other.max);
    }
}

/** The bind of a joint, which is its setup pose without one of its own. **/
inline glm::mat3 bindOf(const rigs::attachment::Vertices& points, std::uint16_t joint, const std::vector<glm::mat3>& setup) {
    for (const rigs::attachment::Vertices::Bind& bind : points.binds) {
        if (bind.joint == joint) {
            return bind.matrix;
        }
    }
    return glm::inverse(setup.at(joint));
}

inline void sameVertices(const rigs::attachment::Vertices& found, const rigs::attachment::Vertices& expected, const std::vector<glm::mat3>& setup) {
    same(found.positions, expected.positions);
    BOOST_REQUIRE_EQUAL(found.influences.size(), expected.influences.size());
    for (std::size_t point = 0; point < found.influences.size(); point++) {
        std::map<std::uint16_t, float> weights;
        for (const auto& influence : expected.influences[point]) {
            weights[influence.joint] += influence.weight;
        }
        BOOST_REQUIRE_EQUAL(found.influences[point].size(), weights.size());
        for (const auto& influence : found.influences[point]) {
            same(influence.weight, weights.at(influence.joint));
            const glm::mat3 bind = bindOf(found, influence.joint, setup);
            const glm::mat3 other = bindOf(expected, influence.joint, setup);
            for (glm::length_t column = 0; column < 3; column++) {
                same(glm::vec2(bind[column]), glm::vec2(other[column]));
            }
        }
    }
}

inline void sameAttachment(const rigs::Rig& found, const rigs::Attachment& held, const rigs::Rig& expected, const rigs::Attachment& wanted,
    const std::vector<glm::mat3>& setup) {
    BOOST_REQUIRE_EQUAL(held.index(), wanted.index());
    if (const auto* const region = std::get_if<rigs::attachment::Region>(&held)) {
        const auto& other = std::get<rigs::attachment::Region>(wanted);
        same(region->translation, other.translation);
        same(region->rotation, other.rotation);
        same(region->scale, other.scale);
        same(region->size, other.size);
        same(region->colour, other.colour);
        sameImages(found, region->images, expected, other.images);
    } else if (const auto* const mesh = std::get_if<rigs::attachment::Mesh>(&held)) {
        const auto& other = std::get<rigs::attachment::Mesh>(wanted);
        sameVertices(mesh->vertices, other.vertices, setup);
        same(mesh->uvs, other.uvs);
        BOOST_TEST(mesh->triangles == other.triangles, boost::test_tools::per_element());
        same(mesh->colour, other.colour);
        BOOST_REQUIRE_EQUAL(mesh->targets.size(), other.targets.size());
        for (std::size_t target = 0; target < mesh->targets.size(); target++) {
            same(mesh->targets[target], other.targets[target]);
        }
        BOOST_TEST(mesh->targetNames == other.targetNames, boost::test_tools::per_element());
        sameImages(found, mesh->images, expected, other.images);
    } else if (const auto* const linked = std::get_if<rigs::attachment::LinkedMesh>(&held)) {
        const auto& other = std::get<rigs::attachment::LinkedMesh>(wanted);
        BOOST_TEST(linked->source == other.source);
        BOOST_TEST(linked->sourceDeform == other.sourceDeform);
        same(linked->colour, other.colour);
        sameImages(found, linked->images, expected, other.images);
    } else if (const auto* const clipping = std::get_if<rigs::attachment::Clipping>(&held)) {
        const auto& other = std::get<rigs::attachment::Clipping>(wanted);
        sameVertices(clipping->vertices, other.vertices, setup);
        BOOST_TEST(clipping->end == other.end);
        BOOST_TEST(clipping->outside == other.outside);
    } else if (const auto* const box = std::get_if<rigs::attachment::BoundingBox>(&held)) {
        sameVertices(box->vertices, std::get<rigs::attachment::BoundingBox>(wanted).vertices, setup);
    } else if (const auto* const point = std::get_if<rigs::attachment::Point>(&held)) {
        const auto& other = std::get<rigs::attachment::Point>(wanted);
        same(point->translation, other.translation);
        same(point->rotation, other.rotation);
    } else {
        const auto& path = std::get<rigs::attachment::Path>(held);
        const auto& other = std::get<rigs::attachment::Path>(wanted);
        sameVertices(path.vertices, other.vertices, setup);
        same(path.lengths, other.lengths);
        BOOST_TEST(path.closed == other.closed);
        BOOST_TEST(path.constantSpeed == other.constantSpeed);
    }
}

inline void sameValues(const v3d::animation::Event::Values& found, const v3d::animation::Event::Values& expected) {
    BOOST_TEST(found.integer == expected.integer);
    BOOST_TEST(found.number == expected.number);
    BOOST_TEST(found.text == expected.text);
    BOOST_TEST(found.volume == expected.volume);
    BOOST_TEST(found.balance == expected.balance);
}

inline void sameJointsAndSlots(const rigs::Rig& found, const rigs::Rig& expected) {
    BOOST_REQUIRE_EQUAL(found.joints.size(), expected.joints.size());
    for (std::size_t index = 0; index < found.joints.size(); index++) {
        const rigs::Joint& joint = found.joints[index];
        const rigs::Joint& other = expected.joints[index];
        BOOST_TEST_CONTEXT("the joint " << other.name) {
            BOOST_TEST(joint.name == other.name);
            BOOST_TEST(joint.parent == other.parent);
            same(joint.translation, other.translation);
            same(joint.rotation, other.rotation);
            same(joint.scale, other.scale);
            same(joint.shear, other.shear);
            BOOST_TEST((joint.inherit == other.inherit));
            same(joint.length, other.length);
        }
    }
    BOOST_REQUIRE_EQUAL(found.slots.size(), expected.slots.size());
    for (std::size_t index = 0; index < found.slots.size(); index++) {
        const rigs::Slot& slot = found.slots[index];
        const rigs::Slot& other = expected.slots[index];
        BOOST_TEST_CONTEXT("the slot " << other.name) {
            BOOST_TEST(slot.name == other.name);
            BOOST_TEST(slot.joint == other.joint);
            BOOST_TEST(slot.names == other.names, boost::test_tools::per_element());
            BOOST_TEST(slot.attachment == other.attachment);
            same(slot.colour, other.colour);
            BOOST_REQUIRE_EQUAL(slot.dark.has_value(), other.dark.has_value());
            if (slot.dark) {
                same(glm::vec4(*slot.dark, 1.0F), glm::vec4(*other.dark, 1.0F));
            }
            BOOST_TEST((slot.blend == other.blend));
        }
    }
}

/** Check a rig read from a file against the one that was written. **/
inline void sameRig(const rigs::Rig& found, const rigs::Rig& expected) {
    BOOST_TEST(found.name == expected.name);
    BOOST_TEST(found.lit == expected.lit);
    sameJointsAndSlots(found, expected);
    std::vector<glm::mat3> setup;
    rigs::world(expected, rigs::rest(expected), &setup);
    BOOST_TEST(found.images.size() == expected.images.size());
    BOOST_REQUIRE_EQUAL(found.attachments.size(), expected.attachments.size());
    for (std::size_t index = 0; index < found.attachments.size(); index++) {
        BOOST_TEST_CONTEXT("the attachment " << index) {
            sameAttachment(found, found.attachments[index], expected, expected.attachments[index], setup);
        }
    }
    BOOST_REQUIRE_EQUAL(found.skins.size(), expected.skins.size());
    for (std::size_t index = 0; index < found.skins.size(); index++) {
        BOOST_TEST(found.skins[index].name == expected.skins[index].name);
        BOOST_TEST((found.skins[index].attachments == expected.skins[index].attachments));
        BOOST_TEST(found.skins[index].joints == expected.skins[index].joints, boost::test_tools::per_element());
        BOOST_TEST(found.skins[index].constraints == expected.skins[index].constraints, boost::test_tools::per_element());
    }
    BOOST_REQUIRE_EQUAL(found.events.size(), expected.events.size());
    for (std::size_t index = 0; index < found.events.size(); index++) {
        BOOST_TEST(found.events[index].name == expected.events[index].name);
        BOOST_TEST(found.events[index].sound == expected.events[index].sound);
        sameValues(found.events[index].defaults, expected.events[index].defaults);
    }
    BOOST_REQUIRE_EQUAL(found.constraints.size(), expected.constraints.size());
    for (std::size_t index = 0; index < found.constraints.size(); index++) {
        const v3d::animation::constraint::Constraint& constraint = found.constraints[index]->constraint();
        const v3d::animation::constraint::Constraint& other = expected.constraints[index]->constraint();
        BOOST_TEST_CONTEXT("the constraint " << other.name) {
            BOOST_TEST(constraint.name == other.name);
            BOOST_TEST(constraint.reads == other.reads, boost::test_tools::per_element());
            BOOST_TEST(constraint.writes == other.writes, boost::test_tools::per_element());
            same(constraint.numbers, other.numbers);
            BOOST_TEST((constraint.switches == other.switches));
        }
    }
}

inline void samePose(const rigs::Pose& found, const rigs::Pose& expected) {
    BOOST_REQUIRE_EQUAL(found.joints.size(), expected.joints.size());
    for (std::size_t index = 0; index < found.joints.size(); index++) {
        BOOST_TEST_CONTEXT("joint " << index) {
            same(found.joints[index].translation, expected.joints[index].translation);
            same(found.joints[index].rotation, expected.joints[index].rotation);
            same(found.joints[index].scale, expected.joints[index].scale);
            same(found.joints[index].shear, expected.joints[index].shear);
            BOOST_TEST((found.joints[index].inherit == expected.joints[index].inherit));
        }
    }
    BOOST_REQUIRE_EQUAL(found.slots.size(), expected.slots.size());
    for (std::size_t index = 0; index < found.slots.size(); index++) {
        const rigs::Pose::Slot& slot = found.slots[index];
        const rigs::Pose::Slot& other = expected.slots[index];
        BOOST_TEST_CONTEXT("slot " << index) {
            BOOST_TEST(slot.attachment == other.attachment);
            same(slot.colour, other.colour);
            same(glm::vec4(slot.dark, 1.0F), glm::vec4(other.dark, 1.0F));
            BOOST_REQUIRE_EQUAL(slot.deforms.size(), other.deforms.size());
            for (const auto& [mesh, weights] : slot.deforms) {
                BOOST_TEST_CONTEXT("the deform of attachment " << mesh) {
                    BOOST_REQUIRE(other.deforms.contains(mesh));
                    same(weights, other.deforms.at(mesh));
                }
            }
            BOOST_TEST(slot.sequenced == other.sequenced);
            BOOST_TEST(slot.image == other.image);
        }
    }
    BOOST_TEST(found.order == expected.order, boost::test_tools::per_element());
    BOOST_REQUIRE_EQUAL(found.constraints.size(), expected.constraints.size());
    for (std::size_t index = 0; index < found.constraints.size(); index++) {
        same(found.constraints[index].numbers, expected.constraints[index].numbers);
        BOOST_TEST((found.constraints[index].switches == expected.constraints[index].switches));
    }
}

/**
 * Check a clip read from a file against the one that was written: what it poses at times across it,
 * and its events and resets.
 **/
inline void sameClip(const rigs::Rig& found, const rigs::Clip& clip, const rigs::Rig& expected, const rigs::Clip& other) {
    BOOST_TEST(clip.name == other.name);
    BOOST_TEST(clip.duration == other.duration);
    std::vector<float> times = v3d::interchange::test::frameTimes();
    for (const float extra : { 0.0F, 0.3F, 0.7F, other.duration, other.duration + 1.0F }) {
        times.push_back(extra);
    }
    for (const float time : times) {
        rigs::Pose pose = rigs::rest(found);
        rigs::Pose wanted = rigs::rest(expected);
        rigs::sample(found, clip, time, &pose);
        rigs::sample(expected, other, time, &wanted);
        BOOST_TEST_CONTEXT("the clip " << other.name << " at " << time) {
            samePose(pose, wanted);
        }
    }
    BOOST_REQUIRE_EQUAL(clip.events.size(), other.events.size());
    for (std::size_t key = 0; key < clip.events.size(); key++) {
        BOOST_TEST(clip.events[key].time == other.events[key].time);
        BOOST_TEST(clip.events[key].event == other.events[key].event);
        sameValues(found.events.at(clip.events[key].event).at(clip.events[key]), expected.events.at(other.events[key].event).at(other.events[key]));
    }
    BOOST_REQUIRE_EQUAL(clip.constraints.resets.size(), other.constraints.resets.size());
    for (std::size_t reset = 0; reset < clip.constraints.resets.size(); reset++) {
        BOOST_TEST(clip.constraints.resets[reset].time == other.constraints.resets[reset].time);
        BOOST_TEST((clip.constraints.resets[reset].constraint == other.constraints.resets[reset].constraint));
    }
}

};  // namespace fixtures
