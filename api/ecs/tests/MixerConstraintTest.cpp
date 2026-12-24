/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Physics.h>
#include <api/ecs/Forces.h>
#include <api/ecs/Previous.h>
#include <api/ecs/component/Mixer.h>
#include <api/ecs/component/Transform.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Channel;
using v3d::animation::Clip;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Ik;
using v3d::animation::constraint::Physics;
using v3d::ecs::component::Mixer;
using v3d::ecs::component::Transform;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t THIGH = 1;
constexpr std::uint16_t SHIN = 2;
constexpr std::uint16_t GROUND = 3;
constexpr std::uint16_t TAIL = 4;
constexpr float STEP = 1.0F / 60.0F;
constexpr glm::vec3 FOOT(0.0F, 1.0F, 0.0F);
constexpr glm::vec3 TARGET(0.4F, 1.5F, 0.0F);

/**
 * A body with a leg of two joints whose foot is held on a target, and a tail that springs.
 **/
boost::shared_ptr<const Skeleton> creature() {
    const auto made = boost::make_shared<Skeleton>();
    made->joints.resize(5);
    made->joints[THIGH].parent = BODY;
    made->joints[SHIN].parent = THIGH;
    made->joints[SHIN].translation = glm::vec3(0.0F, 1.0F, 0.0F);
    made->joints[GROUND].translation = TARGET;
    made->joints[TAIL].parent = BODY;
    made->joints[TAIL].translation = glm::vec3(0.0F, 0.0F, 1.0F);
    made->constraints = {
        boost::make_shared<Ik>(Ik::Settings{ .name = "leg", .first = THIGH, .second = SHIN, .target = GROUND, .tip = FOOT }),
        boost::make_shared<Physics>(Physics::Settings{ .name = "tail", .joint = TAIL, .tip = glm::vec3(0.0F, 0.0F, 1.0F) })
    };
    return made;
}

/**
 * A walk of a second that swings the thigh and bends the shin, and does not move the tail.
 **/
boost::shared_ptr<const std::vector<Clip>> walking() {
    const auto turned = [](float angle) { return glm::vec4(0.0F, 0.0F, std::sin(angle / 2.0F), std::cos(angle / 2.0F)); };
    Channel thigh{ .joint = THIGH, .path = Channel::Path::Rotation };
    thigh.times = { 0.0F, 0.5F, 1.0F };
    thigh.values = { turned(-0.6F), turned(0.6F), turned(-0.6F) };
    Channel shin{ .joint = SHIN, .path = Channel::Path::Rotation };
    shin.times = { 0.0F, 0.5F, 1.0F };
    shin.values = { turned(0.2F), turned(1.2F), turned(0.2F) };
    return boost::make_shared<const std::vector<Clip>>(std::vector<Clip>{
        Clip{ .name = "walk", .duration = 1.0F, .channels = { thigh, shin } } });
}

entt::entity walker(entt::registry* registry) {
    const entt::entity entity = registry->create();
    registry->emplace<Transform>(entity);
    Mixer& playing = registry->emplace<Mixer>(entity);
    playing.clips = walking();
    playing.skeleton = creature();
    playing.mixer.play(0, { .clip = 0, .end = 1.0F, .loops = true });
    return entity;
}

/**
 * Take a simulation step as the engine does: the snapshot, then what the game moves, then the step.
 **/
void step(entt::registry* registry, entt::entity entity, float turn = 0.0F, const v3d::ecs::Forces& forces = {}) {
    v3d::ecs::snapshot<Transform>(*registry);
    v3d::ecs::snapshot<Mixer>(*registry);
    Transform& transform = registry->get<Transform>(entity);
    transform.rotation = glm::angleAxis(turn, glm::vec3(0.0F, 1.0F, 0.0F)) * transform.rotation;
    v3d::ecs::component::advance(*registry, STEP, forces);
}

Solved drawn(const entt::registry& registry, entt::entity entity, float alpha) {
    Solved solved;
    v3d::ecs::component::solve(v3d::ecs::interpolated<Mixer>(registry, entity, alpha), &solved);
    return solved;
}

glm::vec3 foot(const Solved& solved) {
    return glm::vec3(solved.world(SHIN) * glm::vec4(FOOT, 1.0F));
}

/**
 * Which way the tail points in the figure's own space, z when it is at rest.
 **/
glm::vec3 tail(const Solved& solved) {
    return glm::normalize(glm::vec3(solved.world(TAIL)[2]));
}

float swing(const entt::registry& registry, entt::entity entity) {
    return glm::length(tail(drawn(registry, entity, 1.0F)) - glm::vec3(0.0F, 0.0F, 1.0F));
}

BOOST_AUTO_TEST_SUITE(mixer_constraint_suite)

