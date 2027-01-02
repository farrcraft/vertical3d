/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::app::rig {

/**
 * What a command changes of a figure, or why there is none, which begins with what the command
 * does.
 **/
using Subjected = std::expected<command::figure::Change::Subject, v3d::type::Failure>;

/**
 * The 2D joint of a figure that a command's "joint" names. A figure with one joint at its top can
 * be named for that joint. Left out, it is the selected one, and the joint found fills it.
 * @param what what the command does, which begins a refusal
 **/
[[nodiscard]] std::expected<boost::shared_ptr<scene::item::flat::Joint>, v3d::type::Failure> jointNamed(const document::Document& document,
    script::Arguments* arguments, const std::string& what);

/**
 * The figure that "figure" names, by its own name or by that of one of its joints. Left out, it is
 * the figure the selection is in, which then fills the parameter.
 *
 * The skin is what "skin" names, for a command that takes one. Left out, it is empty and fills
 * nothing.
 **/
[[nodiscard]] Subjected figureNamed(const document::Document& document, script::Arguments* arguments, const std::string& what);

/**
 * The slot that "slot" names of the figure that figureNamed() finds. Left out, it is the one of the
 * figure's that is chosen, or its only one, or the only one on the joint that is selected alone.
 * It then fills the parameter. With several chosen, none is found.
 **/
[[nodiscard]] Subjected slotNamed(const document::Document& document, const selection::ChosenSlots& chosen, script::Arguments* arguments,
    const std::string& what);

/**
 * The region that "region" names of the slot that slotNamed() finds. Left out, it is the one
 * chosen with the slot, or what the slot shows, or its only one, which then fills it.
 **/
[[nodiscard]] Subjected regionNamed(const document::Document& document, const selection::ChosenSlots& chosen, script::Arguments* arguments,
    const std::string& what);

/**
 * Whether a command that takes a mesh item or a mesh of a figure acts on a figure's.
 *
 * It does when a parameter names one. With neither named, it does when a slot is chosen, and when
 * what is selected is a figure or its joints and no mesh item.
 *
 * @param what what the command does, which begins a refusal
 * @return whether it does, or why it cannot be told: both are named, or both are selected
 **/
[[nodiscard]] std::expected<bool, v3d::type::Failure> actsOnFigure(const document::Document& document, const selection::ChosenSlots& chosen,
    const script::Arguments& arguments, const std::string& what);

/**
 * Slots of figures as a script names them together: the figure's name, a slash and the slot's, as
 * "Puppet/arm".
 **/
std::vector<std::string> slotTexts(const std::vector<scene::item::flat::SlotSet>& slots);

/**
 * The slots some texts name.
 * @param what what the command does, which begins a refusal
 * @return the slots, each figure once, or why a text names none
 **/
[[nodiscard]] std::expected<std::vector<scene::item::flat::SlotSet>, v3d::type::Failure> slotsNamed(const scene::Scene& scene,
    const std::vector<std::string>& texts, const std::string& what);

/**
 * The chosen slots, each figure once.
 **/
std::vector<scene::item::flat::SlotSet> chosenSlots(const scene::Scene& scene, const selection::ChosenSlots& chosen);

/**
 * A text a command was given, or an empty one when it was left out, which fills nothing.
 **/
std::string textOf(script::Arguments* arguments, const std::string& name);

/**
 * The texts a command was given, or none when they were left out, which fills nothing.
 **/
std::vector<std::string> textsOf(script::Arguments* arguments, const std::string& name);

/**
 * A pair of numbers a command was given, or nothing when it was left out.
 **/
std::optional<glm::vec2> pairOf(const script::Arguments& arguments, std::string_view name);

/**
 * A color a command was given: red, green and blue, which are opaque, or those and an alpha.
 * @return nothing when it was left out or is of two numbers
 **/
std::optional<glm::vec4> colourOf(const script::Arguments& arguments, std::string_view name);

};  // namespace v3d::editor::app::rig
