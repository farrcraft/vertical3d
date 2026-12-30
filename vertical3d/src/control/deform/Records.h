/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Stack.h>

#include <string>
#include <vector>

#include "Record.h"

#include <glm/vec4.hpp>

namespace v3d::editor::control::deform {

/**
 * The colour a deformer's icon is tinted.
 **/
constexpr glm::vec4 TINT{ 0.878F, 0.482F, 0.620F, 1.0F };

/**
 * @return the source of a kind's icon. A kind the editor does not ship has the icon of any deformer
 **/
std::string iconOf(const scene::deform::Kind& kind);

Record recordOf(const scene::deform::Deformer& deformer);

/**
 * @return the deformers of a stack, in the order they run
 **/
std::vector<Record> recordsOf(const scene::deform::Stack& stack);

};  // namespace v3d::editor::control::deform
