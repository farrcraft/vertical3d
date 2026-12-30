/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/ri/internal/Attributes.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

#include "Document.h"
#include "Graph.h"
#include "Network.h"
#include "Shader.h"

namespace v3d::moya::ri::internal::shading {

Materials::Materials(scene::Scene * scene, Objects * made, Warnings * warnings) : scene_(scene), made_(made), warnings_(warnings), graph_(scene, made) {
}

const std::set<std::string> & Materials::own() {
    static const std::set<std::string> kNames { "shader", "language" };
    return kNames;
}

void Materials::reshade(Attributes * state) {
    state->material = boost::make_shared<scene::Handle>();
}

std::expected<void, v3d::type::Failure> Materials::admits(const scene::Schema & schema, const Shader & shader) {
    return Graph::admits(schema, shader.parameters, own());
}

scene::Handle Materials::shaderNode(const Shader & shader) {
    const scene::Handle node = graph_.node(shader.name, shader.name, "ri");
    graph_.inputs(node, shader.parameters, own());
    return node;
}

void Materials::displace(const scene::Handle & material, const Attributes & state) {
    if (!state.displacement.name.empty()) {
        scene_->set(material, "displacement", scene::Value::handle(shaderNode(state.displacement)));
    }
}

scene::Handle Materials::material(const Attributes & state, const std::string & shaderSearchPath) {
    if (!state.material->valid()) {
        *state.material = make(state, shaderSearchPath, {});
    }
    return *state.material;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path the shaders are on, then the name
void Materials::name(const Attributes & state, const std::string & shaderSearchPath, const std::string & name) {
    if (!state.material->valid()) {
        *state.material = make(state, shaderSearchPath, name);
    }
    named_.insert_or_assign(name, *state.material);
}

std::vector<scene::Handle> Materials::listed(const Attributes & state, const std::string & shaderSearchPath) {
    if (state.materials.empty()) {
        return { material(state, shaderSearchPath) };
    }
    std::vector<scene::Handle> list;
    list.reserve(state.materials.size());
    for (const std::string & name : state.materials) {
        const auto found = named_.find(name);
        if (found == named_.end() && !name.empty()) {
            warnings_->once("material " + name, "no material is named \"" + name + "\", so the faces of its slot have none");
        }
        list.push_back(found == named_.end() ? scene::Handle {} : found->second);
    }
    return list;
}

void Materials::clear() {
    named_.clear();
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path the shaders are on, then the name
scene::Handle Materials::make(const Attributes & state, const std::string & shaderSearchPath, const std::string & name) {
    const bool networked = std::ranges::any_of(state.network, [](const Network::Node & node) {
        return node.bxdf;
    });
    std::optional<Terminals> networkMade;
    if (networked) {
        Network network(scene_, made_, warnings_, state.network, shaderSearchPath);
        networkMade = network.terminals(state.surface.name);
    }
    if (networkMade) {
        const scene::Handle made = made_->make("material", made_->unique("material", name.empty() ? "material" : name));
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
        if (state.blend || networkMade->blend) {
            scene_->set(made, "blend", scene::Value::integer(1));
        }
        return made;
    }
    // a material and its nodes are named after the surface shader, whatever geometry made them
    const scene::Handle surface = shaderNode(state.surface);
    for (const auto & [input, value] : { std::pair { "Cs", state.colour }, std::pair { "Os", state.opacity } }) {
        if (!state.surface.parameters.has(input)) {
            graph_.input(surface, input, scene::Value::colour(value));
        }
    }
    const scene::Handle made = made_->make("material", made_->unique("material", name.empty() ? state.surface.name : name));
    scene_->set(made, "surface", scene::Value::handle(surface));
    displace(made, state);
    if (state.blend) {
        scene_->set(made, "blend", scene::Value::integer(1));
    }
    return made;
}

};  // namespace v3d::moya::ri::internal::shading
