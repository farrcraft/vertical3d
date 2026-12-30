/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::editor::scene::item::Item;

/**
 * A chain of three sheared and posed joints, and the engine's rig of the same numbers.
 **/
struct Chain {
    /**
     * @param inherit what the lower two inherit
     * @param mirror the scale of the topmost joint's rest
     **/
    Chain(flat::Inherit inherit, const glm::vec2& mirror) {
        const std::vector<flat::Pose> poses{
            { .own = { .translation = glm::vec2(0.5F, 0.0F), .rotation = 20.0F }, .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = mirror } },
            { .own = { .rotation = -50.0F, .scale = glm::vec2(1.0F, 1.5F), .shear = glm::vec2(5.0F, 0.0F) },
                .rest = { .translation = glm::vec2(2.0F, 0.0F), .rotation = 30.0F, .shear = glm::vec2(0.0F, 12.0F) }, .inherit = inherit },
            { .own = { .rotation = 400.0F }, .rest = { .translation = glm::vec2(1.0F, 0.25F), .scale = glm::vec2(0.5F, 2.0F) }, .inherit = inherit } };
        rig::Rig made;
        for (std::size_t index = 0; index < poses.size(); index++) {
            const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
            joint->pose(poses[index]);
            scene.add(joint);
            rig::Joint& same = made.joints.emplace_back();
            const flat::Placement stands = poses[index].stands();
            same.translation = stands.translation;
            same.rotation = glm::radians(stands.rotation);
            same.scale = stands.scale;
            same.shear = glm::radians(stands.shear);
            same.inherit = poses[index].inherit;
            if (!joints.empty()) {
                BOOST_REQUIRE(scene.parent(joint->id(), joints.back()->id()));
                same.parent = static_cast<std::int32_t>(index) - 1;
            }
            joints.push_back(joint);
        }
        rig::world(made, rig::rest(made), &worlds);
    }

    v3d::editor::scene::Scene scene;
    std::vector<boost::shared_ptr<flat::Joint>> joints;
    std::vector<glm::mat3> worlds;
};

bool near(const glm::mat4& first, const glm::mat4& second) {
    for (int column = 0; column < 4; column++) {
        if (glm::distance(first[column], second[column]) > 1e-3F) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(flat_joint_test)

/**
 * A posed chain stands where the engine's rig of the same numbers puts it, in the space of the item
 * above it, for each choice of what is inherited. Each joint's local matrix gives its world matrix
 * from its parent's.
 **/
BOOST_AUTO_TEST_CASE(a_chain_stands_where_the_engine_puts_it) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        for (const glm::vec2 mirror : { glm::vec2(1.0F, 1.0F), glm::vec2(2.0F, 0.5F), glm::vec2(-1.0F, 1.0F), glm::vec2(1.0F, -2.0F) }) {
            Chain chain(inherit, mirror);
            const boost::shared_ptr<v3d::editor::scene::item::Group> body = boost::make_shared<v3d::editor::scene::item::Group>();
            body->placement({ .position = glm::vec3(3.0F, -1.0F, 4.0F),
                .rotation = v3d::editor::scene::fromEuler(glm::vec3(30.0F, 60.0F, 0.0F), Item::Order::XYZ), .scale = glm::vec3(1.0F, 2.0F, 1.0F) });
            chain.scene.add(body);
            for (const bool grouped : { false, true }) {
                BOOST_TEST_CONTEXT(flat::name(inherit) << " " << mirror.x << " " << mirror.y << " " << grouped) {
                    if (grouped) {
                        BOOST_REQUIRE(chain.scene.parent(chain.joints.front()->id(), body->id()));
                    }
                    const v3d::editor::scene::evaluation::Evaluation shown = chain.scene.evaluate();
                    const glm::mat4 space = grouped ? body->matrix() : glm::mat4(1.0F);
                    for (std::size_t index = 0; index < chain.joints.size(); index++) {
                        const v3d::editor::scene::evaluation::Placed placed = shown.placed(chain.joints[index]->id());
                        BOOST_CHECK(near(placed.world, space * flat::inSpace(chain.worlds[index])));
                        BOOST_CHECK(near(placed.world, placed.parent * placed.local));
                        BOOST_REQUIRE(placed.flat);
                        BOOST_CHECK(near(placed.flat.value_or(v3d::editor::scene::evaluation::Placed::Flat{ .space = glm::mat4(0.0F) }).space, space));
                    }
                }
            }
        }
    }
}

