/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/Event.h>
#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include <boost/json.hpp>

// The events of V3D_rig. The extension at the top of the file defines a model's in events and a
// rig's in rigs[].events. The extension on an animation keys them in the same two places.
namespace v3d::interchange::rig {

/**
 * The event keys of one animation, each list in the order of its times.
 **/
struct EventKeys final {
    std::vector<v3d::animation::Event::Key> model;
    std::vector<std::vector<v3d::animation::Event::Key>> rigs;  /**< by rig, and as long as the animation's own list **/
};

/**
 * The events a model or a rig defines.
 *
 * @param holder the object with the array of events, which may be absent
 * @return the events, or why not: a field is of the wrong kind or out of its range, or
 *         Event::validate() refuses them
 **/
std::expected<std::vector<v3d::animation::Event>, v3d::type::Failure> readEvents(const boost::json::object& holder);

/**
 * The keys an animation gives a file's events. Whether each names an event that is defined is left
 * to Event::validate(), since one reader does not read both a file's model and its rigs.
 *
 * @return the keys, or why not: a field is of the wrong kind or out of its range, or a key has no
 *         time
 **/
std::expected<EventKeys, v3d::type::Failure> readEventKeys(const cgltf_animation& animation);

/**
 * Give a model or a rig the array readEvents() reads its events from.
 *
 * @param events events Event::validate() takes. With none, nothing is written
 * @param holder the object that gains the array
 **/
void writeEvents(const std::vector<v3d::animation::Event>& events, boost::json::object* holder);

/**
 * Give an animation's entry for a model or a rig the array readEventKeys() reads its keys from.
 *
 * @param keys keys Event::validate() takes. With none, nothing is written
 * @param holder the object that gains the array
 **/
void writeEventKeys(const std::vector<v3d::animation::Event::Key>& keys, boost::json::object* holder);

};  // namespace v3d::interchange::rig
