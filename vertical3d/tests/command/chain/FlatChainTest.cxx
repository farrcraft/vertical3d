/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <vertical3d/src/command/chain/Extend.h>
#include <vertical3d/src/command/chain/Links.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/command/chain/Mirror.h>
#include <vertical3d/src/command/chain/Returns.h>
#include <vertical3d/src/command/chain/Turns.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace chain = v3d::editor::command::chain;
namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::editor::test::look;
using Points = std::vector<glm::vec2>;

/**
 * A puppet with a hand beneath its arm, posed. The arm's slot shows a region, and the body's a mesh
 * bound to the three joints before they were posed.
 **/
struct Posed : v3d::editor::test::Puppet {
    Posed() :
        hand(joint("hand", arm)) {
        body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F } });
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = -30.0F } });
        hand->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        const figure::Tracing strip{ .points = { { 0.0F, -0.25F }, { 0.0F, 0.25F }, { 1.0F, -0.25F }, { 1.0F, 0.25F }, { 2.0F, -0.25F }, { 2.0F, 0.25F } },
            .uvs = { { 0.0F, 0.0F }, { 0.0F, 1.0F }, { 0.5F, 0.0F }, { 0.5F, 1.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F } },
            .triangles = { 0, 2, 3, 0, 3, 1, 2, 4, 5, 2, 5, 3 } };
        const figure::Change::Subject torso{ .scene = scene, .figure = figure, .slot = "body", .region = "torso" };
        done(figure::makeMesh(torso, strip));
        done(figure::bindRegion(torso, { body, arm, hand }));
        pose(arm, 40.0F);
        pose(hand, -25.0F);
    }

    static void pose(const boost::shared_ptr<flat::Joint>& joint, float degrees) {
        flat::Pose posed = joint->pose();
        posed.own.rotation = degrees;
        joint->pose(posed);
    }

    static void done(const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /**
     * The scene in words, with the numbers of each joint to three places.
     **/
    std::string state() const {
        std::ostringstream made;
        made << look(*scene);
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene->items()) {
            if (const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(item)) {
                made << item->name() << " " << std::round(joint->length() * 1000.0F);
                for (const flat::Placement& each : { joint->pose().own, joint->pose().rest }) {
                    for (const float number : { each.translation.x, each.translation.y, each.rotation, each.scale.x, each.scale.y, each.shear.x, each.shear.y }) {
                        made << " " << std::round(number * 1000.0F);
                    }
                }
                made << "\n";
            }
        }
        return made.str();
    }

    /**
     * Check that a change that was made undoes and redoes what it did.
     **/
    template <typename Making>
    void run(const Making& making) const {
        const std::string before = state();
        const chain::Made made = making();
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(made->command, made->said);
        const std::string after = state();
        BOOST_CHECK(after != before);
        made->command->undo();
        BOOST_CHECK_EQUAL(state(), before);
        made->command->redo();
        BOOST_CHECK_EQUAL(state(), after);
    }

    /**
     * Where the engine draws the corners of each slot at the current frame, in the figure's plane.
     **/
    Points drawn() {
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(*scene, *figure);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        std::vector<rig::Part> parts;
        rig::parts((*made)->rig, (*made)->pose(*scene, scene->evaluate()), 0, &parts);
        Points points;
        for (const rig::Part& part : parts) {
            points.insert(points.end(), part.positions.begin(), part.positions.end());
        }
        return points;
    }

    static float apart(const Points& first, const Points& second) {
        BOOST_REQUIRE_EQUAL(first.size(), second.size());
        float most = 0.0F;
        for (std::size_t each = 0; each < first.size(); each++) {
            most = std::max(most, glm::distance(first[each], second[each]));
        }
        return most;
    }

    glm::mat4 world(const boost::shared_ptr<v3d::editor::scene::item::Item>& item) const {
        return scene->evaluate().placed(item->id()).world;
    }

    boost::shared_ptr<flat::Joint> hand;
    v3d::editor::scene::figure::Rigs rigs;
};

/** How far a point may be from where it was and still be there. **/
constexpr float STILL = 5e-5F;

BOOST_AUTO_TEST_SUITE(flat_chain_test)

/**
 * Moving a 2D joint, turning it along its bone or putting one between two moves nothing that is
 * drawn. The region on it and the mesh bound to it stay, and so do the joints beneath it.
 **/
BOOST_FIXTURE_TEST_CASE(what_follows_a_flat_joint_stays_as_it_moves, Posed) {
    const Points shown = drawn();
    const glm::mat4 end = world(hand);
    run([this]() { return chain::displace(scene, { arm }, { .translation = glm::vec3(0.25F, 0.5F, 0.0F), .rotation = glm::vec3(0.0F, 0.0F, 20.0F) }); });
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
    BOOST_CHECK_SMALL(glm::distance(world(hand)[3], end[3]) + glm::distance(world(hand)[0], end[0]), STILL);
    BOOST_CHECK_EQUAL(arm->pose().own.rotation, 40.0F);

    run([this]() { return chain::orient(scene, { body, arm, hand }, {}); });
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
    BOOST_CHECK_SMALL(glm::distance(world(arm) * glm::vec4(arm->tip(), 1.0F), end[3]), STILL);

    run([this]() { return chain::insert(scene, hand); });
    const boost::shared_ptr<flat::Joint> wrist = v3d::editor::scene::item::as<flat::Joint>(scene->parent(hand->id()));
    BOOST_REQUIRE(wrist && wrist != arm);
    BOOST_CHECK(scene->parent(wrist->id()) == arm);
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
    BOOST_CHECK_SMALL(glm::distance(world(hand)[3], end[3]), STILL);

    const auto refused = chain::orient(scene, { arm }, v3d::editor::scene::item::Joint::Axis::Y);
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK_EQUAL(refused.error().reason, "orient joint: arm is a 2D joint, whose bone runs along x");
}

