/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Input.h>
#include <api/material/Material.h>

#include <functional>
#include <string>

namespace v3d::editor::scene::look {

/**
 * What is given each input of a material: the definition of the shader or the node it is on, its
 * name, and what feeds it, which may be changed.
 *
 * @return whether the material keeps the input
 **/
using InputVisitor = std::function<bool(const std::string& definition, const std::string& name, v3d::material::Input* input)>;

/**
 * Give a visitor every input a material sets, on each terminal's shader and on each pattern node,
 * and take off those it does not keep.
 **/
void eachInput(v3d::material::Material* material, const InputVisitor& visit);

};  // namespace v3d::editor::scene::look
