/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string_view>

namespace v3d::ui::component::menu {
enum class ItemType : std::uint8_t {
    Unknown,
    Action,
    Submenu,
    Check,
    Radio,
    Input,
    NumericInput,
    KeyInput,
    Separator,
    Slider
};

constexpr ItemType stringToType(const std::string_view& typeName) {
    if (typeName == "action") {
        return ItemType::Action;
    }
    if (typeName == "submenu") {
        return ItemType::Submenu;
    }
    if (typeName == "check") {
        return ItemType::Check;
    }
    if (typeName == "radio") {
        return ItemType::Radio;
    }
    if (typeName == "input") {
        return ItemType::Input;
    }
    if (typeName == "numeric_input") {
        return ItemType::NumericInput;
    }
    if (typeName == "key_input") {
        return ItemType::KeyInput;
    }
    if (typeName == "separator") {
        return ItemType::Separator;
    }
    if (typeName == "slider") {
        return ItemType::Slider;
    }
    return  ItemType::Unknown;
}

/**
 * Whether choosing an item of a type captures a value into it, rather than sending its
 * command at once. A menu and a menu bar both ask this.
 **/
constexpr bool captures(ItemType type) {
    return type == ItemType::Input || type == ItemType::NumericInput || type == ItemType::KeyInput;
}
};  // namespace v3d::ui::component::menu
