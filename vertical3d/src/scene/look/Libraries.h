/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/materialx/Definitions.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>

#include <expected>

namespace v3d::editor::scene::look {

/**
 * MaterialX's standard libraries, as moya's run-time directory holds them, or why they cannot be
 * read. They are read the first time anything asks for them, and are the same for the whole run.
 **/
const std::expected<MaterialX::DocumentPtr, v3d::type::Failure>& libraries();

/**
 * The node definitions of those libraries, which are none when they cannot be read.
 **/
const v3d::material::materialx::Definitions& definitions();

};  // namespace v3d::editor::scene::look
