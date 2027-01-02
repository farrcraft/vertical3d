/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <map>
#include <optional>
#include <string>

/*
 * What the rows of weights ask of a mesh, which is an item or one of a figure.
 */
namespace v3d::editor::control::rig {

/**
 * @return a text that no other mesh of the scene has, for the ids of the widgets that change it
 **/
std::string keyOf(const command::weight::Target& target);

/**
 * @param geometry the mesh's
 * @return the place of the group the views show the mesh by, or nothing when they show none
 **/
std::optional<v3d::brep::Index> chosenOf(const view::weight::Shown& shown, const command::weight::Target& target, const v3d::brep::BRep& geometry);

/**
 * @return the name of the joint that each group of a figure's mesh follows, by the group's name. A
 *         group that follows none is left out, and a mesh item has none here, since its skins say
 *         what its groups follow
 **/
std::map<std::string, std::string> followedBy(const command::weight::Target& target);

};  // namespace v3d::editor::control::rig
