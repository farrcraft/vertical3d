/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/ri/internal/shading/Graph.h>

#include <api/rib/Parameters.h>
#include <api/type/Failure.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/primitives/Primvars.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::moya::ri::internal::shading {

Graph::Graph(scene::Scene * scene, Objects * made) : scene_(scene), made_(made) {
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then what the node runs
scene::Handle Graph::node(const std::string & base, const std::string & shader, const std::string & language) {
    const scene::Handle out = made_->make("shader", made_->unique("shader", base));
    scene_->set(out, "shader", scene::Value::string(shader));
    scene_->set(out, "language", scene::Value::string(language));
    return out;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the two ends
void Graph::connect(const std::string & base, const scene::Handle & from, const std::string & output, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = made_->make("connection", made_->unique("connection", base));
    scene_->set(out, "from", scene::Value::handle(from));
    scene_->set(out, "to", scene::Value::handle(to));
    scene_->set(out, "input", scene::Value::string(input));
    if (!output.empty()) {
        scene_->set(out, "output", scene::Value::string(output));
    }
}

scene::Declaration Graph::declaration(const std::string & name, const scene::Value & value, std::uint32_t width) {
    return scene::Declaration { .name = name,
        .type = value.type(),
        .count = value.size() == width ? 1U : scene::Declaration::kAny,
        .width = width,
        .fallback = value,
        .interpolation = scene::Interpolation::Constant };
}

std::vector<scene::Declaration> Graph::declarations(const v3d::rib::ParameterList & parameters, const std::set<std::string> & except) {
    std::vector<scene::Declaration> out;
    for (const scene::Declaration & primvar : primitives::primvars(parameters, except)) {
        out.push_back(declaration(primvar.name, primvar.fallback, primvar.width));
    }
    return out;
}

void Graph::input(const scene::Handle & node, const std::string & name, const scene::Value & value, std::uint32_t width) {
    scene_->declare(node, declaration(name, value, width));
}

std::expected<void, v3d::type::Failure> Graph::admits(const scene::Handle & node, const std::string & name, const scene::Value & value,
    std::uint32_t width) const {
    return scene_->admits(node, declaration(name, value, width));
}

void Graph::inputs(const scene::Handle & node, const v3d::rib::ParameterList & parameters, const std::set<std::string> & except) {
    for (const scene::Declaration & declared : declarations(parameters, except)) {
        scene_->declare(node, declared);
    }
}

std::expected<void, v3d::type::Failure> Graph::admits(const scene::Schema & schema, const v3d::rib::ParameterList & parameters,
    const std::set<std::string> & except) {
    const std::optional<std::uint32_t> kind = schema.find("shader");
    if (!kind) {
        throw std::invalid_argument("the schema has no shader nodes");
    }
    for (const scene::Declaration & declared : declarations(parameters, except)) {
        if (std::expected<void, v3d::type::Failure> taken = schema.admits(*kind, declared); !taken) {
            return taken;
        }
    }
    return {};
}

};  // namespace v3d::moya::ri::internal::shading
