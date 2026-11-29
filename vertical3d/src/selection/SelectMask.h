/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace v3d::editor::selection {

/**
 * What a click selects.
 *
 * Exactly one is in force at a time. Object, Mesh, Light, Camera and Curve select whole items:
 * Object takes every kind, and each of the others takes only its own. Vertex, Edge and Face
 * select the components of meshes, Vertex selects the control points of curves as well, and
 * Handle selects the handles of Bezier curves. Whether an item is selected lives on the item,
 * and which of its parts are lives in the scene's components. The mask is the only thing
 * stopping two kinds of component being selected at once.
 **/
enum class SelectMask : std::uint8_t {
    Object,
    Vertex,
    Edge,
    Face,
    Mesh,
    Light,
    Camera,
    Curve,
    Handle
};

/**
 * @return whether the mask selects whole items rather than their components
 **/
bool selectsItems(SelectMask mask);

/**
 * @return whether the mask selects whole items of this kind
 **/
bool takes(SelectMask mask, scene::item::Item::Kind kind);

/**
 * A mask and the name the commands, the menus and scripts call it by.
 **/
struct NamedMask final {
    SelectMask mask;
    const char* name;
};

/**
 * @return every mask with its name, those selecting whole items first, in the order a menu
 *         lists them
 **/
std::span<const NamedMask> selectMasks();

/**
 * @param name the name selectMaskName() gives one of the masks
 * @param mask set to the mask named, and untouched if the name is not one of them
 * @return whether the name named a mask
 **/
bool selectMask(const std::string& name, SelectMask* mask);

/**
 * @return the name selectMask() accepts for this mask
 **/
const char* selectMaskName(SelectMask mask);

/**
 * @return the kind of part a component mask selects, or nothing for a mask that selects whole
 *         items
 **/
std::optional<scene::item::Component> componentOf(SelectMask mask);

};  // namespace v3d::editor::selection
