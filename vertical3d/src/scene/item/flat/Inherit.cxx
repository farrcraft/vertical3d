/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Inherit.h"

#include <optional>
#include <string_view>

namespace v3d::editor::scene::item::flat {

/**
 **/
std::string_view name(Inherit inherit) noexcept {
    switch (inherit) {
        case Inherit::Normal:
            return "normal";
        case Inherit::OnlyTranslation:
            return "only_translation";
        case Inherit::NoRotationOrReflection:
            return "no_rotation_or_reflection";
        case Inherit::NoScale:
            return "no_scale";
        case Inherit::NoScaleOrReflection:
            return "no_scale_or_reflection";
    }
    return {};
}

/**
 **/
std::optional<Inherit> inheritNamed(std::string_view text) noexcept {
    for (const Inherit each : INHERITS) {
        if (name(each) == text) {
            return each;
        }
    }
    return std::nullopt;
}

};  // namespace v3d::editor::scene::item::flat
