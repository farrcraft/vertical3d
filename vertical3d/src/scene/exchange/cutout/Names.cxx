/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Names.h"

#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <unordered_set>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

/**
 **/
std::vector<std::string> distinct(const std::string& kind, const std::vector<std::string>& names, const std::string& where, std::vector<std::string>* notes) {
    std::vector<std::string> made;
    made.reserve(names.size());
    std::unordered_set<std::string> taken;
    for (const std::string& name : names) {
        made.push_back(Scene::unused(name.empty() ? kind : name, taken));
        taken.insert(made.back());
        if (made.back() != name && !name.empty()) {
            std::string note = where;
            note.append(" has more than one ").append(kind).append(" called ").append(name).append(", so one is called ").append(made.back());
            notes->push_back(note);
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::cutout
