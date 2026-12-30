/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/support/Deformers.h>

#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Curve;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::evaluation::Shape;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Timeline;

constexpr int LAST = 8;

/**
 * A curve from one value at frame 1 to another at the last frame.
 **/
Curve line(float from, float to);

/**
 * Some keyed groups, each beneath the one before, with a deformed cube beneath each. Half of the
 * cubes' deformers are keyed. Several evaluators are told of the same items.
 **/
struct Troupe {
    static constexpr int COUNT = 12;

    Troupe() {
        for (int each = 0; each < COUNT; ++each) {
            groups.push_back(boost::make_shared<Group>());
            cubes.push_back(boost::make_shared<Mesh>(v3d::brep::cube()));
            cubes.back()->deformers(v3d::editor::test::offset(each + 1, static_cast<float>(each) * 0.25F));
        }
    }

    /**
     * Tell an evaluator of every item.
     **/
    void enter(Evaluator* evaluator) const {
        for (int each = 0; each < COUNT; ++each) {
            const unsigned int group = groups[each]->id();
            const unsigned int cube = cubes[each]->id();
            evaluator->add(*groups[each]);
            evaluator->add(*cubes[each]);
            BOOST_REQUIRE(evaluator->parent(group, each == 0 ? 0 : groups[each - 1]->id()).has_value());
            BOOST_REQUIRE(evaluator->parent(cube, group).has_value());
            evaluator->curves(group, { { "translation.x", line(0.0F, static_cast<float>(each)) } });
            if (each % 2 == 0) {
                evaluator->curves(cube, { { path(each), line(0.1F, 5.0F) } });
            }
        }
    }

    static std::string path(int each) {
        return Stack::path(each + 1, "x");
    }

    /**
     * Tell an evaluator what the items hold now.
     **/
    void update(Evaluator* evaluator) const {
        for (int each = 0; each < COUNT; ++each) {
            evaluator->update(*groups[each], {});
            evaluator->update(*cubes[each], {});
        }
    }

    /**
     * Where an evaluation puts every item and every point, as bits.
     **/
    std::vector<std::uint32_t> bits(const Evaluation& evaluation) const {
        std::vector<std::uint32_t> found;
        const auto take = [&found](float value) { found.push_back(std::bit_cast<std::uint32_t>(value)); };
        for (int each = 0; each < COUNT; ++each) {
            const glm::mat4 world = evaluation.placed(cubes[each]->id()).world;
            for (int i = 0; i < 16; ++i) {
                take(world[i / 4][i % 4]);
            }
            const Shape shape = evaluation.shape(*cubes[each]);
            for (v3d::brep::Index vertex = 0; vertex < shape.geometry->vertexCount(); ++vertex) {
                const glm::vec3 point = shape.geometry->vertex(vertex)->point();
                take(point.x);
                take(point.y);
                take(point.z);
            }
        }
        return found;
    }

    std::vector<boost::shared_ptr<Group>> groups;
    std::vector<boost::shared_ptr<Mesh>> cubes;
};

/**
 **/
Curve line(float from, float to) {
    return Curve({ { .frame = 1.0F, .value = from }, { .frame = static_cast<float>(LAST), .value = to } });
}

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

Timeline range(int frame) {
    Timeline timeline;
    timeline.end = LAST;
    timeline.frame = frame;
    return timeline;
}

BOOST_AUTO_TEST_SUITE(evaluation_threads_test)

/**
 * Every item is where one thread puts it, and shows the points one thread gives it, to the bit,
 * however many threads there are.
 **/
BOOST_FIXTURE_TEST_CASE(any_number_of_threads_shows_the_same, Troupe) {
    Evaluator alone(0);
    enter(&alone);
    for (const std::size_t threads : { 1U, 3U, 8U }) {
        for (int round = 0; round < 10; ++round) {
            Evaluator many(threads);
            enter(&many);
            for (int frame = 1; frame <= LAST; ++frame) {
                const float at = static_cast<float>(frame);
                BOOST_REQUIRE_MESSAGE(bits(many.evaluate(at)) == bits(alone.evaluate(at)), threads << " threads, frame " << frame);
            }
        }
    }
}

