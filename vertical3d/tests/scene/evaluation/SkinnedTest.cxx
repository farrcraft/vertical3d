/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/support/Evaluations.h>
#include <vertical3d/tests/support/Limb.h>

#include <chrono>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace command = v3d::editor::command;
using v3d::animation::Curve;
using v3d::editor::document::Document;
using v3d::editor::scene::deform::Skinning;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::Scene;
using v3d::editor::scene::Timeline;
using v3d::editor::test::bits;
using v3d::editor::test::Limb;
using v3d::editor::test::scratch;

constexpr int LAST = 12;

/**
 * A document with an arm of joints and the sleeve they bend. The shoulder and the elbow are keyed
 * over the range, and nothing else is.
 **/
struct Shot {
    Shot() :
        document(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_evaluation_skinned"),
        limb(document.scene()),
        scene(*document.scene()) {
        Timeline timeline = scene.timeline();
        timeline.start = 1;
        timeline.end = LAST;
        scene.timeline(timeline);
        turn(*limb.shoulder, 40.0F);
        turn(*limb.elbow, 90.0F);
    }

    /** Turn a joint about z, from its rest at the first frame to an angle at the last. **/
    void turn(const v3d::editor::scene::item::Item& joint, float to) {
        BOOST_REQUIRE(scene.curve(joint.id(), "rotation.z", Curve({ { .frame = 1.0F, .value = 0.0F }, { .frame = static_cast<float>(LAST), .value = to } })));
    }

    /** The one skin of the sleeve. **/
    command::Deform::Subject sleeve() const {
        return { .scene = document.scene(), .mesh = limb.sleeve };
    }

    /** Paint the middle of the sleeve into the wrist's group, where the current frame shows it. **/
    command::weight::Change::Made painted() const {
        const command::weight::Change::Subject subject{ .scene = document.scene(), .mesh = limb.sleeve };
        const v3d::brep::weight::brush::Brush brush{ .radius = 1.5F, .strength = 1.0F };
        const std::vector<glm::vec3> points = limb.points();
        const auto shares = command::weight::stroked(subject, brush, { points[points.size() / 2] }, std::nullopt);
        BOOST_REQUIRE(shares.has_value());
        return command::weight::paint(subject, { .group = "wrist.L", .brush = brush }, *shares);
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
    Limb limb;
    Scene& scene;
};

/**
 * Collect what an evaluator has begun until nothing is left.
 **/
bool settle(Evaluator* evaluator) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (evaluator->begun() > 0) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        evaluator->collect();
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(evaluation_skinned_test)

/**
 * A skinned mesh played from the frames kept is, to the bit, what an evaluation from scratch gives.
 * It is so after an edit of a joint, of the joint's rest, of the weights and of the skin, and after
 * the undo and the redo of each.
 *
 * Covers the base: 0925f5ef5 evaluates on many threads. Checked by having deform::Skin::apply() move
 * nothing on any thread but the first that called it, which fails this case.
 **/
BOOST_FIXTURE_TEST_CASE(a_kept_skin_equals_one_from_scratch, Shot) {
    BOOST_REQUIRE(bits(scene, scene.evaluate(1.0F)) != bits(scene, scene.evaluate(7.0F)));
    check("at first");
    const std::vector<std::pair<std::string, std::function<bool()>>> edits = {
        { "a move of the joint above", [this] { return document.place({ limb.spine }, { .translation = glm::vec3(1.0F, 2.0F, 3.0F) }).has_value(); } },
        { "a key on a joint", [this] { return document.key({ limb.wrist }, 5).has_value(); } },
        { "a joint's curve reshaped", [this] {
            return document.reshape(limb.elbow->id(), "rotation.z", Curve({ { .frame = 1.0F, .value = -30.0F }, { .frame = 9.0F, .value = 50.0F } })).has_value();
        } },
        { "a new rest", [this] { return document.rest({ limb.shoulder }, command::Rest::Keep::Motion).has_value(); } },
        { "a stroke of the brush", [this] { return document.weigh(painted()).has_value(); } },
        { "dual quaternions", [this] { return document.deform(command::skin::Change::blend(sleeve(), Skinning::Method::DualQuaternion)).has_value(); } },
        { "a new bind", [this] { return document.deform(command::skin::Change::bind(sleeve(), { limb.shoulder, limb.elbow, limb.wrist })).has_value(); } },
        { "a group with no joint", [this] { return document.deform(command::skin::Change::map(sleeve(), "elbow.L", {})).has_value(); } },
        { "a joint removed", [this] { return document.remove({ limb.wrist }).has_value(); } },
    };
    for (const auto& [name, edit] : edits) {
        BOOST_REQUIRE_MESSAGE(edit(), name);
        check(name);
        BOOST_REQUIRE(document.undo().has_value());
        check(name + ", undone");
        BOOST_REQUIRE(document.redo().has_value());
        check(name + ", redone");
    }
}

/**
 * Any number of threads bends a skinned mesh as one does, to the bit, whether a frame is asked for
 * or is found ahead of playback and kept.
 *
 * Covers the base: 0925f5ef5 evaluates on many threads. Checked by having deform::Skin::apply() move
 * nothing on any thread but the first that called it, which fails this case for each number of
 * threads above none.
 **/
BOOST_FIXTURE_TEST_CASE(any_number_of_threads_bends_a_skin_alike, Shot) {
    for (const std::size_t threads : { 0U, 1U, 3U, 8U }) {
        BOOST_TEST_CONTEXT(threads << " threads") {
            Evaluator asked(threads);
            v3d::editor::test::enter(scene, &asked);
            Evaluator ahead(threads);
            v3d::editor::test::enter(scene, &ahead);
            std::ignore = ahead.evaluate(1.0F, Evaluator::Edits::LeftOut);
            Timeline range = scene.timeline();
            range.frame = 1;
            for (int round = 0; round < LAST; ++round) {
                ahead.ahead(range);
                BOOST_REQUIRE(settle(&ahead));
            }
            BOOST_TEST(ahead.frames().size() == (threads == 0 ? 1U : static_cast<std::size_t>(LAST)));
            for (int frame = 1; frame <= LAST; ++frame) {
                const float at = static_cast<float>(frame);
                const auto wanted = bits(scene, scratch(scene, at));
                BOOST_TEST(bits(scene, asked.evaluate(at, Evaluator::Edits::LeftOut)) == wanted, "frame " << frame);
                BOOST_TEST(bits(scene, ahead.evaluate(at, Evaluator::Edits::LeftOut)) == wanted, "frame " << frame << ", found ahead");
                BOOST_TEST((threads == 0 || ahead.computed().empty()));
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
