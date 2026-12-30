/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Places.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace v3d::editor::scene::figure {

/**
 **/
std::size_t Places::add(std::int64_t id) {
    const auto [at, fresh] = places_.try_emplace(id, ids_.size());
    if (fresh) {
        ids_.push_back(id);
    }
    return at->second;
}

/**
 **/
std::optional<std::size_t> Places::of(std::int64_t id) const {
    const auto found = places_.find(id);
    return found == places_.end() ? std::nullopt : std::optional<std::size_t>(found->second);
}

/**
 **/
const std::vector<std::int64_t>& Places::ids() const noexcept {
    return ids_;
}

};  // namespace v3d::editor::scene::figure
