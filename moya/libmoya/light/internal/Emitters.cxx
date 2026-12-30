/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/light/internal/Emitters.h>

#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/Slots.h>
#include <moya/libmoya/geometry/slot/Worn.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/surface/Geometry.h>
#include <moya/libmoya/kernel/surface/Instance.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::light::internal {

namespace {

/** Appends a value's bytes. **/
template <typename T>
void put(std::vector<std::uint8_t> & out, const T & value) {
    static_assert(std::is_trivially_copyable_v<T>);
    const std::size_t at = out.size();
    out.resize(at + sizeof(T));
    std::memcpy(&out[at], &value, sizeof(T));
}

/** Appends the values of a run of samples, and their times where there is more than one. **/
template <typename T>
void putSampled(std::vector<std::uint8_t> & out, const kernel::geometry::Sampled & held, const std::vector<T> & values, const std::vector<float> & times) {
    put(out, held.count);
    put(out, held.samples);
    for (std::uint32_t i = 0; i < held.count * held.samples; ++i) {
        put(out, values[held.first + i]);
    }
    for (std::uint32_t sample = 0; held.samples > 1U && sample < held.samples; ++sample) {
        put(out, times[held.times + sample]);
    }
}

/** Appends a quadric's dimensions. **/
void putQuadric(std::vector<std::uint8_t> & out, const kernel::geometry::primitive::Quadric & quadric) {
    put(out, quadric.shape);
    for (const float value : { quadric.radius, quadric.minorRadius, quadric.zmin, quadric.zmax, quadric.height, quadric.phimin, quadric.phimax, quadric.thetamax }) {
        put(out, value);
    }
    put(out, quadric.point1);
    put(out, quadric.point2);
}

/** Appends what a shaded light's material emits by: its program, and its group's description. **/
void putShaded(std::vector<std::uint8_t> & out, const geometry::Prototypes & prototypes, const Shading & shading, std::uint32_t material) {
    const kernel::surface::Material & held = shading.surfaces.materials[material];
    const kernel::program::Program & program = held.program;
    put(out, program.count);
    for (std::uint32_t i = 0; i < program.count; ++i) {
        put(out, shading.surfaces.instructions[program.instructions + i]);
    }
    put(out, program.size);
    for (std::uint32_t i = 0; i < program.size; ++i) {
        put(out, shading.surfaces.programValues[program.values + i]);
    }
    std::string text;
    if (held.closured != 0U && held.closureGroup < prototypes.oslGroups.size() && prototypes.oslGroups[held.closureGroup]) {
        text = prototypes.oslGroups[held.closureGroup]->text();
    }
    put(out, text.size());
    out.insert(out.end(), text.begin(), text.end());
}

/**
 * Appends what a material a geometry's faces take emits and encloses, with the slots that take it,
 * or nothing for one that does neither. It gives whether a light sample may draw a light of the
 * material's, which depends on where the geometry stands.
 **/
bool putMaterial(std::vector<std::uint8_t> & out, const geometry::Prototypes & prototypes, const Shading & shading, const geometry::slot::Worn & worn,
    const std::vector<std::uint32_t> & placed) {
    kernel::light::Light glowing;
    const bool glows = materialEmitter(prototypes, shading, worn.material, placed, glowing);
    const bool encloses = worn.material < shading.surfaces.materials.size && shading.surfaces.materials[worn.material].encloses();
    if (!glows && !encloses) {
        return false;
    }
    put(out, worn.material);
    put(out, worn.slots.size());
    for (const std::uint32_t slot : worn.slots) {
        put(out, slot);
    }
    put(out, glows);
    if (glows) {
        put(out, glowing.colour);
        put(out, glowing.scale);
        put(out, glowing.twoSided);
        put(out, glowing.shaded);
        put(out, glowing.lightless);
        if (glowing.shaded && !glowing.lightless) {
            putShaded(out, prototypes, shading, worn.material);
        }
    }
    put(out, encloses);
    if (encloses) {
        put(out, shading.surfaces.materials[worn.material].medium.emission);
    }
    return encloses || !glowing.lightless;
}

/** Whether a material some of a geometry's faces take has its emission shaded where it is met. **/
bool shades(const kernel::surface::Surfaces & surfaces, const std::vector<geometry::slot::Worn> & worn) {
    return std::ranges::any_of(worn, [&surfaces](const geometry::slot::Worn & each) {
        return each.material < surfaces.materials.size && surfaces.materials[each.material].emissive != 0U;
    });
}

/** Appends a geometry's primvars, with their values as shading reads them. **/
void putPrimvars(std::vector<std::uint8_t> & out, const kernel::surface::Surfaces & surfaces, std::uint32_t placed) {
    const kernel::surface::Geometry & shape = surfaces.geometries[placed];
    put(out, shape.primvarCount);
    for (std::uint32_t i = shape.primvars; i < shape.primvars + shape.primvarCount; ++i) {
        const kernel::surface::Primvar & primvar = surfaces.primvars[i];
        // a primvar's values run up to the next one's first
        const std::uint32_t end = i + 1U < surfaces.primvars.size ? surfaces.primvars[i + 1U].first : surfaces.values.size;
        put(out, primvar.name);
        put(out, primvar.components);
        put(out, primvar.perPrimitive);
        put(out, end - primvar.first);
        for (std::uint32_t at = primvar.first; at < end; ++at) {
            put(out, surfaces.values[at]);
        }
    }
}

/**
 * Appends what a geometry's light samples are drawn on. It is the transformations of the instances
 * that place it and its points or dimensions. Where a material of it glows, it is its faces' slots
 * too.
 **/
void putPlaced(std::vector<std::uint8_t> & out, const geometry::Prototypes & prototypes, const geometry::Geometry & shape, const std::vector<std::uint32_t> & placed,
    bool glows) {
    if (glows && shape.slots != kernel::surface::kNoSlots) {
        for (std::uint32_t primitive = 0; primitive < shape.count; ++primitive) {
            put(out, prototypes.slots[shape.slots + primitive]);
        }
    }
    for (const std::uint32_t level : placed) {
        const geometry::Instance & instance = prototypes.instances[level];
        put(out, instance.transform);
        put(out, static_cast<std::uint32_t>(instance.keys.size()));
        for (const kernel::geometry::Key & key : instance.keys) {
            put(out, key);
        }
    }
    put(out, shape.count);
    putSampled(out, shape.points, prototypes.points, prototypes.times);
    put(out, shape.quadric.count);
    put(out, shape.quadric.samples);
    for (std::uint32_t i = 0; i < shape.quadric.count * shape.quadric.samples; ++i) {
        putQuadric(out, prototypes.quadrics[shape.quadric.first + i]);
    }
    for (std::uint32_t sample = 0; shape.quadric.samples > 1U && sample < shape.quadric.samples; ++sample) {
        put(out, prototypes.times[shape.quadric.times + sample]);
    }
}

};  // namespace

