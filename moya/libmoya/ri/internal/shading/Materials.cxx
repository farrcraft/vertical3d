/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/ri/internal/Attributes.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/primitives/Primvars.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <boost/make_shared.hpp>

#include "Document.h"
#include "Network.h"
#include "Shader.h"

namespace v3d::moya::ri::internal::shading {

Materials::Materials(scene::Scene * scene, Objects * made, Warnings * warnings) : scene_(scene), made_(made), warnings_(warnings) {
}

const std::set<std::string> & Materials::own() {
    static const std::set<std::string> kNames { "shader", "language" };
    return kNames;
}

void Materials::reshade(Attributes * state) {
    state->material = boost::make_shared<scene::Handle>();
}

std::expected<void, v3d::type::Failure> Materials::admits(const scene::Schema & schema, const Shader & shader) {
    return primitives::admits(schema, "shader", shader.parameters, own(), true);
}

scene::Handle Materials::shaderNode(const Shader & shader) {
    const scene::Handle node = made_->make("shader", made_->unique("shader", shader.name));
    scene_->set(node, "shader", scene::Value::string(shader.name));
    scene_->set(node, "language", scene::Value::string("ri"));
    primitives::declare(scene_, node, shader.parameters, own(), true);
    return node;
}

void Materials::displace(const scene::Handle & material, const Attributes & state) {
    if (!state.displacement.name.empty()) {
        scene_->set(material, "displacement", scene::Value::handle(shaderNode(state.displacement)));
    }
}

scene::Handle Materials::material(const Attributes & state) {
    if (state.material->valid()) {
        return *state.material;
    }
    const bool networked = std::ranges::any_of(state.network, [](const Network::Node & node) {
        return node.bxdf;
    });
    std::optional<Terminals> networkMade;
    if (networked) {
        Network network(scene_, made_, warnings_, state.network);
        networkMade = network.terminals(state.surface.name);
    }
    if (networkMade) {
        const scene::Handle made = made_->make("material", made_->unique("material", "material"));
        if (networkMade->surface) {
            scene_->set(made, "surface", scene::Value::handle(*networkMade->surface));
        }
        if (networkMade->displacement) {
            scene_->set(made, "displacement", scene::Value::handle(*networkMade->displacement));
        } else {
            displace(made, state);
        }
        if (networkMade->volume) {
            scene_->set(made, "volume", scene::Value::handle(*networkMade->volume));
        }
        *state.material = made;
        return made;
    }
    // a material and its nodes are named after the surface shader, whatever geometry made them
    const scene::Handle surface = shaderNode(state.surface);
    for (const auto & [input, value] : { std::pair { "Cs", state.colour }, std::pair { "Os", state.opacity } }) {
        if (!state.surface.parameters.has(input)) {
            scene_->declare(surface, scene::Declaration { .name = input, .type = scene::Type::Colour, .fallback = scene::Value::colour(value) });
        }
    }
    const scene::Handle made = made_->make("material", made_->unique("material", state.surface.name));
    scene_->set(made, "surface", scene::Value::handle(surface));
    displace(made, state);
    *state.material = made;
    return made;
}

};  // namespace v3d::moya::ri::internal::shading
