/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Joint.h>

#include <array>
#include <optional>
#include <string_view>

/**
 * The parts of a cut-out figure that are items, each of which lies in a plane.
 **/
namespace v3d::editor::scene::item::flat {

/**
 * What a 2D joint takes from its parent's transform, which is one of the engine's five choices.
 **/
using Inherit = v3d::animation::rig::Joint::Inherit;

/**
 * Every choice, in the order a list offers them.
 **/
inline constexpr std::array<Inherit, 5> INHERITS = { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection };

/**
 * @return the word a script and a document name a choice by, such as "no_scale"
 **/
std::string_view name(Inherit inherit) noexcept;

/**
 * @return the choice a word names, or nothing for a word that names none
 **/
std::optional<Inherit> inheritNamed(std::string_view text) noexcept;

};  // namespace v3d::editor::scene::item::flat
