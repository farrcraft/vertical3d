/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pick.h"

#include <api/ui/Immediate.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::control::deform {

/**
 **/
std::optional<std::size_t> pick(v3d::ui::Immediate* ui, const std::string& label, const std::vector<std::string>& names, std::size_t chosen) {
    int picked = chosen < names.size() ? static_cast<int>(chosen) : -1;
    if (!ui->combo(label, &picked, names) || picked < 0 || static_cast<std::size_t>(picked) >= names.size() || static_cast<std::size_t>(picked) == chosen) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(picked);
}

};  // namespace v3d::editor::control::deform
