/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

/**
 * Whether an item is a joint of either kind.
 **/
bool isJoint(const boost::shared_ptr<scene::item::Item>& item);

/**
 * Some items as joints of either kind, each once.
 *
 * @param what what is done to them, which begins a refusal
 * @return the joints in the order given, or why there are none: none is given, or one is not a
 *         joint
 **/
[[nodiscard]] std::expected<scene::Items, v3d::type::Failure> jointsOf(const scene::Items& items, const std::string& what);

/**
 * The nearest joints of a joint's kind beneath it, past any item of another kind between them.
 **/
scene::Items below(const scene::Scene& scene, const scene::item::Item& joint);

/**
 * A joint and every joint of its kind beneath it, each after those above it.
 **/
scene::Items branch(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& top);

/**
 * The joints of each skeleton that has one of some joints, each after those above it. A skeleton is
 * a topmost joint and those of its kind beneath it.
 **/
scene::Items skeletons(const scene::Scene& scene, const scene::Items& joints);

/**
 * Some joints with those higher in the hierarchy first.
 **/
scene::Items downward(const scene::Scene& scene, const scene::Items& joints);

/**
 * Where an item's origin is in the world.
 **/
glm::vec3 origin(const scene::evaluation::Evaluation& shown, const scene::item::Item& item);

};  // namespace v3d::editor::command::chain
