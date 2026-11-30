/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Gltf.h"

#include <api/interchange/GltfFile.h>
#include <api/interchange/Imported.h>
#include <api/interchange/internal/Reader.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

namespace v3d::interchange {

Read readGltf(const std::string& path) {
    const std::expected<GltfFile, v3d::type::Failure> file = GltfFile::open(path);
    if (!file) {
        return std::unexpected(file.error());
    }
    return internal::Reader(file->data()).read();
}

};  // namespace v3d::interchange
