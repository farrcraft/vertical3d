/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "OpenPbr.h"

#include <algorithm>
#include <span>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

#include "Type.h"

namespace v3d::material {

std::span<const Parameter> openPbr() {
    // MaterialX's definition of OpenPBR Surface, input by input; its suite holds the two together
    static const std::vector<Parameter> table {
        Parameter { .name = "base_weight", .type = Type::Float, .value = 1.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Base Weight", .lobe = "Base" },
        Parameter { .name = "base_color", .type = Type::Color3, .value = glm::vec3(0.8F, 0.8F, 0.8F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Base Color", .lobe = "Base" },
        Parameter { .name = "base_diffuse_roughness", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Base Diffuse Roughness", .lobe = "Base" },
        Parameter { .name = "base_metalness", .type = Type::Float, .value = 0.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Base Metalness", .lobe = "Base" },
        Parameter { .name = "specular_weight", .type = Type::Float, .value = 1.0F, .minimum = 0.0F, .softMaximum = 1.0F, .label = "Specular Weight", .lobe = "Specular" },
        Parameter { .name = "specular_color", .type = Type::Color3, .value = glm::vec3(1.0F, 1.0F, 1.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Specular Color", .lobe = "Specular" },
        Parameter { .name = "specular_roughness", .type = Type::Float, .value = 0.3F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Specular Roughness", .lobe = "Specular" },
        Parameter { .name = "specular_ior", .type = Type::Float, .value = 1.5F,
            .minimum = 0.0F, .softMinimum = 1.0F, .softMaximum = 3.0F, .label = "Specular Index of Refraction", .lobe = "Specular" },
        Parameter { .name = "specular_roughness_anisotropy", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Specular Anisotropy", .lobe = "Specular" },
        Parameter { .name = "transmission_weight", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Transmission Weight", .lobe = "Transmission" },
        Parameter { .name = "transmission_color", .type = Type::Color3, .value = glm::vec3(1.0F, 1.0F, 1.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Transmission Color", .lobe = "Transmission" },
        Parameter { .name = "transmission_depth", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .softMaximum = 1.0F, .label = "Transmission Depth", .lobe = "Transmission" },
        Parameter { .name = "transmission_scatter", .type = Type::Color3, .value = glm::vec3(0.0F, 0.0F, 0.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Transmission Scatter", .lobe = "Transmission" },
        Parameter { .name = "transmission_scatter_anisotropy", .type = Type::Float, .value = 0.0F,
            .minimum = -1.0F, .maximum = 1.0F, .label = "Transmission Anisotropy", .lobe = "Transmission" },
        Parameter { .name = "transmission_dispersion_scale", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Transmission Dispersion Scale", .lobe = "Transmission" },
        Parameter { .name = "transmission_dispersion_abbe_number", .type = Type::Float, .value = 20.0F,
            .minimum = 0.0F, .softMinimum = 9.0F, .softMaximum = 91.0F, .label = "Transmission Dispersion Abbe Number", .lobe = "Transmission" },
        Parameter { .name = "subsurface_weight", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Subsurface Weight", .lobe = "Subsurface" },
        Parameter { .name = "subsurface_color", .type = Type::Color3, .value = glm::vec3(0.8F, 0.8F, 0.8F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Subsurface Color", .lobe = "Subsurface" },
        Parameter { .name = "subsurface_radius", .type = Type::Float, .value = 1.0F,
            .minimum = 0.0F, .softMaximum = 1.0F, .label = "Subsurface Radius", .lobe = "Subsurface" },
        Parameter { .name = "subsurface_radius_scale", .type = Type::Color3, .value = glm::vec3(1.0F, 0.5F, 0.25F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Subsurface Radius Scale", .lobe = "Subsurface" },
        Parameter { .name = "subsurface_scatter_anisotropy", .type = Type::Float, .value = 0.0F,
            .minimum = -1.0F, .maximum = 1.0F, .label = "Subsurface Anisotropy", .lobe = "Subsurface" },
        Parameter { .name = "fuzz_weight", .type = Type::Float, .value = 0.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Fuzz Weight", .lobe = "Fuzz" },
        Parameter { .name = "fuzz_color", .type = Type::Color3, .value = glm::vec3(1.0F, 1.0F, 1.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Fuzz Color", .lobe = "Fuzz" },
        Parameter { .name = "fuzz_roughness", .type = Type::Float, .value = 0.5F, .minimum = 0.0F, .maximum = 1.0F, .label = "Fuzz Roughness", .lobe = "Fuzz" },
        Parameter { .name = "coat_weight", .type = Type::Float, .value = 0.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Coat Weight", .lobe = "Coat" },
        Parameter { .name = "coat_color", .type = Type::Color3, .value = glm::vec3(1.0F, 1.0F, 1.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Coat Color", .lobe = "Coat" },
        Parameter { .name = "coat_roughness", .type = Type::Float, .value = 0.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Coat Roughness", .lobe = "Coat" },
        Parameter { .name = "coat_roughness_anisotropy", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .maximum = 1.0F, .label = "Coat Anisotropy", .lobe = "Coat" },
        Parameter { .name = "coat_ior", .type = Type::Float, .value = 1.6F,
            .minimum = 0.0F, .softMinimum = 1.0F, .softMaximum = 3.0F, .label = "Coat Index of Refraction", .lobe = "Coat" },
        Parameter { .name = "coat_darkening", .type = Type::Float, .value = 1.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Coat Darkening", .lobe = "Coat" },
        Parameter { .name = "thin_film_weight", .type = Type::Float, .value = 0.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Thin Film Weight", .lobe = "Thin Film" },
        Parameter { .name = "thin_film_thickness", .type = Type::Float, .value = 0.5F,
            .minimum = 0.0F, .softMaximum = 1.0F, .label = "Thin Film Thickness", .lobe = "Thin Film" },
        Parameter { .name = "thin_film_ior", .type = Type::Float, .value = 1.4F,
            .minimum = 0.0F, .softMinimum = 1.0F, .softMaximum = 3.0F, .label = "Thin Film Index of Refraction", .lobe = "Thin Film" },
        Parameter { .name = "emission_luminance", .type = Type::Float, .value = 0.0F,
            .minimum = 0.0F, .softMaximum = 1000.0F, .label = "Emission Luminance", .lobe = "Emission" },
        Parameter { .name = "emission_color", .type = Type::Color3, .value = glm::vec3(1.0F, 1.0F, 1.0F),
            .minimum = 0.0F, .maximum = 1.0F, .label = "Emission Color", .lobe = "Emission" },
        Parameter { .name = "geometry_opacity", .type = Type::Float, .value = 1.0F, .minimum = 0.0F, .maximum = 1.0F, .label = "Opacity", .lobe = "Geometry" },
        Parameter { .name = "geometry_thin_walled", .type = Type::Boolean, .value = false, .uniform = true, .label = "Thin Walled", .lobe = "Geometry" },
        Parameter { .name = "geometry_normal", .type = Type::Vector3, .value = glm::vec3(0.0F), .geometry = "Nworld", .label = "Normal", .lobe = "Geometry" },
        Parameter { .name = "geometry_coat_normal", .type = Type::Vector3, .value = glm::vec3(0.0F), .geometry = "Nworld", .label = "Coat Normal", .lobe = "Geometry" },
        Parameter { .name = "geometry_tangent", .type = Type::Vector3, .value = glm::vec3(0.0F), .geometry = "Tworld", .label = "Tangent", .lobe = "Geometry" },
        Parameter { .name = "geometry_coat_tangent", .type = Type::Vector3, .value = glm::vec3(0.0F), .geometry = "Tworld", .label = "Coat Tangent", .lobe = "Geometry" },
    };
    return table;
}

const Parameter* openPbrInput(std::string_view name) {
    const std::span<const Parameter> table = openPbr();
    const auto found = std::ranges::find(table, name, &Parameter::name);
    return found == table.end() ? nullptr : &*found;
}

};  // namespace v3d::material
