/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/weight/Automatic.h>
#include <api/brep/weight/brush/Brush.h>
#include <vertical3d/src/command/chain/Links.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/command/chain/Mirror.h>
#include <vertical3d/src/command/chain/Turns.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/tests/support/figure/Halves.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace chain = v3d::editor::command::chain;
namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace mesh = v3d::editor::command::figure::mesh;
namespace weight = v3d::editor::command::weight;
using v3d::brep::Index;
using v3d::brep::weight::brush::Brush;

/** How far apart two points of a closed seam may be. **/
constexpr float CLOSED = 1.0e-5F;

/**
 * The two halves of a sleeve, and what an artist does to one of them.
 **/
struct Whole : v3d::editor::test::Halves {
    /** Turn a joint as a pose does. **/
    static void turn(const boost::shared_ptr<flat::Joint>& joint, float degrees) {
        flat::Pose posed = joint->pose();
        posed.own.rotation = degrees;
        joint->pose(posed);
    }

    /**
     * The places in what drawn() gives of the points the two halves have in one place now.
     **/
    std::vector<std::pair<std::size_t, std::size_t>> pairs() {
        const std::vector<glm::vec2> over = drawn("body");
        const std::vector<glm::vec2> under = drawn("arm");
        std::vector<std::pair<std::size_t, std::size_t>> met;
        for (std::size_t one = 0; one < over.size(); one++) {
            for (std::size_t other = 0; other < under.size(); other++) {
                if (glm::distance(over[one], under[other]) < CLOSED) {
                    met.emplace_back(one, other);
                }
            }
        }
        return met;
    }

    /** How far apart such points are now, at the most. **/
    float apart(const std::vector<std::pair<std::size_t, std::size_t>>& met) {
        const std::vector<glm::vec2> over = drawn("body");
        const std::vector<glm::vec2> under = drawn("arm");
        float most = 0.0F;
        for (const auto& [one, other] : met) {
            most = std::max(most, glm::distance(over[one], under[other]));
        }
        return most;
    }

    /** Every weight of both halves, by the joints they follow and by their points. **/
    std::vector<float> weights(const std::vector<boost::shared_ptr<flat::Joint>>& joints) const {
        std::vector<float> all;
        for (const std::string name : { "torso", "wave" }) {
            for (const boost::shared_ptr<flat::Joint>& joint : joints) {
                for (const Index point : every(name)) {
                    all.push_back(on(name, point, joint));
                }
            }
        }
        return all;
    }

    /** What a stroke at one place on one of the halves says it painted. **/
    std::string stroke(const figure::Change::Subject& part, const weight::Painting& painting, const glm::vec2& at) const {
        const auto shares = weight::stroked(target(part), painting.brush, { glm::vec3(at, 0.0F) }, std::nullopt);
        BOOST_REQUIRE_MESSAGE(shares.has_value(), (shares ? std::string() : shares.error().reason));
        return done(weight::paint(target(part), painting, *shares));
    }
};

BOOST_AUTO_TEST_SUITE(figure_whole_test)

/**
 * Two halves of a sleeve have the weights of the whole sleeve, when they are bound with no weights
 * and when their weights are made again by command. A joint reaches each through the other.
 **/
BOOST_FIXTURE_TEST_CASE(halves_are_weighed_as_the_whole, Whole) {
    welded();
    run(figure::makeMesh(subject("arm", "fist"), strip({ -1.0F, -0.5F, 0.0F, 0.5F, 1.0F }, 0.25F)));
    run(figure::bindRegion(subject("arm", "fist"), { body, arm }));
    const auto check = [this]() {
        for (const boost::shared_ptr<flat::Joint>& joint : { body, arm }) {
            for (Index point = 0; point < 6; point++) {
                BOOST_CHECK_SMALL(on("torso", point, joint) - on("fist", point, joint), v3d::brep::weight::SMALLEST_SHARE);
                BOOST_CHECK_SMALL(on("wave", point, joint) - on("fist", point + 4, joint), v3d::brep::weight::SMALLEST_SHARE);
            }
        }
    };
    const auto clear = [this]() {
        for (const boost::shared_ptr<flat::Joint>& joint : { body, arm }) {
            run(figure::weighRegion(torso(), { .points = every("torso"), .joint = joint, .weight = 0.0F, .whole = false }));
            run(figure::weighRegion(wave(), { .points = every("wave"), .joint = joint, .weight = 0.0F, .whole = false }));
        }
    };
    for (const auto& part : { torso(), wave() }) {
        BOOST_TEST_CONTEXT(part.region) {
            clear();
            run(figure::bindRegion(part, {}));
            check();
        }
    }
    run(figure::weighRegion(torso(), { .points = every("torso"), .joint = body, .weight = 1.0F }));
    run(figure::weighRegion(wave(), { .points = every("wave"), .joint = arm, .weight = 1.0F }));
    const float other = on("wave", 2, body);
    BOOST_CHECK_EQUAL(run(mesh::automatic(torso(), { .points = every("torso") })), "weighed 6 points of the mesh torso by joints");
    // the command weighs the mesh it names
    BOOST_CHECK_EQUAL(on("wave", 2, body), other);
    BOOST_CHECK_EQUAL(run(mesh::automatic(wave(), { .points = every("wave") })),
        "weighed 4 points of the mesh wave by joints. Left out 2 points that a weld holds, since torso of the slot body weighs them");
    check();
    BOOST_CHECK_EQUAL(refused(mesh::automatic(wave(), { .points = { 0, 1 } })),
        "weigh by joints: wave is welded to torso of the slot body, which weighs those points instead");
}