/**
 * A 2D joint that is removed gives its slot and its weights to the one above it. The region stays
 * as it is drawn. The mesh, which is bound to both, has the weights of both on the one that stays.
 **/
BOOST_FIXTURE_TEST_CASE(a_removed_flat_joint_gives_what_followed_it, Posed) {
    pose(arm, 0.0F);
    pose(hand, 0.0F);
    const Points shown = drawn();
    const glm::mat4 end = world(hand);
    run([this]() { return chain::remove(scene, { arm }); });
    BOOST_CHECK(scene->parent(hand->id()) == body);
    BOOST_CHECK_SMALL(glm::distance(world(hand)[3], end[3]), STILL);
    BOOST_CHECK_EQUAL(figure->setup().slots.size(), 2U);
    BOOST_CHECK_EQUAL(figure->setup().slots.front().joint, body->documentId());
    BOOST_CHECK_EQUAL(std::get<flat::Mesh>(figure->setup().attachments.front().shape).binds.size(), 2U);
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
}

/**
 * The image of a 2D chain is mirrored in the figure's plane, with every bone along x. A turn the
 * other way poses it as the image. It stands in the figure whatever is above that, and slots stay.
 **/
BOOST_FIXTURE_TEST_CASE(a_flat_chain_is_mirrored_in_its_plane, Posed) {
    figure->translation(glm::vec3(3.0F, 0.0F, 2.0F));
    arm->name("arm.L");
    hand->name("hand.L");
    flat::Pose bent = hand->pose();
    bent.rest.translation.y = 0.5F;
    hand->pose(bent);
    run([this]() { return chain::mirror(scene, { arm }, chain::Across::X); });
    const auto named = [this](const std::string& name) { return v3d::editor::scene::item::as<flat::Joint>(scene->named(name)); };
    const boost::shared_ptr<flat::Joint> other = named("arm.R");
    const boost::shared_ptr<flat::Joint> tip = named("hand.R");
    BOOST_REQUIRE(other && tip);
    BOOST_CHECK(scene->parent(other->id()) == body);
    BOOST_CHECK(scene->parent(tip->id()) == other);
    BOOST_CHECK_EQUAL(other->rigName(), "arm.R");
    BOOST_CHECK(other->pose().own == flat::Placement());
    BOOST_CHECK_EQUAL(figure->setup().slots.size(), 2U);
    pose(other, -40.0F);
    pose(tip, 25.0F);
    const auto image = [this](const boost::shared_ptr<flat::Joint>& of, const boost::shared_ptr<flat::Joint>& made) {
        const glm::mat4 from = world(of);
        const glm::mat4 to = world(made);
        // the figure's own middle is 3 along x
        const glm::vec3 place(6.0F - from[3].x, from[3].y, from[3].z);
        const glm::vec3 along(-from[0].x, from[0].y, 0.0F);
        const glm::vec3 beside(from[1].x, -from[1].y, 0.0F);
        return glm::distance(place, glm::vec3(to[3])) + glm::distance(along, glm::vec3(to[0])) + glm::distance(beside, glm::vec3(to[1]));
    };
    BOOST_CHECK_SMALL(image(arm, other), STILL);
    BOOST_CHECK_SMALL(image(hand, tip), STILL);

    const chain::Made refused = chain::mirror(scene, { arm }, chain::Across::Z);
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK_EQUAL(refused.error().reason, "mirror joint: arm.L is a 2D joint, which is mirrored across x or y");
}

/**
 * A 2D joint goes beneath another, and a 3D one does not. Its rest pose is its bind pose, so it
 * goes back to the one and is told of the other.
 **/
BOOST_FIXTURE_TEST_CASE(flat_joints_connect_and_return, Posed) {
    const Points shown = drawn();
    run([this]() { return chain::connect(scene, { .joint = hand, .to = body }); });
    BOOST_CHECK(scene->parent(hand->id()) == body);
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
    run([this]() { return chain::toRest(scene, { hand }, true); });
    BOOST_CHECK(arm->pose().own == flat::Placement());
    BOOST_CHECK(hand->pose().own == flat::Placement());
    const chain::Made bound = chain::toBind(scene, { hand }, {}, false);
    BOOST_REQUIRE(!bound.has_value());
    BOOST_CHECK_EQUAL(bound.error().reason, "to bind pose: hand is a 2D joint, whose bind pose is its rest");
}

/**
 * A joint drawn beneath a 2D joint or a figure is 2D, and lies in the figure's plane.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_drawn_in_a_figure_is_flat, Posed) {
    const Points shown = drawn();
    const glm::vec3 place(3.0F, 1.0F, 0.0F);
    run([&]() { return chain::extend(scene, hand, place + glm::vec3(0.0F, 0.0F, 4.0F)); });
    const boost::shared_ptr<flat::Joint> made = v3d::editor::scene::item::as<flat::Joint>(scene->selection().front());
    BOOST_REQUIRE(made);
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world(made)[3]), place), STILL);
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world(hand) * glm::vec4(hand->tip(), 1.0F)), place), STILL);
    BOOST_CHECK_SMALL(apart(drawn(), shown), STILL);
    run([&]() { return chain::extend(scene, figure, place); });
    BOOST_CHECK(scene->parent(scene->selection().front()->id()) == figure);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
