/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::test {

/**
 * Add a constraint after those a scene has, each of its numbers that is not given at what its kind
 * starts it at.
 * @return its id
 **/
inline std::int64_t constrain(scene::Scene* scene, scene::constraint::Constraint wanted) {
    std::map<std::string, float> numbers;
    for (const scene::constraint::Kind::Setting& setting : wanted.kind->settings()) {
        numbers[setting.name] = setting.initial;
    }
    for (const auto& [name, value] : wanted.numbers) {
        numbers[name] = value;
    }
    wanted.numbers = std::move(numbers);
    wanted.id = scene->nextDocumentId();
    scene->nextDocumentId(wanted.id + 1);
    scene::constraint::List list = scene->constraints();
    list.add(wanted);
    const auto taken = scene->constraints(list);
    BOOST_REQUIRE_MESSAGE(taken.has_value(), (taken.has_value() ? std::string() : taken.error().reason));
    return wanted.id;
}

/**
 * Make an item follow another with a constraint called Held, which is a parent constraint.
 **/
inline std::int64_t hold(scene::Scene* scene, const scene::item::Item& item, const scene::item::Item& target, float weight = 1.0F) {
    return constrain(scene, { .name = "Held " + std::to_string(scene->nextDocumentId()), .kind = scene::constraint::kindNamed("parent"),
        .numbers = { { "weight", weight } }, .items = { item.documentId() }, .target = target.documentId() });
}

};  // namespace v3d::editor::test