void chains(const geometry::Prototypes & prototypes, const std::vector<std::uint32_t> & members, std::vector<std::uint32_t> & chain,
    const std::function<void(const std::vector<std::uint32_t> &, std::uint32_t)> & found) {
    if (chain.size() == kernel::geometry::kInstanceDepth) {
        return;
    }
    for (const std::uint32_t member : members) {
        const geometry::Instance & instance = prototypes.instances[member];
        chain.push_back(member);
        if (instance.kind == geometry::Prototype::Group) {
            chains(prototypes, prototypes.groups[instance.prototype].instances, chain, found);
        } else if (instance.kind == geometry::Prototype::Geometry) {
            found(chain, instance.prototype);
        }
        chain.pop_back();
    }
}

std::uint32_t namingOf(const geometry::Prototypes & prototypes, const std::vector<std::uint32_t> & placed) {
    for (auto level = placed.rbegin(); level != placed.rend(); ++level) {
        if (!prototypes.instances[*level].materials.empty()) {
            return *level;
        }
    }
    return kernel::surface::kNoInstance;
}

bool materialEmitter(const geometry::Prototypes & prototypes, const Shading & shading, std::uint32_t material, const std::vector<std::uint32_t> & placed,
    kernel::light::Light & out) {
    if (material == kernel::surface::kNoMaterial || material >= shading.surfaces.materials.size) {
        return false;
    }
    const kernel::surface::Material & held = shading.surfaces.materials[material];
    out = kernel::light::Light {};
    out.camera = true;
    out.object = true;
    out.material = material;
    out.twoSided = prototypes.instances[placed.back()].doubleSided;
    out.lightless = std::ranges::any_of(placed, [&prototypes](std::uint32_t level) { return prototypes.instances[level].lightless; });
    if (held.emissive != 0U) {
        out.shaded = true;
        if (held.closured == 0U) {
            return held.layered != 0U || held.flattened != 0U;
        }
        const bool groups = shading.textures.run != nullptr && held.closureGroup < prototypes.oslGroups.size();
        return groups && prototypes.oslGroups[held.closureGroup] && prototypes.oslGroups[held.closureGroup]->emits();
    }
    if ((held.layered == 0U && held.flattened == 0U) || !(held.surface.emissionLuminance > 0.0F)) {
        return false;
    }
    out.colour = held.surface.emissionColour;
    out.scale = held.surface.emissionLuminance;
    return true;
}

