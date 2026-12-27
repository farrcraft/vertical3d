/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Arms.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace weight = v3d::editor::command::weight;
using v3d::brep::weight::brush::Brush;
using v3d::brep::weight::brush::Eye;

/**
 * The strip Arms and its skin, posed, with the strokes over it.
 **/
struct Bench {
    Bench() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        mesh(v3d::editor::test::arms(scene)) {
    }

    weight::Change::Subject subject() const {
        return { .scene = scene, .mesh = mesh };
    }

    /** Paint a stroke, which has to change something. **/
    boost::shared_ptr<weight::Change> paint(const weight::Painting& painting, const std::vector<glm::vec3>& places) const {
        const auto shares = weight::stroked(subject(), painting.brush, places, std::nullopt);
        BOOST_REQUIRE_MESSAGE(shares.has_value(), (shares ? std::string() : shares.error().reason));
        const weight::Change::Made made = weight::paint(subject(), painting, *shares);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(!(*made)->empty(), (*made)->said());
        (*made)->redo();
        return *made;
    }

    /** The weight, in a group, of the point modelled at a place. **/
    float at(float x, float y, const std::string& group) const {
        const std::optional<v3d::brep::Index> place = v3d::brep::weight::groupNamed(*mesh->geometry(), group);
        return place ? v3d::brep::weight::weightOf(*mesh->geometry(), v3d::editor::test::pointAt(*mesh, glm::vec3(x, y, 0.0F)), *place) : -1.0F;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh;
    const Brush half{ .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 0.5F, .strength = 0.5F };
};

BOOST_AUTO_TEST_SUITE(paint_command_test)

/**
 * A stroke reaches a posed mesh where it is shown, and not where it was modelled. The point's
 * weight in the group rises, and its other group gives way. Undo and redo put the weights back.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_paints_a_posed_mesh, Bench) {
    const boost::shared_ptr<weight::Change> painted = paint({ .group = "arm.L", .brush = half }, { { 4.0F, 3.0F, 0.0F } });
    BOOST_CHECK_EQUAL(painted->name(), "paint weights");
    BOOST_CHECK_EQUAL(painted->said(), "painted 1 vertex of Arms in arm.L");
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 1.0F, "arm.L"), 0.0F);
    painted->undo();
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.0F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.R"), 1.0F);
    painted->redo();
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.5F);

    const auto modelled = weight::stroked(subject(), half, { { 4.0F, 0.0F, 0.0F } }, std::nullopt);
    BOOST_REQUIRE(!modelled.has_value());
    BOOST_CHECK_EQUAL(modelled.error().reason, "the stroke reaches no vertex of Arms");
    BOOST_CHECK(!weight::stroked(subject(), half, {}, std::nullopt).has_value());
}

/**
 * A sheet is painted from the side its faces are seen from, and not through its back.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_is_seen_from_one_side, Bench) {
    const auto seen = [this](float side) {
        return weight::stroked(subject(), half, { { 0.0F, 0.0F, 0.0F } }, Eye{ .at = glm::vec3(0.0F, 0.0F, side) }).has_value();
    };
    BOOST_CHECK(seen(5.0F) != seen(-5.0F));
}

/**
 * A mirrored stroke is painted on the other side of the mesh as it was modelled, however it is
 * posed, in the group of that side. The group is added when the mesh does not have it, and undo
 * takes it out again.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_is_mirrored_to_the_other_side, Bench) {
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), "hand.R").has_value());
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), "spine").has_value());
    weight::Painting painting{ .group = "hand.R", .brush = half };
    painting.mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), 2.0F);
    const boost::shared_ptr<weight::Change> painted = paint(painting, { { 4.0F, 3.0F, 0.0F } });
    BOOST_CHECK_EQUAL(painted->said(), "painted 2 vertices of Arms in hand.R and hand.L");
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "hand.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.R"), 0.5F);
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "hand.L"), 0.0F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "hand.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "arm.L"), 0.5F);
    painted->undo();
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "hand.L"), -1.0F);

    // a group with no side takes both ends itself
    painting.group = "spine";
    BOOST_CHECK_EQUAL(paint(painting, { { 4.0F, 3.0F, 0.0F } })->said(), "painted 2 vertices of Arms in spine");
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "spine"), 0.5F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "spine"), 0.5F);
}

/**
 * A mirrored stroke paints the same with the mesh matched beforehand.
 **/
BOOST_FIXTURE_TEST_CASE(a_mirror_may_be_matched_beforehand, Bench) {
    weight::Painting painting{ .group = "arm.L", .brush = half, .whole = false };
    painting.mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), 2.0F);
    const auto shares = weight::stroked(subject(), half, { { 4.0F, 3.0F, 0.0F } }, std::nullopt);
    BOOST_REQUIRE(shares.has_value());
    const auto reflection = v3d::brep::weight::brush::Reflection::of(*mesh->geometry(), *painting.mirror);
    BOOST_REQUIRE(reflection.has_value());
    const weight::Change::Made given = weight::paint(subject(), painting, *shares, &*reflection);
    BOOST_REQUIRE(given.has_value());
    (*given)->redo();
    BOOST_CHECK_EQUAL(at(4.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(0.0F, 0.0F, "arm.R"), 0.5F);
}

/**
 * A locked group keeps its weight while a stroke paints, and a point stays within the limit.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_keeps_locks_and_a_limit, Bench) {
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), "spine").has_value());
    const std::vector<glm::vec3> middle{ { 2.0F, 1.5F, 0.0F } };
    const boost::shared_ptr<weight::Change> locked = paint({ .group = "spine", .brush = half, .locked = { "arm.L" } }, middle);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.R"), 0.0F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "spine"), 0.5F);
    locked->undo();
    const boost::shared_ptr<weight::Change> limited = paint({ .group = "spine", .brush = half, .limit = 2 }, middle);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.L"), 0.5F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "arm.R"), 0.0F);
    BOOST_CHECK_EQUAL(at(2.0F, 0.0F, "spine"), 0.5F);
    limited->undo();

    const auto shares = weight::stroked(subject(), half, middle, std::nullopt);
    BOOST_REQUIRE(shares.has_value());
    const auto refused = [&](const weight::Painting& painting) {
        const weight::Change::Made made = weight::paint(subject(), painting, *shares);
        return made ? std::string() : made.error().reason;
    };
    BOOST_CHECK_EQUAL(refused({ .group = "tail", .brush = half }), "paint weights: Arms has no weight group called tail");
    BOOST_CHECK_EQUAL(refused({ .group = "spine", .brush = half, .locked = { "tail" } }), "paint weights: Arms has no weight group called tail");
    BOOST_CHECK_EQUAL(refused({ .group = "spine", .brush = half, .locked = { "spine" } }), "paint weights: weight group spine is locked");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
