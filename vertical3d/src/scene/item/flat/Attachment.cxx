/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attachment.h"

#include <cstdint>
#include <variant>
#include <vector>

namespace v3d::editor::scene::item::flat {

/**
 **/
const std::vector<std::int64_t>& Attachment::images() const {
    return *std::visit([](const auto& each) { return &each.images; }, shape);
}

};  // namespace v3d::editor::scene::item::flat