/**
 * A joint taken apart from its matrix keeps the shear of its x axis, the axis it mirrors and the
 * turns of its angle.
 **/
BOOST_AUTO_TEST_CASE(a_placement_is_taken_apart_as_it_was) {
    const flat::Placement stands{ .translation = glm::vec2(1.0F, -2.0F), .rotation = 760.0F, .scale = glm::vec2(-2.0F, 0.5F), .shear = glm::vec2(10.0F, -20.0F) };
    const glm::mat3 parent = flat::compose({ .translation = glm::vec2(4.0F, 0.0F), .rotation = 70.0F, .scale = glm::vec2(1.0F, 3.0F) }, flat::Inherit::Normal, nullptr);
    const std::optional<flat::Placement> apart = flat::localise(flat::compose(stands, flat::Inherit::Normal, &parent), &parent, flat::Inherit::Normal, stands);
    BOOST_REQUIRE(apart);
    const flat::Placement again = apart.value_or(flat::Placement());
    BOOST_CHECK_SMALL(glm::distance(again.translation, stands.translation), 1e-3F);
    BOOST_CHECK_CLOSE(again.rotation, stands.rotation, 1e-2F);
    BOOST_CHECK_SMALL(glm::distance(again.scale, stands.scale), 1e-3F);
    BOOST_CHECK_SMALL(glm::distance(again.shear, stands.shear), 1e-2F);
    const glm::mat3 nothing(0.0F);
    BOOST_CHECK(!flat::localise(parent, &nothing, flat::Inherit::Normal, stands));
}

/**
 * The rest applies to each number on its own, and its parts can be taken back out.
 **/
BOOST_AUTO_TEST_CASE(a_rest_is_applied_part_by_part) {
    const flat::Placement rest{ .translation = glm::vec2(1.0F, 2.0F), .rotation = 170.0F, .scale = glm::vec2(2.0F, -4.0F), .shear = glm::vec2(3.0F, 4.0F) };
    const flat::Placement own{ .translation = glm::vec2(0.5F, 0.0F), .rotation = 200.0F, .scale = glm::vec2(0.5F, 0.25F), .shear = glm::vec2(1.0F, -4.0F) };
    const flat::Placement stands = flat::posed(rest, own);
    BOOST_CHECK((stands == flat::Placement{ .translation = glm::vec2(1.5F, 2.0F), .rotation = 370.0F, .scale = glm::vec2(1.0F, -1.0F), .shear = glm::vec2(4.0F, 0.0F) }));
    BOOST_CHECK(flat::fromRest(rest, stands) == own);
    BOOST_CHECK(flat::restFor(rest, own, stands) == rest);
    // a scale of nothing leaves the rest its own
    BOOST_CHECK(flat::restFor(rest, { .scale = glm::vec2(0.0F, 1.0F) }, stands).scale == glm::vec2(2.0F, -1.0F));
    BOOST_CHECK(flat::valid(rest));
    BOOST_CHECK(!flat::valid({ .scale = glm::vec2(1.0F, 0.0F) }));
    BOOST_CHECK(!flat::valid({ .rotation = std::nanf("") }));
}

/**
 * A 2D joint has seven numbers of its own and none of the nine of a placement. An angle keyed
 * through more than a turn passes every angle between.
 **/
