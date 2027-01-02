/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Names.h"

#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <unordered_set>

namespace v3d::editor::command::constraint {

/**
 **/
std::string available(const scene::constraint::List& others, const std::string& wanted) {
    std::unordered_set<std::string> taken;
    for (const scene::constraint::Constraint& each : others.constraints()) {
        taken.insert(each.name);
    }
    return scene::Scene::unused(wanted, taken);
}

/**
 **/
std::string went(const std::string& names) {
    return names.empty() ? names : ". Constraints went with an item they posed: " + names;
}

};  // namespace v3d::editor::command::constraint
