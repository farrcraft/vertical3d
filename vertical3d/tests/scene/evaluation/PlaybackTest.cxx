/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Curve;
using v3d::editor::document::Document;
using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::evaluation::Shape;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::item::Light;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;

constexpr int LAST = 12;

using Found = std::set<std::string>;

/**
 * A line from one value at frame 1 to another at the last frame.
 **/
Curve line(float from, float to);

/**
 * Where an evaluation puts every item, and every point of every mesh, as bits.
 **/
std::vector<std::uint32_t> bits(const Scene& scene, const Evaluation& evaluation);

/**
 * What a scene shows at a frame, found by an evaluator that has kept nothing.
 **/
Evaluation scratch(const Scene& scene, float frame);

/**
 * A document with a keyed group, a deformed cube beneath it whose deformer is keyed, and a light
 * apart from them that is not.
 **/
struct Shot {
    Shot() :
        document(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_evaluation_playback"),
        scene(*document.scene()) {
        v3d::editor::test::deformable(&scene);
        for (const boost::shared_ptr<Item>& item : std::vector<boost::shared_ptr<Item>>{ group, cube, light }) {
            scene.add(item);
        }
        BOOST_REQUIRE(scene.parent(cube->id(), group->id()));
        BOOST_REQUIRE(scene.deformers(cube->id(), v3d::editor::test::offset(100, 2.0F)));
        scene.nextDocumentId(200);
        BOOST_REQUIRE(scene.curve(group->id(), "translation.x", line(0.0F, 10.0F)));
        BOOST_REQUIRE(scene.curve(cube->id(), Stack::path(100, "x"), line(0.0F, 5.0F)));
    }

    /**
     * Hold every frame of the range, played once and then again, to an evaluation from scratch.
     **/
    void check(const std::string& after) const {
        for (const int pass : { 1, 2 }) {
            for (int frame = 1; frame <= LAST; ++frame) {
                const float at = static_cast<float>(frame);
                BOOST_TEST(bits(scene, scene.evaluate(at)) == bits(scene, scratch(scene, at)), after << ", pass " << pass << ", frame " << frame);
            }
        }
        BOOST_TEST(scene.keptFrames().size() == static_cast<std::size_t>(LAST), after);
    }

    Document document;
    Scene& scene;
    boost::shared_ptr<Item> group = boost::make_shared<Group>();
    boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Item> light = boost::make_shared<Light>();
};

/**
 * An evaluator with the items of a shot: a keyed group, a deformed cube beneath it whose deformer
 * is keyed, and a light with neither.
 **/
struct Reel {
    Reel() {
        cube->deformers(v3d::editor::test::offset(7, 2.0F));
        evaluator.add(*group);
        evaluator.add(*cube);
        evaluator.add(*light);
        BOOST_REQUIRE(evaluator.parent(cube->id(), group->id()).has_value());
        evaluator.curves(group->id(), { { "translation.x", line(0.0F, 10.0F) } });
        evaluator.curves(cube->id(), { { Stack::path(7, "x"), line(0.0F, 5.0F) } });
    }

    /**
     * Evaluate a frame without the pending edits.
     *
     * @return what it computed, each as the item's place among the three and the result
     **/
    Found play(float frame) {
        last = evaluator.evaluate(frame, Evaluator::Edits::LeftOut);
        Found found;
        for (const v3d::editor::scene::graph::Name& name : evaluator.computed()) {
            found.insert(std::to_string(name.item - group->id()) + " " + name.value);
        }
        return found;
    }

