/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shares.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Skinning.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Weighing.h"

namespace v3d::editor::command::skin {

using scene::deform::Skinning;
using v3d::brep::Index;
using v3d::brep::weight::Influence;
using v3d::brep::weight::Influences;

/**
 **/
std::expected<Shares, v3d::type::Failure> Shares::of(const v3d::brep::BRep& geometry, const Skinning& skinning, const Weighing& weighing) {
    Shares made;
    std::vector<Part>& parts = made.parts_;
    parts.assign(geometry.groups().size(), Part::Stays);
    for (const Skinning::Bind& bind : skinning.binds) {
        if (const std::optional<Index> place = v3d::brep::weight::groupNamed(geometry, bind.group)) {
            parts[*place] = weighing.groups.empty() ? Part::Made : Part::Rest;
        }
    }
    for (const std::string& group : weighing.locked) {
        const std::optional<Index> place = v3d::brep::weight::groupNamed(geometry, group);
        if (!place) {
            return v3d::type::fail("there is no weight group called " + group);
        }
        parts[*place] = Part::Stays;
    }
    for (const std::string& group : weighing.groups) {
        const std::optional<Index> place = v3d::brep::weight::groupNamed(geometry, group);
        if (!place) {
            return v3d::type::fail("there is no weight group called " + group);
        }
        if (parts[*place] == Part::Stays) {
            return v3d::type::fail("the weight group " + group + (std::ranges::find(weighing.locked, group) == weighing.locked.end() ?
                " follows no joint of the skin" : " is locked"));
        }
        parts[*place] = Part::Made;
    }
    for (const Skinning::Bind& bind : skinning.binds) {
        const std::optional<Index> place = v3d::brep::weight::groupNamed(geometry, bind.group);
        if (!place || parts[*place] == Part::Stays) {
            continue;
        }
        const auto held = std::ranges::find(made.followers_, bind.joint, &Follower::joint);
        if (held == made.followers_.end()) {
            made.followers_.push_back({ .joint = bind.joint, .groups = { *place } });
        } else {
            held->groups.push_back(*place);
        }
    }
    return made;
}

/**
 **/
const std::vector<Shares::Follower>& Shares::followers() const noexcept {
    return followers_;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - what the point had, then what it was given
Influences Shares::share(const Influences& held, const Influences& made) const {
    std::vector<float> given(parts_.size(), 0.0F);
    for (const Follower& follower : followers_) {
        const auto whole = std::ranges::find(made, follower.groups.front(), &Influence::group);
        const float each = whole == made.end() ? 0.0F : whole->weight / static_cast<float>(follower.groups.size());
        for (const Index group : follower.groups) {
            given[group] = each;
        }
    }
    float had = 0.0F;
    for (const Influence& influence : held) {
        if (parts_[influence.group] == Part::Stays) {
            given[influence.group] = influence.weight;
        } else if (parts_[influence.group] == Part::Rest) {
            had += influence.weight;
        }
    }
    // the rest keep the proportions they had, where the point is in any of them
    if (had > 0.0F) {
        float left = 0.0F;
        for (std::size_t group = 0; group < parts_.size(); group++) {
            if (parts_[group] == Part::Rest) {
                left += given[group];
                given[group] = 0.0F;
            }
        }
        for (const Influence& influence : held) {
            if (parts_[influence.group] == Part::Rest) {
                given[influence.group] = std::min(influence.weight / had * left, 1.0F);
            }
        }
    }
    Influences list;
    for (std::size_t group = 0; group < given.size(); group++) {
        if (given[group] > 0.0F) {
            list.push_back({ .group = static_cast<Index>(group), .weight = given[group] });
        }
    }
    return list;
}

};  // namespace v3d::editor::command::skin
