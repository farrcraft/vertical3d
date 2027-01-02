/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Copies.h"

#include <vertical3d/src/command/Copied.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "Names.h"

namespace v3d::editor::command::constraint {

/**
 **/
scene::constraint::List copies(const scene::constraint::List& list, Copied* copied, std::vector<Insert::Entry>* entries) {
    const auto copyOf = [copied](std::int64_t item) {
        const auto found = copied->ids.find(item);
        return found == copied->ids.end() ? item : found->second;
    };
    scene::constraint::List made = list;
    std::map<std::string, std::string> paths;     // each copied number's path, by its original's
    std::size_t place = 0;
    for (const scene::constraint::Constraint& original : list.constraints()) {
        place++;
        const bool whole = std::ranges::all_of(original.items, [copied](std::int64_t item) { return copied->ids.contains(item); });
        if (!whole) {
            continue;
        }
        scene::constraint::Constraint copy = original;
        copy.id = copied->next++;
        copy.name = available(made, original.name);
        std::ranges::transform(original.items, copy.items.begin(), copyOf);
        copy.target = copyOf(original.target);
        copy.pole = copyOf(original.pole);
        for (const auto& [setting, number] : original.numbers) {
            paths[scene::constraint::List::path(original.id, setting)] = scene::constraint::List::path(copy.id, setting);
        }
        made.add(copy);
        made.reorder(copy.id, place);
        place++;
    }
    for (Insert::Entry& entry : *entries) {
        scene::Curves curves;
        for (const auto& [path, curve] : entry.curves) {
            if (!scene::constraint::List::owns(path)) {
                curves[path] = curve;
            } else if (const auto found = paths.find(path); found != paths.end()) {
                curves[found->second] = curve;
            }
        }
        entry.curves = curves;
    }
    return made;
}

};  // namespace v3d::editor::command::constraint