BOOST_AUTO_TEST_CASE(an_angle_is_keyed_through_more_than_a_turn) {
    BOOST_CHECK((v3d::editor::scene::properties(Item::Kind::Joint2D) ==
        std::vector<std::string>{ "translation.x", "translation.y", "rotation", "scale.x", "scale.y", "shear.x", "shear.y" }));
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
    joint->pose({ .rest = { .rotation = 10.0F } });
    scene.add(joint);
    BOOST_CHECK(!scene.curve(joint->id(), "rotation.z", v3d::animation::Curve({ { .frame = 0.0F, .value = 1.0F } })));
    BOOST_REQUIRE(scene.curve(joint->id(), "rotation", v3d::animation::Curve(
        { { .frame = 0.0F, .value = 0.0F, .in = 45.0F, .out = 45.0F, .automatic = false }, { .frame = 20.0F, .value = 900.0F, .in = 45.0F, .out = 45.0F, .automatic = false } })));
    BOOST_CHECK_CLOSE(scene.evaluate(20.0F).pose(*joint).flat.value_or(flat::Pose()).own.rotation, 900.0F, 1e-3F);
    BOOST_CHECK_CLOSE(scene.evaluate(10.0F).pose(*joint).flat.value_or(flat::Pose()).own.rotation, 450.0F, 1e-3F);
    // 450 degrees and the rest's 10 are a quarter turn and 10 more
    const glm::vec4 along = scene.evaluate(10.0F).placed(joint->id()).world[0];
    BOOST_CHECK_SMALL(along.x - std::cos(glm::radians(100.0F)), 1e-3F);
    BOOST_CHECK_SMALL(along.y - std::sin(glm::radians(100.0F)), 1e-3F);

    const std::map<std::string, float> values = v3d::editor::scene::values(*joint, glm::vec3(0.0F));
    BOOST_CHECK_EQUAL(values.size(), 7U);
    const flat::Pose pose = v3d::editor::scene::posed(Item::Kind::Joint2D, v3d::editor::scene::pose(*joint), { { "shear.y", 5.0F }, { "rotation.z", 7.0F } })
        .flat.value_or(flat::Pose());
    BOOST_CHECK_EQUAL(pose.own.shear.y, 5.0F);
    BOOST_CHECK_EQUAL(pose.own.rotation, 0.0F);
}

/**
 * A change of the rest or of what is inherited is shown, as one of the joint's own numbers is.
 **/
BOOST_AUTO_TEST_CASE(a_change_of_rest_or_inheritance_is_shown) {
    Chain chain(flat::Inherit::Normal, glm::vec2(2.0F, 1.0F));
    const boost::shared_ptr<flat::Joint>& last = chain.joints.back();
    glm::mat4 was = chain.scene.evaluate().placed(last->id()).world;
    const auto changes = [&](const flat::Pose& pose) {
        last->pose(pose);
        const glm::mat4 now = chain.scene.evaluate().placed(last->id()).world;
        const bool changed = !near(now, was);
        was = now;
        return changed;
    };
    flat::Pose pose = last->pose();
    BOOST_CHECK(!changes(pose));
    pose.rest.shear.x = 30.0F;
    BOOST_CHECK(changes(pose));
    pose.inherit = flat::Inherit::NoScale;
    BOOST_CHECK(changes(pose));
    pose.own.translation.y = 1.0F;
    BOOST_CHECK(changes(pose));
}

BOOST_AUTO_TEST_CASE(a_joint_is_named_in_its_rig_by_its_item_or_a_name_given) {
    flat::Joint joint;
    joint.name("root.001");
    BOOST_CHECK_EQUAL(joint.rigName(), "root.001");
    const std::uint64_t revision = joint.revision();
    joint.givenName("root");
    BOOST_CHECK_GT(joint.revision(), revision);
    BOOST_CHECK_EQUAL(joint.rigName(), "root");
    joint.length(3.0F);
    BOOST_CHECK(joint.tip() == glm::vec3(3.0F, 0.0F, 0.0F));
    for (const flat::Inherit inherit : flat::INHERITS) {
        BOOST_CHECK(flat::inheritNamed(flat::name(inherit)) == inherit);
    }
    BOOST_CHECK(!flat::inheritNamed("all"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
