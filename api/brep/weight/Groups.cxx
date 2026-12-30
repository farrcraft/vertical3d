/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Groups.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Influence.h"

namespace v3d::brep::weight {

namespace {

/**
 * The words that name a side, each beside its opposite.
 **/
constexpr std::array<std::pair<std::string_view, std::string_view>, 5> SIDES = { { { "l", "r" }, { "L", "R" }, { "left", "right" },
{ "Left", "Right" }, { "LEFT", "RIGHT" } } };

bool isSmall(char letter) {
    return letter >= 'a' && letter <= 'z';
}

bool isCapital(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

bool isDigit(char letter) {
    return letter >= '0' && letter <= '9';
}

/**
 * @return the word for the other side, or an empty one for a word that names no side
 **/
std::string_view otherSide(std::string_view word) {
    for (const auto& [left, right] : SIDES) {
        if (word == left) {
            return right;
        }
        if (word == right) {
            return left;
        }
    }
    return {};
}

/**
 * Whether a group can take a name, which is one no other group has.
 *
 * @param own the place of the group the name is for, whose own name does not count as taken
 **/
std::expected<void, v3d::type::Failure> nameable(const BRep& mesh, const std::string& name, std::size_t own) {
    if (name.empty()) {
        return v3d::type::fail("a weight group needs a name");
    }
    const std::optional<Index> found = groupNamed(mesh, name);
    if (found && *found != own) {
        return v3d::type::fail("the mesh already has a weight group " + name);
    }
    return {};
}

/**
 * Renumber the groups in every point's list.
 *
 * @param places the new place of each group, or INVALID_ID for a group the points leave
 **/
void renumber(BRep* mesh, const std::vector<Index>& places) {
    std::vector<Influences>* lists = mesh->attributes().values<Influences>(Attributes::WEIGHTS);
    if (lists == nullptr) {
        return;
    }
    for (Influences& list : *lists) {
        for (Influence& influence : list) {
            influence.group = places[influence.group];
        }
        std::erase_if(list, [](const Influence& influence) { return influence.group == INVALID_ID; });
        std::ranges::sort(list, std::ranges::less{}, &Influence::group);
    }
}

/**
 * Nothing when the points' groups can be renumbered, or why they cannot.
 **/
std::expected<void, v3d::type::Failure> renumberable(const BRep& mesh) {
    const Layer* layer = mesh.attributes().find(Attributes::WEIGHTS);
    if (layer != nullptr && layer->type != Type::Weights) {
        return v3d::type::fail("the mesh's weights attribute is of another type");
    }
    return {};
}

};  // namespace

/**
 **/
std::optional<Index> groupNamed(const BRep& mesh, std::string_view name) {
    const std::vector<std::string>& groups = mesh.groups();
    const auto found = std::ranges::find(groups, name);
    if (found == groups.end()) {
        return std::nullopt;
    }
    return static_cast<Index>(found - groups.begin());
}

/**
 **/
std::expected<Index, v3d::type::Failure> addGroup(BRep& mesh, const std::string& name) {
    const std::size_t place = mesh.groups().size();
    if (auto free = nameable(mesh, name, place); !free) {
        return std::unexpected(free.error());
    }
    mesh.groups().push_back(name);
    mesh.touch();
    return static_cast<Index>(place);
}

/**
 **/
std::expected<void, v3d::type::Failure> renameGroup(BRep& mesh, Index group, const std::string& name) {
    if (group >= mesh.groups().size()) {
        return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
    }
    if (auto free = nameable(mesh, name, group); !free) {
        return free;
    }
    if (mesh.groups()[group] != name) {
        mesh.groups()[group] = name;
        mesh.touch();
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> reorderGroups(BRep& mesh, const std::vector<Index>& order) {
    const std::vector<std::string>& groups = mesh.groups();
    if (order.size() != groups.size()) {
        return v3d::type::fail("the order has " + std::to_string(order.size()) + " weight groups, and the mesh has " + std::to_string(groups.size()));
    }
    std::vector<Index> places(groups.size(), INVALID_ID);
    std::vector<std::string> names;
    names.reserve(groups.size());
    for (const Index group : order) {
        if (group >= groups.size()) {
            return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
        }
        if (places[group] != INVALID_ID) {
            return v3d::type::fail("the order names weight group " + groups[group] + " twice");
        }
        places[group] = static_cast<Index>(names.size());
        names.push_back(groups[group]);
    }
    if (auto fits = renumberable(mesh); !fits) {
        return fits;
    }
    if (std::ranges::is_sorted(order)) {
        return {};
    }
    renumber(&mesh, places);
    mesh.groups() = std::move(names);
    mesh.touch();
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> removeGroup(BRep& mesh, Index group) {
    if (group >= mesh.groups().size()) {
        return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
    }
    if (auto fits = renumberable(mesh); !fits) {
        return fits;
    }
    std::vector<Index> places(mesh.groups().size(), INVALID_ID);
    for (Index place = 0; place < places.size(); place++) {
        if (place != group) {
            places[place] = place < group ? place : place - 1;
        }
    }
    renumber(&mesh, places);
    mesh.groups().erase(mesh.groups().begin() + static_cast<std::ptrdiff_t>(group));
    if (mesh.groups().empty()) {
        mesh.attributes().remove(Attributes::WEIGHTS);
    }
    mesh.touch();
    return {};
}

/**
 **/
std::optional<std::string> oppositeOf(std::string_view name) {
    for (std::size_t start = 0; start < name.size();) {
        if (!isSmall(name[start]) && !isCapital(name[start])) {
            start++;
            continue;
        }
        std::size_t end = start + 1;
        while (end < name.size() && (isSmall(name[end]) || (isCapital(name[end]) && !isSmall(name[end - 1])))) {
            end++;
        }
        const std::string_view other = otherSide(name.substr(start, end - start));
        const bool numbered = end - start == 1 && end < name.size() && isDigit(name[end]);
        if (!other.empty() && !numbered) {
            std::string turned(name.substr(0, start));
            turned += other;
            turned += name.substr(end);
            return turned;
        }
        start = end;
    }
    return std::nullopt;
}

};  // namespace v3d::brep::weight