BOOST_AUTO_TEST_CASE(a_foot_stays_on_its_target_as_the_walk_plays) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    std::vector<float> times;
    for (int count = 0; count < 60; count++) {
        step(&registry, entity);
        for (const float alpha : { 0.0F, 0.3F, 1.0F }) {
            const Solved solved = drawn(registry, entity, alpha);
            BOOST_CHECK_SMALL(glm::distance(foot(solved), TARGET), 1e-3F);
        }
        times.push_back(registry.get<Mixer>(entity).mixer.layers()[0].entries[0].time);
    }
    // the walk went on playing under the constraint
    BOOST_CHECK_CLOSE(times.front(), STEP, 1e-3F);
    BOOST_CHECK_GT(times[50], 0.8F);
}

BOOST_AUTO_TEST_CASE(a_tail_swings_as_its_entity_turns_and_settles) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    step(&registry, entity);
    BOOST_CHECK_SMALL(swing(registry, entity), 1e-4F);
    for (int count = 0; count < 10; count++) {
        step(&registry, entity, 0.1F);
    }
    // turning towards x leaves the tail behind, on the other side
    BOOST_CHECK_LT(tail(drawn(registry, entity, 1.0F)).x, -0.1F);
    for (int count = 0; count < 300; count++) {
        step(&registry, entity);
    }
    BOOST_CHECK_SMALL(swing(registry, entity), 1e-3F);
}

BOOST_AUTO_TEST_CASE(entities_that_share_a_skeleton_swing_apart) {
    entt::registry registry;
    const entt::entity turning = walker(&registry);
    const entt::entity still = walker(&registry);
    registry.get<Mixer>(still).skeleton = registry.get<Mixer>(turning).skeleton;
    for (int count = 0; count < 10; count++) {
        step(&registry, turning, 0.1F);
    }
    BOOST_CHECK_GT(swing(registry, turning), 0.1F);
    BOOST_CHECK_SMALL(swing(registry, still), 1e-4F);
}

/**
 * Each frame of a turn is close to the one before, whether a step falls between them or not, and
 * drawing moves no spring.
 **/
BOOST_AUTO_TEST_CASE(the_drawn_pose_changes_continuously_between_steps) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    step(&registry, entity);
    glm::vec3 last = tail(drawn(registry, entity, 1.0F));
    glm::vec3 knee(drawn(registry, entity, 1.0F).world(SHIN)[3]);
    float furthest = 0.0F;
    for (int count = 0; count < 40; count++) {
        step(&registry, entity, 0.05F);
        const Solved first = drawn(registry, entity, 0.0F);
        BOOST_CHECK_SMALL(glm::distance(tail(first), last), 1e-5F);
        BOOST_CHECK_SMALL(glm::distance(glm::vec3(first.world(SHIN)[3]), knee), 1e-4F);
        const glm::vec3 end = tail(drawn(registry, entity, 1.0F));
        const float whole = glm::distance(end, last);
        for (const float alpha : { 0.25F, 0.5F, 0.75F, 1.0F }) {
            const Solved solved = drawn(registry, entity, alpha);
            BOOST_CHECK_SMALL(glm::distance(tail(solved), last) - (whole / 4.0F), (whole * 0.05F) + 1e-5F);
            last = tail(solved);
            knee = glm::vec3(solved.world(SHIN)[3]);
        }
        furthest = std::max(furthest, whole);
    }
    BOOST_CHECK_GT(furthest, 0.01F);
}

BOOST_AUTO_TEST_CASE(the_wind_of_a_step_blows_the_tail) {
    const auto made = boost::make_shared<Skeleton>(*creature());
    made->constraints = { boost::make_shared<Physics>(Physics::Settings{
        .name = "tail", .joint = TAIL, .tip = glm::vec3(0.0F, 0.0F, 1.0F), .tuning = { .wind = 20.0F } }) };
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    registry.get<Mixer>(entity).skeleton = made;
    // the figure faces the other way, so the world's x is its own -x
    registry.get<Transform>(entity).rotation = glm::angleAxis(glm::pi<float>(), glm::vec3(0.0F, 1.0F, 0.0F));
    for (int count = 0; count < 30; count++) {
        step(&registry, entity, 0.0F, { .wind = glm::vec3(1.0F, 0.0F, 0.0F) });
    }
    BOOST_CHECK_LT(tail(drawn(registry, entity, 1.0F)).x, -0.05F);
}

BOOST_AUTO_TEST_CASE(a_reset_its_clip_keys_puts_the_tail_at_rest) {
    std::vector<Clip> clips = *walking();
    clips[0].constraints.resets = { { .time = 10.5F * STEP } };
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    registry.get<Mixer>(entity).clips = boost::make_shared<const std::vector<Clip>>(clips);
    for (int count = 0; count < 10; count++) {
        step(&registry, entity, 0.1F);
    }
    BOOST_CHECK_GT(swing(registry, entity), 0.1F);
    step(&registry, entity, 0.1F);
    BOOST_CHECK_SMALL(swing(registry, entity), 1e-4F);
}

BOOST_AUTO_TEST_CASE(a_mixer_without_a_skeleton_plays_and_poses_no_joint) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    registry.get<Mixer>(entity).skeleton.reset();
    step(&registry, entity, 0.1F);
    BOOST_CHECK_CLOSE(registry.get<Mixer>(entity).mixer.layers()[0].entries[0].time, STEP, 1e-3F);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 1.0F).size(), 0U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
