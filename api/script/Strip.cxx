/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Strip.h"

#include <api/script/internal/Eraser.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>

namespace v3d::script {

/**
 **/
std::expected<std::string, v3d::type::Failure> strip(std::string_view source) {
    internal::Eraser eraser(source);
    std::string code = eraser.run();
    if (!eraser.why().empty()) {
        const std::size_t where = std::min(eraser.where(), source.size());
        const std::string_view before = source.substr(0, where);
        const std::size_t line = static_cast<std::size_t>(std::count(before.begin(), before.end(), '\n')) + 1;
        const std::size_t start = before.rfind('\n');
        const std::size_t column = where - (start == std::string_view::npos ? 0 : start + 1) + 1;
        return v3d::type::fail(eraser.why(), v3d::type::Place{ .source = {}, .line = line, .column = column });
    }
    return code;
}

};  // namespace v3d::script
