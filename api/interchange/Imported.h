/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include "Scene.h"

namespace v3d::interchange {

/**
 * What a reader made of a file.
 *
 * notes lists, one line each, what the file held that the scene cannot describe and was left out,
 * such as a mesh of lines. It also names each mesh with targets or keyed points, and each node with
 * a skin or keyed weights, for a caller that shows a mesh at rest.
 **/
struct Imported {
    Scene scene;
    std::vector<std::string> notes;
};

/**
 * A file read as a scene, or why it could not be read.
 **/
using Read = std::expected<Imported, v3d::type::Failure>;

};  // namespace v3d::interchange
