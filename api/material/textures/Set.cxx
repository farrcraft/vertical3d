/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/Set.h>

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/type/Failure.h>

#include <expected>
#include <variant>

namespace v3d::material::textures {

std::expected<void, v3d::type::Failure> apply(const Set& set, Material* material) {
    if (!material->surface || material->surface->definition != kOpenPbrSurface) {
        return v3d::type::fail("the surface of the material " + material->name + " is not OpenPBR Surface, which a texture set is read into");
    }
    for (const auto& [name, input] : set.inputs) {
        if (std::holds_alternative<Constant>(input)) {
            material->surface->inputs.try_emplace(name, input);
        } else {
            material->surface->inputs.insert_or_assign(name, input);
        }
    }
    return {};
}

};  // namespace v3d::material::textures
