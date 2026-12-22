/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/ecs/Previous.h>
#include <api/ecs/component/Figure.h>
#include <api/ecs/component/Transform.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;
using v3d::ecs::component::Figure;
using v3d::ecs::component::Transform;

static_assert(v3d::ecs::Interpolable<Figure>);

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t THIGH = 1;
constexpr std::uint16_t SHIN = 2;
constexpr std::uint16_t GROUND = 3;
constexpr std::uint16_t TAIL = 4;
constexpr float STEP = 1.0F / 60.0F;
constexpr float LENGTH = 100.0F;
constexpr glm::vec2 TARGET(40.0F, -150.0F);

/**
 * A body with a leg of two joints whose foot is held on a target, and a tail along x that springs.
 * The first two skins own the tail's spring, and the third leaves it out.
 **/
boost::shared_ptr<const rig::Rig> creature() {
    const auto made = boost::make_shared<rig::Rig>();
    made->joints.resize(5);
    made->joints[THIGH] = { .parent = BODY, .rotation = -1.5F, .length = LENGTH };
    made->joints[SHIN] = { .parent = THIGH, .translation = glm::vec2(LENGTH, 0.0F), .length = LENGTH };
    made->joints[GROUND].translation = TARGET;
    made->joints[TAIL] = { .parent = BODY, .translation = glm::vec2(20.0F, 0.0F), .length = LENGTH };
    made->constraints = {
        boost::make_shared<rig::constraint::Ik>(rig::constraint::Ik::Settings{
            .name = "leg", .first = THIGH, .second = SHIN, .target = GROUND, .length = LENGTH }),
        boost::make_shared<rig::constraint::Physics>(rig::constraint::Physics::Settings{ .name = "tail", .joint = TAIL })
    };
    made->skins.resize(3);
    made->skins[0].constraints = { 1 };
    made->skins[1].constraints = { 1 };
    return made;
}

/**
 * A walk of a second that swings the thigh.
 **/
boost::shared_ptr<const std::vector<rig::Clip>> walking() {
    using Path = rig::Clip::JointChannel::Path;
    rig::Clip walk;
    walk.name = "walk";
    walk.duration = 1.0F;
    walk.joints = { { .joint = THIGH, .path = Path::Rotation, .keys = { .times = { 0.0F, 0.5F, 1.0F },
        .values = { glm::vec2(-2.0F, 0.0F), glm::vec2(-1.0F, 0.0F), glm::vec2(-2.0F, 0.0F) } } } };
    return boost::make_shared<const std::vector<rig::Clip>>(std::vector<rig::Clip>{ walk });
}

entt::entity walker(entt::registry* registry) {
    const entt::entity entity = registry->create();
    registry->emplace<Transform>(entity);
    Figure& figure = registry->emplace<Figure>(entity);
    figure.rig = creature();
    figure.clips = walking();
    figure.mixer.play(0, { .clip = 0, .end = 1.0F, .loops = true });
    return entity;
}

/**
 * Take a simulation step as the engine does: the snapshot, then what the game moves, then the step.
 **/
void step(entt::registry* registry, entt::entity entity, float turn = 0.0F) {
    v3d::ecs::snapshot<Transform>(*registry);
    v3d::ecs::snapshot<Figure>(*registry);
    Transform& transform = registry->get<Transform>(entity);
    transform.rotation = glm::angleAxis(turn, glm::vec3(0.0F, 0.0F, 1.0F)) * transform.rotation;
    v3d::ecs::component::animate(*registry, STEP);
}

rig::Solved drawn(const entt::registry& registry, entt::entity entity, float alpha) {
    rig::Solved solved;
    v3d::ecs::component::solve(v3d::ecs::interpolated<Figure>(registry, entity, alpha), &solved);
    return solved;
}

/**
 * The tail's angle in the rig's space, 0 when it is at rest.
 **/
float tail(const entt::registry& registry, entt::entity entity, float alpha) {
    const glm::vec3 axis = drawn(registry, entity, alpha).world(TAIL)[0];
    return std::atan2(axis.y, axis.x);
}

BOOST_AUTO_TEST_SUITE(figure_component_suite)

BOOST_AUTO_TEST_CASE(a_figures_foot_stays_on_its_target_as_its_walk_plays) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    for (int count = 0; count < 60; count++) {
        step(&registry, entity);
        for (const float alpha : { 0.0F, 0.3F, 1.0F }) {
            const glm::vec2 foot(drawn(registry, entity, alpha).world(SHIN) * glm::vec3(LENGTH, 0.0F, 1.0F));
            BOOST_CHECK_SMALL(glm::distance(foot, TARGET), 0.05F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_figures_tail_swings_as_its_entity_turns_and_settles) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    step(&registry, entity);
    BOOST_CHECK_SMALL(tail(registry, entity, 1.0F), 1e-4F);
    for (int count = 0; count < 10; count++) {
        step(&registry, entity, 0.1F);
    }
    BOOST_CHECK_LT(tail(registry, entity, 1.0F), -0.1F);
    for (int count = 0; count < 300; count++) {
        step(&registry, entity);
    }
    BOOST_CHECK_SMALL(tail(registry, entity, 1.0F), 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_figure_is_drawn_continuously_between_steps) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    step(&registry, entity);
    float last = tail(registry, entity, 1.0F);
    for (int count = 0; count < 40; count++) {
        step(&registry, entity, 0.05F);
        const float end = tail(registry, entity, 1.0F);
        BOOST_CHECK_SMALL(tail(registry, entity, 0.0F) - last, 1e-5F);
        BOOST_CHECK_SMALL(tail(registry, entity, 0.5F) - ((last + end) / 2.0F), 1e-5F);
        last = end;
    }
    BOOST_CHECK_LT(last, -0.1F);
}

BOOST_AUTO_TEST_CASE(a_figure_whose_skin_leaves_out_the_spring_does_not_swing) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    registry.get<Figure>(entity).skin = 2;
    for (int count = 0; count < 10; count++) {
        step(&registry, entity, 0.1F);
    }
    BOOST_CHECK_SMALL(tail(registry, entity, 1.0F), 1e-5F);
}

BOOST_AUTO_TEST_CASE(a_figure_without_a_rig_or_clips_draws_nothing_played) {
    entt::registry registry;
    const entt::entity entity = registry.create();
    registry.emplace<Figure>(entity);
    v3d::ecs::component::animate(registry, STEP);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 1.0F).size(), 0U);
    registry.get<Figure>(entity).rig = creature();
    v3d::ecs::component::animate(registry, STEP);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 1.0F).size(), 5U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
