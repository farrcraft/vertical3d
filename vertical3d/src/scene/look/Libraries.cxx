/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Libraries.h"

#include <api/material/materialx/Definitions.h>
#include <api/material/materialx/Libraries.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>

#include <expected>

namespace v3d::editor::scene::look {

/**
 **/
const std::expected<MaterialX::DocumentPtr, v3d::type::Failure>& libraries() {
    static const std::expected<MaterialX::DocumentPtr, v3d::type::Failure> read =
        v3d::material::materialx::readLibraries(v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory);
    return read;
}

/**
 **/
const v3d::material::materialx::Definitions& definitions() {
    static const v3d::material::materialx::Definitions read(libraries() ? *libraries() : MaterialX::createDocument());
    return read;
}

};  // namespace v3d::editor::scene::look
