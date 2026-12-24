/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Grouping.h>

#include <api/material/textures/Preset.h>
#include <api/material/textures/internal/Names.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures::internal {

Grouping::Grouping(const std::vector<boost::filesystem::path>& files, const std::vector<Preset>& presets) {
    std::vector<Candidate> candidates;
    for (const Preset& preset : presets) {
        const Names names(preset);
        std::map<std::string, Candidate> sets;
        for (std::size_t index = 0; index < files.size(); index++) {
            if (const std::optional<Names::Place> place = names.place(files[index].filename().string())) {
                Candidate& candidate = sets[lowered(place->set)];
                candidate.preset = &preset;
                candidate.members.emplace(index, *place);
            }
        }
        for (const auto& [name, candidate] : sets) {
            candidates.push_back(candidate);
        }
    }

    std::vector<bool> taken(files.size(), false);
    while (true) {
        const auto most = std::ranges::max_element(candidates, {}, [](const Candidate& candidate) { return candidate.members.size(); });
        if (most == candidates.end() || most->members.empty()) {
            break;
        }
        const Candidate chosen = std::move(*most);
        Group group { .name = chosen.members.begin()->second.set, .preset = chosen.preset };
        for (const auto& [index, place] : chosen.members) {
            group.members.push_back({ .file = files[index], .place = place });
            taken[index] = true;
            for (Candidate& candidate : candidates) {
                candidate.members.erase(index);
            }
        }
        groups_.push_back(group);
    }
    std::ranges::stable_sort(groups_, {}, &Group::name);
    for (std::size_t index = 0; index < files.size(); index++) {
        if (!taken[index]) {
            left_.push_back(files[index]);
        }
    }
}

const std::vector<Grouping::Group>& Grouping::groups() const noexcept {
    return groups_;
}

const std::vector<boost::filesystem::path>& Grouping::left() const noexcept {
    return left_;
}

};  // namespace v3d::material::textures::internal
