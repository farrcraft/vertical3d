/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

/*
 * The targets of a geometry's blend shapes. A target is an offset for each point, measured from
 * where the geometry has the point, and has a name. It is an attribute on the points, so whatever
 * changes the geometry's parts carries it. Every item that shows the geometry can blend with it.
 *
 * The held shape is where the points were before an edit that is to become a target. It is an
 * attribute on the points as well.
 *
 * Code that changes a mesh through these functions calls its touch().
 */
namespace v3d::editor::scene::deform {

/**
 * One value for each point, in the vertices' order.
 **/
using PerPoint = std::vector<glm::vec3>;

/**
 * @return whether an attribute of a name and a type is a target or a held shape, wherever its
 *         values are
 **/
bool reserved(std::string_view name, v3d::brep::Type type);

/**
 * @return the names of the targets, in the order they were added
 **/
std::vector<std::string> targetsOf(const v3d::brep::Attributes& attributes);

/**
 * @return the offsets of the target of a name, or null when there is none
 **/
const PerPoint* targetNamed(const v3d::brep::Attributes& attributes, const std::string& name);

/**
 * Add a target after the others.
 *
 * @param name one that no target has
 * @param offsets one for each point
 * @return nothing, or why it cannot be added: the name is empty or taken, or the offsets are not
 *         one for each point
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> addTarget(v3d::brep::BRep* mesh, const std::string& name, const PerPoint& offsets);

/**
 * Give a target another name, which no target has. It keeps its place among them.
 * @return whether there was a target to rename
 **/
bool renameTarget(v3d::brep::Attributes* attributes, const std::string& from, const std::string& to);

/**
 * @return whether there was a target of the name to take out
 **/
bool removeTarget(v3d::brep::Attributes* attributes, const std::string& name);

/**
 * @return where the points were when the shape was held, or null when none is held
 **/
const PerPoint* heldShape(const v3d::brep::Attributes& attributes);

/**
 * Hold the shape a mesh has, in place of any it held.
 * @return nothing, or why it cannot be held: another kind of attribute has the held shape's name
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> holdShape(v3d::brep::BRep* mesh);

/**
 * @return whether a shape was held to let go of
 **/
bool releaseShape(v3d::brep::Attributes* attributes);

};  // namespace v3d::editor::scene::deform
