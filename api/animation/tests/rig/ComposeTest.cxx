/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Compose.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cmath>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;

namespace {

using Inherit = rig::Joint::Inherit;

bool near(const glm::mat3& first, const glm::mat3& second) {
    constexpr float CLOSE = 1e-4F;
    return glm::distance(first[0], second[0]) < CLOSE && glm::distance(first[1], second[1]) < CLOSE && glm::distance(first[2], second[2]) < CLOSE;
}

BOOST_AUTO_TEST_SUITE(rig_compose_test)

/**
 * A joint composed from its parent is where world() puts it, for each choice of what it inherits
 * and under a parent that is sheared or mirrored. Taken apart again, it gives a place that
 * composes to the same matrix, with the angle nearest to the one it had.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_composed_as_world_does_and_taken_apart) {
    for (const glm::vec2 scale : { glm::vec2(2.0F, 0.5F), glm::vec2(-1.5F, 1.0F), glm::vec2(1.0F, -3.0F) }) {
        for (const Inherit inherit : { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection }) {
            rig::Joint root;
            root.rotation = 0.4F;
            root.scale = scale;
            root.shear = glm::vec2(0.1F, -0.3F);
            rig::Joint limb;
            limb.parent = 0;
            limb.translation = glm::vec2(1.0F, 2.0F);
            limb.rotation = 7.0F;
            limb.scale = glm::vec2(1.5F, 0.75F);
            limb.shear = glm::vec2(0.0F, 0.2F);
            limb.inherit = inherit;
            rig::Rig made;
            made.joints = { root, limb };
            const rig::Pose pose = rig::rest(made);
            std::vector<glm::mat3> worlds;
            rig::world(made, pose, &worlds);

            const glm::mat3 parent = rig::compose(pose.joints[0], nullptr);
            BOOST_CHECK(near(parent, worlds[0]));
            BOOST_CHECK(near(rig::compose(pose.joints[1], &parent), worlds[1]));

            rig::Pose::Joint again{ .rotation = 7.0F, .inherit = inherit };
            BOOST_REQUIRE(rig::localise(worlds[1], &parent, &again));
            BOOST_CHECK(near(rig::compose(again, &parent), worlds[1]));
            BOOST_CHECK_SMALL(glm::distance(again.translation, limb.translation), 1e-4F);
            BOOST_CHECK_SMALL(std::abs(again.rotation - 7.0F), 3.2F);
        }
    }
}

/**
 * Nothing stands anywhere beneath a parent scaled to nothing, and the place given is left alone.
 **/
BOOST_AUTO_TEST_CASE(nothing_is_taken_apart_beneath_a_flat_parent) {
    const glm::mat3 parent = rig::compose({ .scale = glm::vec2(0.0F, 1.0F) }, nullptr);
    rig::Pose::Joint place{ .translation = glm::vec2(3.0F, 4.0F) };
    BOOST_CHECK(!rig::localise(glm::mat3(1.0F), &parent, &place));
    BOOST_CHECK(place.translation == glm::vec2(3.0F, 4.0F));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
