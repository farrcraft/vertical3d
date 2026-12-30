/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/support/Evaluations.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <thread>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>

namespace {

using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using v3d::editor::scene::Timeline;
using v3d::editor::test::bits;
using v3d::editor::test::enter;
using v3d::editor::test::scratch;

/**
 * The robot example as a project holds it, and what each frame of its shot shows, found from
 * scratch on one thread.
 **/
struct Shot {
    Shot() : folder("robot_shot") {
        const v3d::editor::headless::Ran ran = v3d::editor::headless::robotIn(folder.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        document = v3d::editor::headless::saved(folder.project());
        range = scene().timeline();
        for (int frame = range.start; frame <= range.end; ++frame) {
            wanted[frame] = bits(scene(), scratch(scene(), static_cast<float>(frame)));
        }
    }

    const Scene& scene() const {
        return *document->scene();
    }

    std::size_t frames() const {
        return wanted.size();
    }

    v3d::editor::headless::Scratch folder;
    boost::shared_ptr<v3d::editor::document::Document> document;
    Timeline range;
    std::map<int, std::vector<std::uint32_t>> wanted;
};

/**
 * Have an evaluator compute the frames ahead of the playhead, wherever that is, until every frame
 * of the range is kept.
 *
 * @return whether that happened within half a minute
 **/
bool runAhead(Evaluator* evaluator, const Timeline& range, std::size_t frames) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (evaluator->frames().size() < frames) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        evaluator->ahead(range);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        evaluator->collect();
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(evaluation_shot_test)

/**
 * Every frame of the robot's shot, whose antenna bends by a keyed lattice and whose face changes
 * by a keyed blend shape, plays back as an evaluation from scratch finds it, to the bit. It does
 * so when the frame is computed, when it is kept, and when it was computed ahead, on one thread
 * and on many.
 **/
BOOST_FIXTURE_TEST_CASE(cached_playback_of_the_robot_equals_evaluation_from_scratch, Shot) {
    BOOST_REQUIRE_EQUAL(frames(), 49U);
    // the head and the antenna change shape within the shot, so there is a deformation to keep
    const Evaluation rest = scratch(scene(), 1.0F);
    const Evaluation bent = scratch(scene(), 13.0F);
    for (const char* const name : { "Head", "Antenna", "Tip" }) {
        const boost::shared_ptr<Mesh> mesh = v3d::editor::scene::item::as<Mesh>(scene().named(name));
        BOOST_REQUIRE_MESSAGE(mesh, name);
        const boost::shared_ptr<const v3d::brep::BRep> one = rest.shape(*mesh).geometry;
        const boost::shared_ptr<const v3d::brep::BRep> other = bent.shape(*mesh).geometry;
        float most = 0.0F;
        for (v3d::brep::Index vertex = 0; vertex < one->vertexCount(); ++vertex) {
            most = std::max(most, glm::distance(one->vertex(vertex)->point(), other->vertex(vertex)->point()));
        }
        BOOST_TEST(most > 0.01F, name << " moves by " << most);
    }

    for (const std::size_t threads : { 0U, 1U, 3U, 8U }) {
        BOOST_TEST_CONTEXT(threads << " threads beside the caller's") {
            Evaluator evaluator(threads);
            enter(scene(), &evaluator);
            for (const int pass : { 1, 2 }) {
                for (const auto& [frame, shown] : wanted) {
                    BOOST_REQUIRE_MESSAGE(bits(scene(), evaluator.evaluate(static_cast<float>(frame), Evaluator::Edits::LeftOut)) == shown,
                        "pass " << pass << ", frame " << frame);
                    BOOST_TEST(evaluator.computed().empty() == (pass == 2));
                }
            }
        }
    }
    for (const std::size_t threads : { 1U, 8U }) {
        BOOST_TEST_CONTEXT("ahead, on " << threads << " threads") {
            Evaluator evaluator(threads);
            enter(scene(), &evaluator);
            BOOST_TEST((bits(scene(), evaluator.evaluate(static_cast<float>(range.frame), Evaluator::Edits::LeftOut)) == wanted.at(range.frame)));
            BOOST_REQUIRE(runAhead(&evaluator, range, frames()));
            for (const auto& [frame, shown] : wanted) {
                BOOST_REQUIRE_MESSAGE(bits(scene(), evaluator.evaluate(static_cast<float>(frame), Evaluator::Edits::LeftOut)) == shown, "frame " << frame);
                BOOST_TEST(evaluator.computed().empty());
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
