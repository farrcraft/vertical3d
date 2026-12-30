/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

#include "Staged.h"

/** What the cases of blended materials share: a sheet that shows its own colours, a lit one. **/
namespace v3d::moya::tracing::blends {

/** What a sheet gives: the light it adds, the share of each channel it passes, and its opacity. **/
struct Mode {
    glm::vec3 adds { 0.0F };
    glm::vec3 passes { 1.0F };
    float opacity { 1.0F };
};

/** A thin OpenPBR sheet of a mode, which bends and reflects nothing. It is blended when marked. **/
inline scene::Handle sheet(Staged & staged, const std::string & name, const Mode & mode, bool marked = true) {
    const scene::Handle out = staged.material(name,
        { { "transmission_weight", scene::Value::number(1.0F) }, { "transmission_color", scene::Value::colour(mode.passes) },
            { "specular_ior", scene::Value::number(1.0F) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(1.0F) }, { "emission_color", scene::Value::colour(mode.adds) },
            { "geometry_opacity", scene::Value::number(mode.opacity) }, { "geometry_thin_walled", scene::Value::integer(1) } });
    staged.made.set(out, "blend", scene::Value::integer(marked ? 1 : 0));
    return out;
}

/** A MaterialX node of a definition with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its definition
inline scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition,
    const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/** Connects one node's output to an input of another. **/
inline void connect(scene::Scene & scene, const scene::Handle & from, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = scene.create("connection", std::to_string(from.index) + " to " + input + " of " + std::to_string(to.index));
    scene.set(out, "from", scene::Value::handle(from));
    scene.set(out, "to", scene::Value::handle(to));
    scene.set(out, "input", scene::Value::string(input));
}

/** A blended sheet the scene lights: the sum of a matte node of a colour and a clear thin one. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the matte's colour, then the clear one's
inline scene::Handle lit(Staged & staged, const std::string & name, const glm::vec3 & matte, const glm::vec3 & passes, bool marked = true) {
    const scene::Handle base = node(staged.made, name + " matte", "ND_oren_nayar_diffuse_bsdf", { { "color", scene::Value::colour(matte) } });
    const scene::Handle clear = node(staged.made, name + " clear", "ND_dielectric_bsdf",
        { { "tint", scene::Value::colour(passes) }, { "ior", scene::Value::number(1.0F) }, { "scatter_mode", scene::Value::string("T") } });
    const scene::Handle sum = node(staged.made, name + " sum", "ND_add_bsdf", {});
    connect(staged.made, base, sum, "in1");
    connect(staged.made, clear, sum, "in2");
    const scene::Handle surface = node(staged.made, name, "ND_surface", { { "thin_walled", scene::Value::integer(1) } });
    connect(staged.made, sum, surface, "bsdf");
    const scene::Handle out = staged.made.create("material", name);
    staged.made.set(out, "surface", scene::Value::handle(surface));
    staged.made.set(out, "blend", scene::Value::integer(marked ? 1 : 0));
    return out;
}

/** A square about z of a half-side at a depth, two-sided, with a material. Gives its instance. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the depth, then the half-side
inline scene::Handle card(Staged & staged, const std::string & name, float depth, const scene::Handle & material, float half = 3.0F) {
    const std::vector<glm::vec3> points { { -half, -half, 0.0F }, { half, -half, 0.0F }, { half, half, 0.0F }, { -half, -half, 0.0F }, { half, half, 0.0F },
        { -half, half, 0.0F } };
    const scene::Handle out = instanced(staged.made, name, mesh(staged.made, name, points), {}, moved(0.0F, 0.0F, depth));
    staged.made.set(out, "material", scene::Value::handle(material));
    staged.made.set(out, "doubleSided", scene::Value::integer(1));
    return out;
}

};  // namespace v3d::moya::tracing::blends