    boost::shared_ptr<Item> group = boost::make_shared<Group>();
    boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Item> light = boost::make_shared<Light>();
    Evaluator evaluator;
    Evaluation last;
};

/**
 **/
Curve line(float from, float to) {
    return Curve({ { .frame = 1.0F, .value = from, .interpolation = Curve::Interpolation::Linear }, { .frame = static_cast<float>(LAST), .value = to } });
}

/**
 **/
std::vector<std::uint32_t> bits(const Scene& scene, const Evaluation& evaluation) {
    std::vector<std::uint32_t> found;
    const auto take = [&found](float value) { found.push_back(std::bit_cast<std::uint32_t>(value)); };
    for (const boost::shared_ptr<Item>& item : scene.items()) {
        const glm::mat4 world = evaluation.placed(item->id()).world;
        for (int i = 0; i < 16; ++i) {
            take(world[i / 4][i % 4]);
        }
        take(evaluation.pose(*item).emission.intensity);
        if (const boost::shared_ptr<Mesh> mesh = v3d::editor::scene::item::as<Mesh>(item)) {
            const boost::shared_ptr<const v3d::brep::BRep> shape = evaluation.shape(*mesh).geometry;
            for (v3d::brep::Index vertex = 0; vertex < shape->vertexCount(); ++vertex) {
                const glm::vec3 point = shape->vertex(vertex)->point();
                take(point.x);
                take(point.y);
                take(point.z);
            }
        }
    }
    return found;
}

/**
 **/
Evaluation scratch(const Scene& scene, float frame) {
    Evaluator evaluator;
    for (const boost::shared_ptr<Item>& item : scene.items()) {
        evaluator.add(*item);
        evaluator.curves(item->id(), scene.curves(item->id()));
    }
    for (const boost::shared_ptr<Item>& item : scene.items()) {
        if (const boost::shared_ptr<Item> above = scene.parent(item->id())) {
            BOOST_REQUIRE(evaluator.parent(item->id(), above->id()).has_value());
        }
    }
    return evaluator.evaluate(frame, Evaluator::Edits::LeftOut);
}

BOOST_AUTO_TEST_SUITE(evaluation_playback_test)

/**
 * A range played again computes nothing, and an item no curve reaches is computed once.
 **/
BOOST_FIXTURE_TEST_CASE(a_range_played_again_computes_nothing, Reel) {
    BOOST_TEST(play(1.0F).contains("2 placed"));
    for (int frame = 2; frame <= LAST; ++frame) {
        BOOST_TEST(play(static_cast<float>(frame)) == Found({ "0 pose", "0 placed", "1 placed", "1 stack", "1 shape" }), boost::test_tools::per_element());
    }
    for (int frame = LAST; frame >= 1; --frame) {
        BOOST_TEST(play(static_cast<float>(frame)).empty());
    }
    BOOST_TEST(evaluator.frames().size() == static_cast<std::size_t>(LAST));
}

/**
 * An edit drops what is made from it at every kept frame, and nothing else.
 **/
BOOST_FIXTURE_TEST_CASE(an_edit_drops_what_depends_on_it, Reel) {
    const auto both = [this](const Found& expected) {
        BOOST_TEST(play(3.0F) == expected, boost::test_tools::per_element());
        BOOST_TEST(play(8.0F) == expected, boost::test_tools::per_element());
    };
    play(3.0F);
    play(8.0F);
    evaluator.curves(group->id(), { { "translation.x", line(0.0F, 20.0F) } });
    both({ "0 pose", "0 placed", "1 placed" });
    evaluator.curves(cube->id(), { { Stack::path(7, "x"), line(0.0F, 6.0F) } });
    both({ "1 stack", "1 shape" });

    // the same curves again are no change
    evaluator.curves(cube->id(), { { Stack::path(7, "x"), line(0.0F, 6.0F) } });
    both({});

    // an item no curve reaches is computed once, for every frame
    light->translation(glm::vec3(1.0F));
    evaluator.update(*light, {});
    BOOST_TEST(evaluator.frames().size() == 2U);
    BOOST_TEST(play(3.0F) == Found({ "2 pose", "2 placed" }), boost::test_tools::per_element());
    BOOST_TEST(play(8.0F).empty());

    // a value beside the one a curve drives shows at every frame
    group->translation(glm::vec3(0.0F, 4.0F, 0.0F));
    evaluator.update(*group, {});
    BOOST_TEST(evaluator.frames().empty());
    both({ "0 pose", "0 placed", "1 placed" });

    // an item taken out leaves the other items' results
    evaluator.remove(cube->id());
    BOOST_TEST(evaluator.frames().size() == 2U);
    both({});
}

/**
 * A pending edit shows in the evaluations that ask for edits, and drops nothing the others kept.
 **/
BOOST_FIXTURE_TEST_CASE(a_pending_edit_drops_nothing, Reel) {
    play(3.0F);
    play(8.0F);
    const auto shown = [this] { return evaluator.evaluate(3.0F).placed(cube->id()).world[3].x; };
    const float kept = shown();
    BOOST_TEST(evaluator.computed().empty());

    group->translation(glm::vec3(7.0F, 0.0F, 0.0F));
    evaluator.update(*group, { "translation.x" });
    BOOST_TEST(shown() == 7.0F);
    BOOST_TEST(evaluator.computed().size() == 3U);
    // it is found again as any result is
    shown();
    BOOST_TEST(evaluator.computed().empty());
    BOOST_TEST(play(3.0F).empty());
    BOOST_TEST(last.placed(cube->id()).world[3].x == kept);
    BOOST_TEST(play(8.0F).empty());

    // so does one of a deformer's number
    Stack stack = cube->deformers();
    stack.set(Stack::path(7, "x"), 9.0F);
    cube->deformers(stack);
    evaluator.update(*cube, { Stack::path(7, "x") });
    const float held = cube->geometry()->vertex(0)->point().x;
    BOOST_TEST(evaluator.evaluate(3.0F).shape(*cube).geometry->vertex(0)->point().x == held + 9.0F);
    BOOST_TEST(play(3.0F).empty());
    BOOST_TEST(play(8.0F).empty());

    // once neither is pending, both kinds of evaluation show the curves
    evaluator.update(*group, {});
    evaluator.update(*cube, {});
    BOOST_TEST(shown() == kept);
    BOOST_TEST(evaluator.computed().empty());

    // and with its curve gone, the item shows the value the edit left
    evaluator.curves(group->id(), {});
    BOOST_TEST(shown() == 7.0F);
}

/**
 * A kept shape is handed on with the revision it had, so a reader that goes from one frame to
 * another and back can tell it from the other's.
 **/
BOOST_FIXTURE_TEST_CASE(a_kept_shape_keeps_its_revision, Reel) {
    play(3.0F);
    const Shape first = last.shape(*cube);
    play(8.0F);
    const Shape second = last.shape(*cube);
    BOOST_TEST(first.revision != second.revision);
    play(3.0F);
    BOOST_CHECK(last.shape(*cube).geometry == first.geometry);
    BOOST_TEST(last.shape(*cube).revision == first.revision);

    // a shape no reader has seen has another
    evaluator.curves(cube->id(), { { Stack::path(7, "x"), line(1.0F, 6.0F) } });
    play(3.0F);
    BOOST_TEST(last.shape(*cube).revision > second.revision);
}

/**
 * The results kept take no more than the bound, but for the latest evaluation's, and the frames
 * shown longest ago go first.
 **/
BOOST_FIXTURE_TEST_CASE(the_bound_holds, Reel) {
    play(1.0F);
    const std::size_t frame = evaluator.bytes();
    // a shape is counted with the geometry it holds
    BOOST_TEST(frame > cube->geometry()->vertexCount() * sizeof(glm::vec3));
    evaluator.bound(frame * 3);
    for (int each = 2; each <= LAST; ++each) {
        play(static_cast<float>(each));
        BOOST_TEST(evaluator.bytes() <= frame * 3);
    }
    BOOST_TEST(evaluator.frames() == std::vector<float>({ 10.0F, 11.0F, 12.0F }), boost::test_tools::per_element());

    // a frame shown again is the one used last
    play(10.0F);
    play(4.0F);
    BOOST_TEST(evaluator.frames() == std::vector<float>({ 4.0F, 10.0F, 12.0F }), boost::test_tools::per_element());

    // a bound below one frame keeps the latest alone
    evaluator.bound(1);
    BOOST_TEST(evaluator.bytes() == 0U);
    play(5.0F);
    play(6.0F);
    BOOST_TEST(evaluator.bytes() == frame);
    BOOST_TEST(play(6.0F).empty());
}

/**
 * Playback from what is kept shows what an evaluation from scratch does, after each kind of edit,
 * its undo and its redo.
 **/
BOOST_FIXTURE_TEST_CASE(kept_frames_equal_evaluation_from_scratch, Shot) {
    check("at first");
    const std::vector<std::pair<std::string, std::function<bool()>>> edits = {
        { "a move of the group", [this] { return document.place({ group }, { .translation = glm::vec3(1.0F, 2.0F, 3.0F) }).has_value(); } },
        { "a move of the light", [this] { return document.place({ light }, { .translation = glm::vec3(4.0F, 0.0F, 0.0F) }).has_value(); } },
        { "a key", [this] { return document.key({ group }, 5).has_value(); } },
        { "a key moved", [this] { return document.moveKeys({ { .item = group->id(), .frame = 5.0F } }, 2).has_value(); } },
        { "a curve reshaped", [this] { return document.reshape(cube->id(), Stack::path(100, "x"), line(3.0F, -3.0F)).has_value(); } },
        { "a deformer added", [this] { return document.deform(v3d::editor::command::Deform::add(document.scene(), cube, "turn", "Turn")).has_value(); } },
        { "a deformer moved", [this] {
            return document.deform(v3d::editor::command::Deform::reorder({ .scene = document.scene(), .mesh = cube, .deformer = "Turn" }, 0)).has_value();
        } },
        { "a deformer switched off", [this] {
            return document.deform(v3d::editor::command::Deform::enable({ .scene = document.scene(), .mesh = cube, .deformer = "Turn" }, false)).has_value();
        } },
        { "another parent", [this] { return document.reparent(light, group).has_value(); } },
        { "a rotation order", [this] {
            return document.reorder({ cube }, Item::Order::ZXY, v3d::editor::command::Reorder::Keep::Angles).has_value();
        } },
        { "a copy", [this] { return document.duplicate({ cube }).has_value(); } },
        { "a removal", [this] { return document.remove({ light }).has_value(); } },
    };
    for (const auto& [name, edit] : edits) {
        BOOST_REQUIRE_MESSAGE(edit(), name);
        check(name);
        BOOST_REQUIRE(document.undo().has_value());
        check(name + ", undone");
        BOOST_REQUIRE(document.redo().has_value());
        check(name + ", redone");
    }

    // an edit of the points a mesh holds, made in place
    cube->geometry()->vertex(0)->point(glm::vec3(5.0F));
    cube->geometry()->touch();
    check("a point moved");
}

/**
 * The scene says which frames are kept as it is now, with the edits it has not evaluated yet.
 **/
BOOST_FIXTURE_TEST_CASE(the_scene_names_its_kept_frames, Shot) {
    BOOST_TEST(scene.keptFrames().empty());
    std::ignore = scene.evaluate(2.0F);
    std::ignore = scene.evaluate(5.0F);
    scene.frame(3);
    std::ignore = scene.evaluate();
    BOOST_TEST(scene.keptFrames() == std::vector<float>({ 2.0F, 3.0F, 5.0F }), boost::test_tools::per_element());

    // an edit pending on the current frame leaves the others
    group->translation(glm::vec3(9.0F, 0.0F, 0.0F));
    BOOST_TEST(scene.evaluate().placed(group->id()).world[3].x == 9.0F);
    BOOST_TEST(scene.keptFrames().size() == 3U);

    // one that shows at every frame drops them, before anything is evaluated
    group->translation(glm::vec3(9.0F, 1.0F, 0.0F));
    BOOST_TEST(scene.keptFrames().empty());

    // with no curve there is nothing to keep
    std::ignore = scene.evaluate(2.0F);
    BOOST_REQUIRE(scene.curve(group->id(), "translation.x", Curve()));
    BOOST_REQUIRE(scene.curve(cube->id(), Stack::path(100, "x"), Curve()));
    std::ignore = scene.evaluate(2.0F);
    BOOST_TEST(scene.keptFrames().empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