std::map<std::uint32_t, scene::Handle> meshEmitters(const scene::Scene & scene) {
    std::vector<scene::Handle> meshLights = scene.objects("meshLight");
    std::sort(meshLights.begin(), meshLights.end(), [](const scene::Handle & left, const scene::Handle & right) { return left.index < right.index; });
    std::map<std::uint32_t, scene::Handle> out;
    for (const scene::Handle & handle : meshLights) {
        if (const std::optional<scene::Handle> named = scene.target(handle, "geometry")) {
            out.emplace(named->index, handle);
        }
    }
    return out;
}

std::vector<std::uint8_t> emitting(const geometry::Prototypes & prototypes, const std::map<std::uint32_t, scene::Handle> & named, const Shading & shading) {
    std::vector<std::uint8_t> out;
    put(out, prototypes.open);
    put(out, prototypes.close);
    const geometry::slot::Slots slots(prototypes);
    std::vector<std::uint32_t> chain;
    chains(prototypes, prototypes.world.instances, chain, [&](const std::vector<std::uint32_t> & placed, std::uint32_t at) {
        const geometry::Geometry & shape = prototypes.geometries[at];
        const auto naming = named.find(shape.id);
        std::vector<std::uint8_t> shining;
        bool drawn = naming != named.end();
        const std::vector<geometry::slot::Worn> worn = slots.worn(at, namingOf(prototypes, placed));
        for (const geometry::slot::Worn & each : worn) {
            drawn = putMaterial(shining, prototypes, shading, each, placed) || drawn;
        }
        if (naming == named.end() && shining.empty()) {
            return;
        }
        put(out, at);
        put(out, naming == named.end() ? scene::Handle {} : naming->second);
        put(out, shining.size());
        out.insert(out.end(), shining.begin(), shining.end());
        put(out, shape.form);
        put(out, static_cast<std::uint32_t>(placed.size()));
        for (const std::uint32_t level : placed) {
            put(out, prototypes.instances[level].id);
        }
        put(out, drawn);
        if (!drawn) {
            return;
        }
        putPlaced(out, prototypes, shape, placed, !shining.empty());
        if (shades(shading.surfaces, worn)) {
            putPrimvars(out, shading.surfaces, at);
        }
    });
    return out;
}

};  // namespace v3d::moya::light::internal
