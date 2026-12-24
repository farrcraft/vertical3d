/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/exchange/Fit.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::exchange::fit;
using v3d::editor::scene::exchange::Fitted;

using Frame = std::vector<glm::vec3>;

constexpr int FRAMES = 120;
constexpr int RINGS = 20;
constexpr int SIDES = 16;
constexpr std::size_t POINTS = static_cast<std::size_t>(RINGS) * SIDES;

/**
 * A point of a rod's side at a time: up it from 0 to 1, round it from 0 to 1, and time from 0 to 1.
 **/
struct At {
    float up;
    float round;
    float time;
};

/** Where a point of a rod's side is. **/
using Motion = std::function<glm::vec3(const At& at)>;

/** The things from one up to another, which is left out. **/
struct Things {
    std::size_t from;
    std::size_t to;
};

/** What a fit of a motion is held to: how far off a normal may be, and the most shapes. **/
struct Held {
    float normal;
    std::size_t shapes;
};

/**
 * The side of a rod one unit high, with no motion.
 **/
glm::vec3 rod(const At& at, float radius) {
    const float angle = at.round * glm::two_pi<float>();
    return { std::cos(angle) * radius, at.up, std::sin(angle) * radius };
}

/**
 * How far a rod's points and then their normals have moved from the first frame, at each frame.
 **/
std::vector<Frame> play(const Motion& motion) {
    std::vector<Frame> frames;
    for (int frame = 0; frame < FRAMES; frame++) {
        const float time = static_cast<float>(frame) / static_cast<float>(FRAMES - 1);
        Frame points;
        Frame normals;
        for (int ring = 0; ring < RINGS; ring++) {
            for (int side = 0; side < SIDES; side++) {
                const float up = static_cast<float>(ring) / static_cast<float>(RINGS - 1);
                const float round = static_cast<float>(side) / static_cast<float>(SIDES);
                constexpr float STEP = 0.001F;
                points.push_back(motion({ .up = up, .round = round, .time = time }));
                const glm::vec3 upwards = motion({ .up = up + STEP, .round = round, .time = time }) - motion({ .up = up - STEP, .round = round, .time = time });
                const glm::vec3 around = motion({ .up = up, .round = round + STEP, .time = time }) - motion({ .up = up, .round = round - STEP, .time = time });
                normals.push_back(glm::normalize(glm::cross(upwards, around)));
            }
        }
        points.insert(points.end(), normals.begin(), normals.end());
        frames.push_back(points);
    }
    const Frame first = frames.front();
    for (Frame& frame : frames) {
        for (std::size_t each = 0; each < frame.size(); each++) {
            frame[each] -= first[each];
        }
    }
    return frames;
}

/**
 * The furthest a fit puts any of some things from its place, at any frame.
 **/
float worst(const std::vector<Frame>& frames, const std::vector<Fitted>& fitted, const Things& things) {
    float most = 0.0F;
    for (std::size_t frame = 0; frame < frames.size(); frame++) {
        for (std::size_t each = things.from; each < things.to; each++) {
            glm::vec3 made(0.0F);
            for (const Fitted& shape : fitted) {
                made += shape.offsets[each] * shape.weights[frame];
            }
            most = std::max(most, glm::distance(made, frames[frame][each]));
        }
    }
    return most;
}

/** One pose, eased into. **/
glm::vec3 pose(const At& at) {
    const auto [up, round, time] = at;
    return rod(at, 0.05F) + glm::vec3(up * up * 0.3F * time * time * (3.0F - (2.0F * time)), 0.0F, 0.0F);
}

/** The two layers above a still one each going their own way. **/
glm::vec3 sway(const At& at) {
    const auto [up, round, time] = at;
    const float turn = time * glm::two_pi<float>();
    const glm::vec3 middle(0.2F * std::sin(turn * 2.0F), 0.0F, 0.15F * std::sin(turn * 3.0F));
    const glm::vec3 top(0.3F * std::sin(turn), 0.0F, 0.2F * (std::cos(turn) - 1.0F));
    return rod(at, 0.05F) + (middle * (2.0F * up * (1.0F - up))) + (top * (up * up));
}

/** A bulge that travels from below the rod to above it. **/
glm::vec3 bulge(const At& at) {
    const auto [up, round, time] = at;
    const float along = (up - ((time * 1.4F) - 0.2F)) / 0.12F;
    return rod(at, 0.05F * (1.0F + (0.8F * std::exp(-along * along))));
}

BOOST_AUTO_TEST_SUITE(fit_test)

/**
 * Motions of a rod are held within both distances at every frame, by weights from 0 to 1. A motion
 * of a few layers takes few shapes, though no two of its frames are alike.
 **/
BOOST_AUTO_TEST_CASE(a_motion_is_held_within_the_distances) {
    const auto check = [](const Motion& motion, const Held& held) {
        const std::vector<Frame> frames = play(motion);
        const std::vector<Fitted> fitted = fit(frames, { .points = POINTS, .point = 0.0005F, .normal = held.normal });
        BOOST_CHECK_LE(worst(frames, fitted, { .from = 0, .to = POINTS }), 0.0005F);
        BOOST_CHECK_LE(worst(frames, fitted, { .from = POINTS, .to = 2 * POINTS }), held.normal);
        BOOST_CHECK_LE(fitted.size(), held.shapes);
        for (const Fitted& shape : fitted) {
            const auto [least, most] = std::ranges::minmax(shape.weights);
            BOOST_CHECK_GE(least, 0.0F);
            BOOST_CHECK_EQUAL(most, 1.0F);
        }
    };
    check(pose, { .normal = 0.0872F, .shapes = 1 });
    check(sway, { .normal = 1.0F, .shapes = 8 });
    check(sway, { .normal = 0.0872F, .shapes = 14 });
    check(bulge, { .normal = 0.0872F, .shapes = 26 });
}

/**
 * A motion smaller than is allowed takes no shape, and neither does one with no frame or nothing to
 * move.
 **/
BOOST_AUTO_TEST_CASE(what_is_within_the_distances_takes_no_shape) {
    const Fitted::Allowed allowed{ .points = 1, .point = 0.5F, .normal = 0.1F };
    BOOST_CHECK(fit({ { glm::vec3(0.0F) }, { glm::vec3(0.1F, 0.0F, 0.0F) } }, allowed).empty());
    BOOST_CHECK(fit({}, allowed).empty());
    BOOST_CHECK(fit({ Frame(), Frame() }, allowed).empty());
    BOOST_CHECK_EQUAL(fit({ { glm::vec3(0.0F) }, { glm::vec3(0.6F, 0.0F, 0.0F) } }, allowed).size(), 1U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