/**
 * A bind of either half at a bent pose binds both there, and the seam stays closed. Each keeps the
 * joints it has.
 **/
BOOST_FIXTURE_TEST_CASE(a_bind_of_one_binds_both_at_a_pose, Whole) {
    welded();
    const auto rest = pairs();
    BOOST_REQUIRE_EQUAL(rest.size(), 2U);
    const std::vector<std::pair<figure::Change::Subject, std::string>> binds{ { torso(), "torso. Bound wave of the slot arm" },
        { wave(), "wave. Bound torso of the slot body" } };
    float angle = 30.0F;
    for (const auto& [part, said] : binds) {
        BOOST_TEST_CONTEXT(part.region) {
            turn(arm, angle);
            const std::string name = said.substr(0, said.find('.'));
            BOOST_CHECK_EQUAL(run(figure::bindRegion(part, {})),
                "bound the mesh " + name + " to 2 joints" + said.substr(said.find('.')) + " at the same pose, since a weld joins them");
            for (const float turned : { -60.0F, 0.0F, 45.0F, 110.0F }) {
                turn(arm, turned);
                BOOST_CHECK_SMALL(apart(rest), CLOSED);
            }
            angle = -70.0F;
        }
    }
    run(figure::bindRegion(torso(), { body }));
    BOOST_CHECK_EQUAL(shape("wave").binds.size(), 2U);
}

/**
 * A stroke across the seam gives both halves the same weights whichever is chosen, as one change.
 * Each group is found by its joint. A group that is locked in the one chosen is locked in both.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_crosses_the_seam, Whole) {
    welded();
    const auto rest = pairs();
    const weight::Painting plain{ .group = "body",
        .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Linear, .radius = 0.9F, .strength = 0.5F } };
    const flat::Setup before = figure->setup();
    const std::vector<float> was = weights({ body, arm });
    std::vector<std::vector<float>> painted;
    for (const auto& part : { torso(), wave() }) {
        BOOST_TEST_CONTEXT(part.region) {
            const auto shares = weight::stroked(target(part), plain.brush, { { 1.0F, 0.1F, 0.0F } }, std::nullopt);
            BOOST_REQUIRE(shares.has_value());
            const auto made = weight::paint(target(part), plain, *shares);
            BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
            (*made)->redo();
            BOOST_CHECK_EQUAL((*made)->said(), "painted 4 points of torso and 2 points of wave in body");
            painted.push_back(weights({ body, arm }));
            for (const Index point : { 2U, 3U }) {
                BOOST_CHECK_GT(on("torso", point, body), 0.8F);
                BOOST_CHECK_GT(on("wave", point, body), 0.1F);
            }
            turn(arm, 70.0F);
            BOOST_CHECK_SMALL(apart(rest), CLOSED);
            turn(arm, 0.0F);
            (*made)->undo();
            BOOST_CHECK(figure->setup() == before);
        }
    }
    BOOST_TEST(painted[0] == painted[1], boost::test_tools::per_element());
    BOOST_CHECK(painted[0] != was);

    weight::Painting locked = plain;
    locked.locked = { "arm" };
    for (const auto& part : { torso(), wave() }) {
        stroke(part, locked, { 1.0F, 0.1F });
        BOOST_TEST(weights({ arm }) == (std::vector<float>{ 0.0F, 0.0F, 0.2F, 0.2F, 0.5F, 0.5F, 0.5F, 0.5F, 1.0F, 1.0F, 1.0F, 1.0F }),
            boost::test_tools::tolerance(1.0e-5F) << boost::test_tools::per_element());
    }
}

/**
 * A mesh that the stroke reaches is bound to the joint when it has no group for it. One that gets
 * no weight there is not, and a brush that takes weight away binds nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_binds_what_it_crosses_to, Whole) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", body);
    run(figure::bindRegion(torso(), { body, arm, hand }));
    welded();
    const auto rest = pairs();
    BOOST_REQUIRE_EQUAL(shape("wave").binds.size(), 2U);
    weight::Painting painting{ .group = "hand",
        .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 0.4F, .strength = 0.5F } };
    stroke(torso(), painting, { 0.0F, 0.0F });
    BOOST_CHECK_EQUAL(on("torso", 0, hand), 0.5F);
    BOOST_CHECK_EQUAL(shape("wave").binds.size(), 2U);
    BOOST_CHECK_EQUAL(geometry("wave").groups().size(), 2U);
    painting.brush.kind = Brush::Kind::Remove;
    painting.brush.radius = 0.8F;
    stroke(torso(), painting, { 1.0F, 0.0F });
    BOOST_CHECK_EQUAL(shape("wave").binds.size(), 2U);

    painting.brush.kind = Brush::Kind::Add;
    stroke(torso(), painting, { 1.0F, 0.0F });
    BOOST_REQUIRE_EQUAL(shape("wave").binds.size(), 3U);
    BOOST_CHECK_EQUAL(on("wave", 2, hand), 0.5F);
    turn(hand, 50.0F);
    turn(arm, -40.0F);
    BOOST_CHECK_SMALL(apart(rest), CLOSED);
}

/**
 * A mirrored stroke paints the other side of a weld, in the groups of the other side's joints.
 **/
