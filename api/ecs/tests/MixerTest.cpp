/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>
#include <api/ecs/Previous.h>
#include <api/ecs/component/Mixer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Clip;
using v3d::ecs::component::Mixer;

static_assert(v3d::ecs::Interpolable<Mixer>);

namespace {

constexpr uint32_t WALK = 0;
constexpr uint32_t RUN = 1;

/**
 * A walk of two seconds that moves the one joint from 0 to 8 along x, with a footstep keyed a
 * quarter of a second in, and a run that holds it at 40.
 **/
boost::shared_ptr<const std::vector<Clip>> clips() {
    v3d::animation::Channel walk;
    walk.times = { 0.0F, 2.0F };
    walk.values = { glm::vec4(0.0F), glm::vec4(8.0F, 0.0F, 0.0F, 0.0F) };
    v3d::animation::Channel run;
    run.times = { 0.0F };
    run.values = { glm::vec4(40.0F, 0.0F, 0.0F, 0.0F) };
    return boost::make_shared<const std::vector<Clip>>(std::vector<Clip>{
        Clip{ .name = "walk", .duration = 2.0F, .channels = { walk }, .events = { { .time = 0.25F } } },
        Clip{ .name = "run", .duration = 1.0F, .channels = { run }, .events = {} } });
}

/**
 * An entity walking on a loop.
 **/
entt::entity walker(entt::registry* registry) {
    const entt::entity entity = registry->create();
    Mixer& playing = registry->emplace<Mixer>(entity);
    playing.clips = clips();
    playing.mixer.play(0, { .clip = WALK, .end = 2.0F, .loops = true });
    return entity;
}

/**
 * Take a simulation step as the engine does: the snapshot, then the step.
 **/
void step(entt::registry* registry, float seconds) {
    v3d::ecs::snapshot<Mixer>(*registry);
    v3d::ecs::component::advance(*registry, seconds);
}

/**
 * Where an entity's joint is drawn along x.
 **/
float drawn(const entt::registry& registry, entt::entity entity, float alpha) {
    const Mixer playing = v3d::ecs::interpolated<Mixer>(registry, entity, alpha);
    v3d::animation::Pose pose;
    pose.joints.resize(1);
    v3d::animation::sample(playing.mixer, *playing.clips, &pose);
    return pose.joints[0].translation.x;
}

/**
 * How many events the last step of an entity's mixer passed.
 **/
std::ptrdiff_t fired(const Mixer& playing) {
    return std::ranges::count(playing.mixer.notices(), v3d::animation::Mixer::Notice::Kind::Fired, &v3d::animation::Mixer::Notice::kind);
}

BOOST_AUTO_TEST_SUITE(mixer_component_test)

/**
 * advance() moves every entity's mixer, and each is drawn between its last two steps.
 **/
BOOST_AUTO_TEST_CASE(mixer_component_steps_every_entity_test) {
    entt::registry registry;
    const entt::entity first = walker(&registry);
    step(&registry, 0.5F);
    const entt::entity second = walker(&registry);
    step(&registry, 0.5F);

    BOOST_CHECK_EQUAL(drawn(registry, first, 0.0F), 2.0F);
    BOOST_CHECK_EQUAL(drawn(registry, first, 0.5F), 3.0F);
    BOOST_CHECK_EQUAL(drawn(registry, first, 1.0F), 4.0F);
    BOOST_CHECK_EQUAL(drawn(registry, second, 0.5F), 1.0F);
}

/**
 * A fade is drawn between steps from the step it starts in to the one it finishes in.
 **/
BOOST_AUTO_TEST_CASE(mixer_component_draws_a_fade_between_steps_test) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    // a still pose of the walk, so the fade alone moves the joint
    registry.get<Mixer>(entity).mixer.speed(0, 0.0F);
    step(&registry, 0.25F);
    v3d::ecs::snapshot<Mixer>(registry);
    registry.get<Mixer>(entity).mixer.play(0, { .clip = RUN, .end = 1.0F, .fade = 0.5F });
    v3d::ecs::component::advance(registry, 0.25F);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 0.0F), 0.0F);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 0.5F), 10.0F);
    step(&registry, 0.25F);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 0.5F), 30.0F);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 1.0F), 40.0F);
}

/**
 * A step reports the events of the component's clips, and none for a component without clips.
 **/
BOOST_AUTO_TEST_CASE(mixer_component_reports_the_events_of_its_clips_test) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    const entt::entity silent = walker(&registry);
    registry.get<Mixer>(silent).clips.reset();
    step(&registry, 0.5F);
    BOOST_CHECK_EQUAL(fired(registry.get<Mixer>(entity)), 1);
    BOOST_CHECK_EQUAL(fired(registry.get<Mixer>(silent)), 0);
    BOOST_CHECK_EQUAL(registry.get<Mixer>(silent).mixer.layers()[0].entries[0].time, 0.5F);
}

/**
 * An entity whose mixer is replaced is drawn at its new one once it is settled.
 **/
BOOST_AUTO_TEST_CASE(mixer_component_settles_after_it_is_replaced_test) {
    entt::registry registry;
    const entt::entity entity = walker(&registry);
    step(&registry, 0.5F);
    registry.get<Mixer>(entity).mixer = v3d::animation::Mixer();
    registry.get<Mixer>(entity).mixer.play(0, { .clip = RUN, .end = 1.0F });
    v3d::ecs::settle<Mixer>(registry, entity);
    BOOST_CHECK_EQUAL(drawn(registry, entity, 0.0F), 40.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
