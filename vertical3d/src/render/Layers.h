/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>

#include <set>
#include <string>

namespace v3d::editor::render {

/**
 * The name a mesh's attribute has as a primvar.
 *
 * It is the attribute's own name, but for two kinds of name. A renderer gives some a meaning of
 * their own, such as N, st and Cs, and a RIB file cannot hold others, such as one with a space.
 * For either it is "layer_" and the name, with each byte RIB cannot hold as an underscore and
 * two hexadecimal digits.
 **/
std::string layerPrimvar(const std::string& attribute);

/**
 * The names of the mesh attributes a material reads: those its inputs name, the UVs its textures
 * name, and those its geompropvalue nodes name.
 **/
std::set<std::string> layersRead(const v3d::material::Material& material);

/**
 * A material that reads each mesh attribute by the name layerPrimvar() gives it.
 **/
v3d::material::Material readingPrimvars(const v3d::material::Material& material);

};  // namespace v3d::editor::render