BOOST_FIXTURE_TEST_CASE(a_mirrored_stroke_crosses_the_seam, Whole) {
    welded();
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{ { "body", "side.L" }, { "arm", "side.R" } }) {
        for (const auto& part : { torso(), wave() }) {
            done(weight::renameGroup(target(part), { .group = from, .name = to }));
        }
    }
    std::vector<std::vector<float>> painted;
    for (const auto& part : { torso(), wave() }) {
        weight::Painting painting{ .group = "side.R",
            .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 0.4F, .strength = 0.5F } };
        // the plane stands at the seam, in the space of the mesh that is painted
        painting.mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), part.region == "torso" ? 1.0F : 0.0F);
        const auto shares = weight::stroked(target(part), painting.brush, { { 0.5F, 0.0F, 0.0F } }, std::nullopt);
        BOOST_REQUIRE(shares.has_value());
        const auto made = weight::paint(target(part), painting, *shares);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
        BOOST_CHECK_EQUAL((*made)->said(), "painted 2 points of torso and 2 points of wave in side.R and side.L");
        // the groups of both sides are painted, so the two are scaled alike
        BOOST_CHECK_CLOSE(on("torso", 2, arm), 0.7F / 1.5F, 0.01F);
        BOOST_CHECK_CLOSE(on("wave", 2, body), 0.5F / 1.5F, 0.01F);
        painted.push_back(weights({ body, arm }));
        (*made)->undo();
    }
    BOOST_TEST(painted[0] == painted[1], boost::test_tools::per_element());
}

/**
 * The seam is closed after each command that changes the joints, whatever pose it is done at, and
 * in the poses that follow.
 *
 * Passes before the change: all but the removal keep the weights and the binds of both halves.
 **/
BOOST_FIXTURE_TEST_CASE(the_seam_is_closed_as_joints_change, Whole) {
    const boost::shared_ptr<flat::Joint> hand = joint("hand", arm);
    hand->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
    welded();
    const auto rest = pairs();
    turn(arm, 40.0F);
    turn(body, 10.0F);
    const std::vector<std::pair<std::string, std::function<chain::Made()>>> steps{
        { "insert", [&]() { return chain::insert(scene, arm); } },
        { "mirror", [&]() { return chain::mirror(scene, { arm }, chain::Across::Y); } },
        { "connect", [&]() { return chain::connect(scene, { .joint = hand, .to = body }); } },
        { "move", [&]() { return chain::displace(scene, { arm }, { .translation = glm::vec3(0.1F, 0.2F, 0.0F), .rotation = glm::vec3(0.0F, 0.0F, 15.0F) }); } } };
    for (const auto& [name, step] : steps) {
        BOOST_TEST_CONTEXT(name) {
            const chain::Made made = step();
            BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
            BOOST_REQUIRE(made->command);
            BOOST_CHECK_SMALL(apart(rest), CLOSED);
            for (const float turned : { -50.0F, 75.0F, 40.0F }) {
                turn(arm, turned);
                BOOST_CHECK_SMALL(apart(rest), CLOSED);
            }
        }
    }
}

/**
 * A joint is removed at a bent pose, and only one half is bound to the joint above it. The other is
 * bound to that as the first is, so the two stay together.
 **/
BOOST_FIXTURE_TEST_CASE(the_seam_is_closed_as_a_joint_goes, Whole) {
    run(figure::weighRegion(torso(), { .points = { 4, 5 }, .joint = arm, .weight = 1.0F }));
    welded();
    const auto rest = pairs();
    BOOST_REQUIRE_EQUAL(rest.size(), 2U);
    BOOST_REQUIRE_EQUAL(shape("wave").binds.size(), 1U);
    turn(arm, 40.0F);
    const flat::Setup before = figure->setup();
    const chain::Made made = chain::remove(scene, { arm });
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    const flat::Setup after = figure->setup();
    for (const float turned : { 0.0F, 35.0F }) {
        turn(body, turned);
        BOOST_CHECK_SMALL(apart(rest), CLOSED);
    }
    made->command->undo();
    BOOST_CHECK(figure->setup() == before);
    made->command->redo();
    BOOST_CHECK(figure->setup() == after);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
