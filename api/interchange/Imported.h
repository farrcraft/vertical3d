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
 * notes lists what the file held that the scene cannot describe and was left out, such as a skin
 * or a mesh of lines, one line each.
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
