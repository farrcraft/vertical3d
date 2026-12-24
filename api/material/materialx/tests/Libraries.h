/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/materialx/Libraries.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>

#include <expected>
#include <stdexcept>

namespace v3d::material::materialx::test {

/** MaterialX's standard libraries where the package installs them, read once for the suite. **/
inline const MaterialX::DocumentPtr& libraries() {
    static const MaterialX::DocumentPtr read = [] {
        std::expected<MaterialX::DocumentPtr, v3d::type::Failure> found = readLibraries(V3D_MATERIALX_LIBRARIES);
        if (!found) {
            throw std::runtime_error(found.error().reason);
        }
        return *found;
    }();
    return read;
}

};  // namespace v3d::material::materialx::test
