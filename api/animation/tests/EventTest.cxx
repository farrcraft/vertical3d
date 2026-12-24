/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Event.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>

#include <limits>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

using v3d::animation::Event;

namespace {

/**
 * An audio event with a default of its own for every value.
 **/
Event footstep() {
    return {
        .name = "footstep",
        .defaults = { .integer = 3, .number = 0.5F, .text = "grass", .volume = 0.75F, .balance = -0.25F },
        .sound = "audio/step.ogg"
    };
}

/**
 * Why events cannot be defined together, or nothing.
 **/
std::string refused(const std::vector<Event>& events) {
    const auto valid = Event::validate(events);
    return valid.has_value() ? "" : valid.error().reason;
}

/**
 * Why keys cannot go in a clip of a model that defines the footstep, or nothing.
 **/
std::string refused(const std::vector<Event::Key>& keys) {
    const std::vector<Event> events = { footstep() };
    const auto valid = Event::validate(keys, events);
    return valid.has_value() ? "" : valid.error().reason;
}

BOOST_AUTO_TEST_SUITE(event_test)

/**
 * A key that gives no value carries the event's own.
 **/
BOOST_AUTO_TEST_CASE(event_a_bare_key_carries_the_defaults_test) {
    const Event::Values values = footstep().at({ .time = 1.0F });
    BOOST_CHECK_EQUAL(values.integer, 3);
    BOOST_CHECK_EQUAL(values.number, 0.5F);
    BOOST_CHECK_EQUAL(values.text, "grass");
    BOOST_CHECK_EQUAL(values.volume, 0.75F);
    BOOST_CHECK_EQUAL(values.balance, -0.25F);
}

/**
 * Each value a key gives replaces the event's, 0 and empty text included, and leaves the others.
 **/
BOOST_AUTO_TEST_CASE(event_a_key_overrides_each_value_test) {
    const Event event = footstep();
    const Event::Values zeroed = event.at({ .integer = 0, .text = "" });
    BOOST_CHECK_EQUAL(zeroed.integer, 0);
    BOOST_CHECK_EQUAL(zeroed.number, 0.5F);
    BOOST_CHECK_EQUAL(zeroed.text, "");
    BOOST_CHECK_EQUAL(zeroed.volume, 0.75F);

    const Event::Values louder = event.at({ .number = 2.0F, .volume = 1.5F, .balance = 1.0F });
    BOOST_CHECK_EQUAL(louder.integer, 3);
    BOOST_CHECK_EQUAL(louder.number, 2.0F);
    BOOST_CHECK_EQUAL(louder.text, "grass");
    BOOST_CHECK_EQUAL(louder.volume, 1.5F);
    BOOST_CHECK_EQUAL(louder.balance, 1.0F);
}

/**
 * Events need a name each, no two the same, and finite numbers.
 **/
BOOST_AUTO_TEST_CASE(event_definitions_are_checked_test) {
    BOOST_CHECK_EQUAL(refused(std::vector<Event>{}), "");
    BOOST_CHECK_EQUAL(refused({ footstep(), Event{ .name = "hit" } }), "");
    BOOST_CHECK_EQUAL(refused({ footstep(), Event{} }), "the event at index 1 has no name");
    BOOST_CHECK_EQUAL(refused({ footstep(), footstep() }), "two events are named \"footstep\"");

    Event loud = footstep();
    loud.defaults.volume = std::numeric_limits<float>::infinity();
    BOOST_CHECK_EQUAL(refused({ loud }), "the event \"footstep\" has a value that is not finite");
}

/**
 * Keys name an event that is defined, at finite times that do not fall. Two can share a time.
 **/
BOOST_AUTO_TEST_CASE(event_keys_are_checked_test) {
    const float broken = std::numeric_limits<float>::quiet_NaN();
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .time = 0.0F }, { .time = 0.5F }, { .time = 0.5F } }), "");
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .time = 0.0F }, { .time = 0.5F, .event = 1 } }), "the event key at index 1 names no event");
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .time = 0.5F }, { .time = 0.25F } }), "the event key at index 1 comes before the one before it");
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .time = -1.0F } }), "the event key at index 0 has a time that is negative or not finite");
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .time = broken } }), "the event key at index 0 has a time that is negative or not finite");
    BOOST_CHECK_EQUAL(refused(std::vector<Event::Key>{ { .number = broken } }), "the event key at index 0 has a value that is not finite");
}

/**
 * A rig defines events, and its clips key them, as a model's do.
 **/
BOOST_AUTO_TEST_CASE(event_a_rig_clip_keys_its_rigs_events_test) {
    v3d::animation::rig::Rig rig;
    rig.events = { Event{ .name = "hit" }, footstep() };
    v3d::animation::rig::Clip clip;
    clip.events = { { .time = 0.5F, .event = 1, .text = "stone" } };
    BOOST_CHECK(Event::validate(clip.events, rig.events).has_value());
    BOOST_CHECK_EQUAL(rig.events[clip.events[0].event].at(clip.events[0]).text, "stone");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
