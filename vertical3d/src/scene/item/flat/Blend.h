/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Slot.h>

#include <array>
#include <optional>
#include <string_view>

namespace v3d::editor::scene::item::flat {

/**
 * How a slot's parts are blended over what is drawn behind them, which is one of the engine's four
 * modes.
 **/
using Blend = v3d::animation::rig::Slot::Blend;

/**
 * Every mode, in the order a list offers them.
 **/
inline constexpr std::array<Blend, 4> BLENDS = { Blend::Normal, Blend::Additive, Blend::Multiply, Blend::Screen };

/**
 * @return the word a script and a document name a mode by, such as "additive"
 **/
std::string_view name(Blend blend) noexcept;

/**
 * @return the mode a word names, or nothing for a word that names none
 **/
std::optional<Blend> blendNamed(std::string_view text) noexcept;

};  // namespace v3d::editor::scene::item::flat
