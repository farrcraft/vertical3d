/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <vertical3d/src/command/constraint/Make.h>
#include <vertical3d/src/command/constraint/Ready.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/constraint/Reach.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::constraint {
namespace {

using v3d::editor::test::Reach;
using v3d::editor::test::look;

constexpr float NEAR = 1e-4F;

struct Bench final {
    Bench() :
        scene(boost::make_shared<scene::Scene>()),
        arm(scene),
        tray(arm.group("Tray", { .position = glm::vec3(1.0F, -1.0F, 2.0F), .rotation = Reach::turn(25.0F), .scale = glm::vec3(2.0F, 1.0F, 3.0F) })),
        spoon(arm.group("Spoon", { .position = glm::vec3(0.5F, 0.25F, 0.0F), .rotation = Reach::turn(80.0F) })) {
        // an item whose parent is stretched is sheared
        BOOST_REQUIRE(scene->parent(spoon->id(), tray->id()));
    }

    Ready made(const Wanted& wanted) const {
        std::expected<Ready, v3d::type::Failure> ready = make(scene, wanted);
        BOOST_REQUIRE_MESSAGE(ready.has_value(), (ready.has_value() ? std::string() : ready.error().reason));
        return *ready;
    }

    std::string refused(const Wanted& wanted) const {
        const std::string before = look(*scene);
        const std::expected<Ready, v3d::type::Failure> ready = make(scene, wanted);
        BOOST_CHECK_EQUAL(look(*scene), before);
        return ready ? std::string() : ready.error().reason;
    }

    /** How far the way an item's axis points is from the way to its target. **/
    float off(const boost::shared_ptr<scene::item::Item>& item, const glm::vec3& axis) const {
        const glm::mat4 world = arm.world(item);
        const glm::vec3 way = glm::normalize(glm::vec3(arm.world(arm.goal)[3] - world[3]));
        return glm::distance(glm::normalize(glm::vec3(world * glm::vec4(axis, 0.0F))), way);
    }