/**
 * The frames after the current one are found while nothing else asks for them, round to the first
 * of the range, and showing them then computes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(the_frames_ahead_are_kept, Troupe) {
    Evaluator evaluator(3);
    enter(&evaluator);
    // before the scene is evaluated there is nothing to go ahead of
    evaluator.ahead(range(6));
    BOOST_TEST(evaluator.begun() == 0U);
    std::ignore = evaluator.evaluate(6.0F, Evaluator::Edits::LeftOut);
    evaluator.ahead(range(6));
    BOOST_REQUIRE(settle(&evaluator));
    BOOST_TEST(evaluator.frames() == std::vector<float>({ 6.0F, 7.0F, 8.0F }), boost::test_tools::per_element());
    for (int round = 0; round < 10; ++round) {
        evaluator.ahead(range(6));
        BOOST_REQUIRE(settle(&evaluator));
    }
    BOOST_TEST(evaluator.frames().size() == static_cast<std::size_t>(LAST));

    Evaluator alone(0);
    enter(&alone);
    for (int frame = 1; frame <= LAST; ++frame) {
        const float at = static_cast<float>(frame);
        BOOST_TEST(bits(evaluator.evaluate(at, Evaluator::Edits::LeftOut)) == bits(alone.evaluate(at, Evaluator::Edits::LeftOut)));
        BOOST_TEST(evaluator.computed().empty());
    }
}

/**
 * Edits of every kind the evaluator is told of, made while frames ahead are computed, always leave
 * each frame as one thread shows it. The points of a mesh are edited in place.
 **/
BOOST_FIXTURE_TEST_CASE(edits_while_frames_are_computed, Troupe) {
    Evaluator alone(0);
    Evaluator many(4);
    enter(&alone);
    enter(&many);
    std::seed_seq seeds{ 11 };
    std::mt19937 random(seeds);
    int frame = 1;
    for (int round = 0; round < 400; ++round) {
        const int each = static_cast<int>(random() % COUNT);
        const float amount = static_cast<float>(random() % 100) * 0.05F;
        switch (random() % 6) {
        case 0:
            groups[each]->translation(glm::vec3(0.0F, amount, 0.0F));
            break;
        case 1:
            cubes[each]->geometry()->vertex(static_cast<v3d::brep::Index>(random() % 8))->point(glm::vec3(amount));
            cubes[each]->geometry()->touch();
            break;
        case 2: {
            Stack stack = cubes[each]->deformers();
            stack.set(Stack::path(each + 1, "y"), amount);
            stack.enable(each + 1, random() % 4 != 0);
            cubes[each]->deformers(stack);
            break;
        }
        case 3:
            for (Evaluator* const evaluator : { &alone, &many }) {
                evaluator->curves(cubes[each]->id(), { { path(each), line(amount, -amount) } });
            }
            break;
        default:
            // most steps of playback change nothing
            break;
        }
        update(&alone);
        update(&many);
        frame = (frame % LAST) + 1;
        const float at = static_cast<float>(frame);
        BOOST_REQUIRE_MESSAGE(bits(many.evaluate(at)) == bits(alone.evaluate(at)), "round " << round);
        many.ahead(range(frame));
    }
}

/**
 * A mesh whose deformers are all off shows the geometry it holds, and not the copy a frame ahead
 * was computed from.
 **/
BOOST_FIXTURE_TEST_CASE(a_shape_found_ahead_is_the_one_held, Troupe) {
    Evaluator evaluator(2);
    enter(&evaluator);
    Stack stack = cubes[0]->deformers();
    BOOST_REQUIRE(stack.enable(1, false));
    cubes[0]->deformers(stack);
    update(&evaluator);
    std::ignore = evaluator.evaluate(1.0F);
    evaluator.ahead(range(1));
    BOOST_REQUIRE(settle(&evaluator));
    const Shape shape = evaluator.evaluate(2.0F).shape(*cubes[0]);
    BOOST_TEST(evaluator.computed().empty());
    BOOST_CHECK(shape.geometry == cubes[0]->geometry());
    BOOST_TEST(!shape.deformed());
}

/**
 * An evaluator can go while its threads compute.
 **/
BOOST_FIXTURE_TEST_CASE(an_evaluator_can_end_at_any_time, Troupe) {
    for (int round = 0; round < 50; ++round) {
        Evaluator evaluator(4);
        enter(&evaluator);
        std::ignore = evaluator.evaluate(1.0F);
        evaluator.ahead(range(1));
        if (round % 2 == 0) {
            evaluator.clear();
            BOOST_TEST(evaluator.begun() == 0U);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
