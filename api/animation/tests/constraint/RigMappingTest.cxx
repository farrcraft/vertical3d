/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Mapping.h>

#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace rig = v3d::animation::rig;
using rig::constraint::Mapping;
using v3d::animation::constraint::Space;
using Property = Mapping::Property;

namespace {

constexpr std::uint16_t AXLE = 0;
constexpr std::uint16_t WHEEL = 1;
constexpr std::uint16_t LEVER = 2;

/**
 * A wheel on an axle, and a lever apart from them.
 **/
rig::Rig cart(float moved) {
    rig::Rig made;
    made.joints.resize(3);
    made.joints[AXLE] = { .translation = glm::vec2(moved, 1.0F) };
    made.joints[WHEEL] = { .parent = AXLE, .rotation = 0.25F };
    return made;
}

/**
 * A wheel that turns clockwise by a radian for each unit its axle moves.
 **/
Mapping::Settings rolling() {
    return { .name = "roll", .source = AXLE, .joint = WHEEL, .to = Property::Rotation, .inputEnd = 2.0F, .outputEnd = -2.0F };
}

rig::Pose::Joint solved(rig::Rig made, const Mapping::Settings& settings) {
    made.constraints = { boost::make_shared<Mapping>(settings) };
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out.local(settings.joint);
}

BOOST_AUTO_TEST_SUITE(constraint_rig_mapping_suite)

BOOST_AUTO_TEST_CASE(a_rig_wheel_turns_as_its_axle_moves_and_stops_at_its_limit) {
    Mapping::Settings settings = rolling();
    BOOST_CHECK_CLOSE(solved(cart(1.5F), settings).rotation, -1.5F, 1e-3F);
    BOOST_CHECK_CLOSE(solved(cart(2.7F), settings).rotation, -2.0F, 1e-3F);
    BOOST_CHECK_SMALL(solved(cart(-1.0F), settings).rotation, 1e-6F);

    // an added turn goes on past a whole circle
    settings.add = true;
    settings.clamp = false;
    BOOST_CHECK_CLOSE(solved(cart(9.0F), settings).rotation, 0.25F - 9.0F, 1e-3F);
    settings.weight = 0.5F;
    BOOST_CHECK_CLOSE(solved(cart(9.0F), settings).rotation, 0.25F - 4.5F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(any_rig_property_drives_any_other) {
    const Property properties[] = { Property::TranslationX, Property::TranslationY, Property::Rotation, Property::ScaleX, Property::ScaleY, Property::ShearY };
    const auto place = [](Property property, float value) {
        rig::Pose::Joint joint;
        joint.translation = glm::vec2(property == Property::TranslationX ? value : 0.0F, property == Property::TranslationY ? value : 0.0F);
        joint.rotation = property == Property::Rotation ? value : 0.0F;
        joint.scale = glm::vec2(property == Property::ScaleX ? value : 1.0F, property == Property::ScaleY ? value : 1.0F);
        joint.shear.y = property == Property::ShearY ? value : 0.0F;
        return joint;
    };
    for (const Property from : properties) {
        for (const Property to : properties) {
            for (const Space space : { Space::Local, Space::World }) {
                BOOST_TEST_CONTEXT("from " << static_cast<int>(from) << " to " << static_cast<int>(to) << " in " << static_cast<int>(space)) {
                    rig::Rig made;
                    made.joints.resize(3);
                    const rig::Pose::Joint source = place(from, 0.5F);
                    made.joints[LEVER] = { .translation = source.translation, .rotation = source.rotation, .scale = source.scale, .shear = source.shear };
                    const rig::Pose::Joint joint = solved(made,
                        { .name = "drive", .source = LEVER, .from = from, .sourceSpace = space, .joint = AXLE, .to = to, .jointSpace = space, .outputEnd = 1.5F });
                    const rig::Pose::Joint expected = place(to, 0.75F);
                    BOOST_CHECK_SMALL(joint.translation.x - expected.translation.x, 1e-5F);
                    BOOST_CHECK_SMALL(joint.translation.y - expected.translation.y, 1e-5F);
                    BOOST_CHECK_SMALL(joint.rotation - expected.rotation, 1e-5F);
                    BOOST_CHECK_SMALL(joint.scale.x - expected.scale.x, 1e-5F);
                    BOOST_CHECK_SMALL(joint.scale.y - expected.scale.y, 1e-5F);
                    BOOST_CHECK_SMALL(joint.shear.y - expected.shear.y, 1e-5F);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_rig_mapping_replaces_or_multiplies_a_scale) {
    rig::Rig made = cart(1.0F);
    made.joints[WHEEL].scale.x = 4.0F;
    Mapping::Settings settings = rolling();
    settings.to = Property::ScaleX;
    settings.outputStart = 3.0F;
    settings.outputEnd = 3.0F;
    settings.weight = 0.5F;
    BOOST_CHECK_CLOSE(solved(made, settings).scale.x, 3.5F, 1e-3F);
    settings.add = true;
    BOOST_CHECK_CLOSE(solved(made, settings).scale.x, 8.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_rig_range_can_run_past_half_a_circle) {
    rig::Rig made = cart(0.0F);
    made.joints[LEVER].rotation = 4.0F;
    Mapping::Settings settings{ .name = "lever", .source = LEVER, .from = Property::Rotation, .joint = WHEEL, .to = Property::TranslationY,
        .inputStart = 2.0F, .inputEnd = 5.0F, .outputStart = 2.0F, .outputEnd = 5.0F };
    BOOST_CHECK_CLOSE(solved(made, settings).translation.y, 4.0F, 1e-3F);
    settings.sourceSpace = Space::World;
    BOOST_CHECK_CLOSE(solved(made, settings).translation.y, 4.0F, 1e-3F);

    // relative to the parent, whole turns count
    made.joints[LEVER].rotation = 12.0F;
    settings.sourceSpace = Space::Local;
    settings.inputEnd = 20.0F;
    settings.outputEnd = 20.0F;
    BOOST_CHECK_CLOSE(solved(made, settings).translation.y, 12.0F, 1e-3F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