    boost::shared_ptr<scene::Scene> scene;
    Reach arm;
    boost::shared_ptr<scene::item::Item> tray;
    boost::shared_ptr<scene::item::Item> spoon;
};

/**
 * Each kind leaves its items where they stand, whatever the turn and the scale of their target, and
 * they follow it from there. All of it is one change, which undo takes back.
 **/
BOOST_AUTO_TEST_CASE(constraint_made_in_place_test) {
    const std::vector<glm::vec3> scales = { glm::vec3(1.0F), glm::vec3(2.0F, 0.5F, 3.0F), glm::vec3(-1.0F, 1.0F, 1.0F), glm::vec3(-2.0F, -0.5F, -1.0F) };
    for (const Follow follow : { Follow::Aim, Follow::Parent, Follow::Point }) {
        for (const glm::vec3& scale : scales) {
            BOOST_TEST_CONTEXT(static_cast<int>(follow) << " " << scale.x << " " << scale.y << " " << scale.z) {
                const Bench bench;
                bench.arm.goal->scale(scale);
                const scene::Items items = { bench.arm.cup, bench.spoon };
                const std::vector<glm::mat4> stood = { bench.arm.world(items[0]), bench.arm.world(items[1]) };
                const std::string before = look(*bench.scene);
                const Ready ready = bench.made({ .follow = follow, .items = items, .target = bench.arm.goal });
                ready.command->redo();
                BOOST_CHECK_EQUAL(bench.scene->constraints().constraints().size(), 2U);
                for (std::size_t at = 0; at < items.size(); at++) {
                    BOOST_CHECK_SMALL(Reach::apart(bench.arm.world(items[at]), stood[at]), NEAR);
                }
                bench.arm.goal->translation(bench.arm.goal->translation() + glm::vec3(0.5F, 1.0F, 0.0F));
                for (std::size_t at = 0; at < items.size(); at++) {
                    BOOST_CHECK_GT(Reach::apart(bench.arm.world(items[at]), stood[at]), 0.05F);
                }
                ready.command->undo();
                BOOST_CHECK_EQUAL(look(*bench.scene), before);
            }
        }
    }
}

/**
 * With snap an item takes its target's place, a point only its position, and an aim points the
 * item's own axis at it.
 **/
BOOST_AUTO_TEST_CASE(constraint_made_with_snap_test) {
    const Bench bench;
    const Reach& arm = bench.arm;
    const glm::mat4 cup = arm.world(arm.cup);
    const auto follow = [&](Follow kind, const boost::shared_ptr<scene::item::Item>& item) {
        const Ready ready = bench.made({ .follow = kind, .items = { item }, .target = arm.goal, .snap = true });
        ready.command->redo();
        return ready.command;
    };
    const boost::shared_ptr<Command> parent = follow(Follow::Parent, arm.cup);
    BOOST_CHECK_SMALL(Reach::apart(arm.world(arm.cup), arm.world(arm.goal)), NEAR);
    parent->undo();
    const boost::shared_ptr<Command> point = follow(Follow::Point, arm.cup);
    BOOST_CHECK_EQUAL(bench.scene->constraints().constraints().front().name, "Point");
    glm::mat4 moved = cup;
    moved[3] = arm.world(arm.goal)[3];
    BOOST_CHECK_SMALL(Reach::apart(arm.world(arm.cup), moved), NEAR);
    point->undo();
    const boost::shared_ptr<scene::item::Camera> camera = boost::make_shared<scene::item::Camera>();
    bench.scene->add(camera);
    follow(Follow::Aim, camera);
    BOOST_CHECK_SMALL(bench.off(camera, glm::vec3(0.0F, 0.0F, -1.0F)), NEAR);
    follow(Follow::Aim, arm.upper);
    BOOST_CHECK_SMALL(bench.off(arm.upper, arm.upper->tip()), NEAR);
}

/**
 * An ik leaves its chain where it is by following a new group at the chain's end, beneath the
 * target. With snap, or when the end is on the target, it follows the target itself. The joints
 * can be given in any order.
 **/
BOOST_AUTO_TEST_CASE(constraint_made_over_a_chain_test) {
    const Bench bench;
    const Reach& arm = bench.arm;
    const Wanted wanted{ .follow = Follow::Ik, .items = { arm.fore, arm.upper }, .target = arm.goal };
    const glm::mat4 stood = arm.world(arm.hand);
    const glm::vec3 end = arm.end();
    const std::string before = look(*bench.scene);
    const Ready ready = bench.made(wanted);
    BOOST_CHECK_EQUAL(ready.said, "added the constraint IK, which follows the new group IK Target beneath Goal");
    ready.command->redo();
    const boost::shared_ptr<scene::item::Item> handle = bench.scene->named("IK Target");
    BOOST_REQUIRE(handle);
    BOOST_CHECK(bench.scene->parent(handle->id()) == arm.goal);
    const scene::constraint::Constraint ik = bench.scene->constraints().constraints().front();
    BOOST_CHECK_EQUAL(ik.target, handle->documentId());
    BOOST_CHECK((ik.items == std::vector<std::int64_t>{ arm.upper->documentId(), arm.fore->documentId() }));
    BOOST_CHECK_SMALL(Reach::apart(arm.world(arm.hand), stood), 1e-3F);
    const glm::vec3 step(-0.25F, 0.5F, 0.0F);
    arm.goal->translation(arm.goal->translation() + step);
    BOOST_CHECK_SMALL(glm::distance(arm.end(), end + step), 1e-3F);
    arm.goal->translation(arm.goal->translation() - step);
    ready.command->undo();
    BOOST_CHECK_EQUAL(look(*bench.scene), before);

    Wanted snapped = wanted;
    snapped.snap = true;
    const Ready onto = bench.made(snapped);
    onto.command->redo();
    BOOST_CHECK_EQUAL(bench.scene->constraints().constraints().front().target, arm.goal->documentId());
    BOOST_CHECK_SMALL(glm::distance(arm.end(), arm.goal->translation()), 1e-3F);
    onto.command->undo();

    arm.goal->translation(end);
    const Ready there = bench.made(wanted);
    there.command->redo();
    BOOST_CHECK_EQUAL(bench.scene->constraints().constraints().front().target, arm.goal->documentId());
    BOOST_CHECK(!bench.scene->named("IK Target.001"));
}

/**
 * What cannot be made says why, names the items, and leaves the scene and its ids alone.
 **/
BOOST_AUTO_TEST_CASE(constraint_made_refused_test) {
    const Bench bench;
    const Reach& arm = bench.arm;
    const std::int64_t next = bench.scene->nextDocumentId();
    BOOST_CHECK_EQUAL(bench.refused({ .target = arm.goal }), "add constraint: an item to pose is given");
    BOOST_CHECK_EQUAL(bench.refused({ .items = { arm.cup } }), "add constraint: a target is given for the items to follow");
    BOOST_CHECK_EQUAL(bench.refused({ .follow = Follow::Ik, .items = { arm.cup }, .target = arm.goal }),
        "add constraint: IK bends a chain of joints, and Cup is not a joint");
    BOOST_CHECK(bench.refused({ .follow = Follow::Ik, .items = { arm.upper, arm.fore }, .target = arm.hand }).starts_with("add constraint: IK"));
    BOOST_CHECK(bench.refused({ .items = { arm.upper }, .target = arm.hand }).starts_with("add constraint: Parent"));
    arm.goal->scale(glm::vec3(0.0F));
    BOOST_CHECK_EQUAL(bench.refused({ .items = { arm.cup }, .target = arm.goal }),
        "add constraint: Goal is scaled to nothing, so nothing can be measured from it");
    BOOST_CHECK_EQUAL(bench.refused({ .follow = Follow::Ik, .items = { arm.upper, arm.fore }, .target = arm.goal }),
        "add constraint: Goal is scaled to nothing, so nothing can be measured from it");
    BOOST_CHECK_EQUAL(bench.scene->nextDocumentId(), next);
}

};  // namespace
};  // namespace v3d::editor::command::constraint
