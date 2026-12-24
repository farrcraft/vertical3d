/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Write.h>

#include <api/colour/Config.h>
#include <api/material/Material.h>
#include <api/material/textures/Destination.h>
#include <api/material/textures/internal/Writer.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Written.h>
#include <api/type/Failure.h>

#include <expected>

namespace v3d::material::textures {

std::expected<Written, v3d::type::Failure> write(const Material& material, const Preset& preset, const Destination& destination,
    const v3d::colour::Config& colours) {
    return internal::Writer(material, preset, colours).write(destination);
}

};  // namespace v3d::material::textures
