/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Blend.h"

#include <optional>
#include <string_view>

namespace v3d::editor::scene::item::flat {

/**
 **/
std::string_view name(Blend blend) noexcept {
    switch (blend) {
        case Blend::Normal:
            return "normal";
        case Blend::Additive:
            return "additive";
        case Blend::Multiply:
            return "multiply";
        case Blend::Screen:
            return "screen";
    }
    return {};
}

/**
 **/
std::optional<Blend> blendNamed(std::string_view text) noexcept {
    for (const Blend each : BLENDS) {
        if (name(each) == text) {
            return each;
        }
    }
    return std::nullopt;
}

};  // namespace v3d::editor::scene::item::flat
