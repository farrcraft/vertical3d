/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "prim/Material.h"
#include "prim/Placing.h"
#include "Setter.h"

namespace v3d::moya::hydra {

namespace {

/** Whether two declarations of an input declare it alike, its count and value included. **/
bool sameAs(const scene::Declaration & one, const scene::Declaration & other) {
    return one.type == other.type && one.width == other.width && one.count == other.count && one.interpolation == other.interpolation &&
        one.fallback == other.fallback;
}

};  // namespace

Materials::Materials(scene::Scene & scene, Setter & setter) : scene_(scene), setter_(setter) {
}

bool Materials::read(const PXR_NS::SdfPath & path, const prim::Material & material) {
    auto [held, fresh] = materials_.try_emplace(path);
    Shading & shading = held->second;
    if (fresh) {
        shading.material = scene_.create("material", path.GetString());
    }
    bool edited = unshade(shading, material);
    edited = shade(shading, material) || edited;
    edited = link(shading, material) || edited;
    return fresh || edited;
}

bool Materials::remove(const PXR_NS::SdfPath & path) {
    const auto held = materials_.find(path);
    if (held == materials_.end()) {
        return false;
    }
    drop(held);
    return true;
}

bool Materials::removeUnder(const PXR_NS::SdfPath & path) {
    bool removed = false;
    for (auto shading = materials_.begin(); shading != materials_.end();) {
        if (shading->first.HasPrefix(path)) {
            const auto next = std::next(shading);
            drop(shading);
            shading = next;
            removed = true;
        } else {
            ++shading;
        }
    }
    return removed;
}

std::optional<scene::Handle> Materials::find(const PXR_NS::SdfPath & path) const {
    const auto held = materials_.find(path);
    return held == materials_.end() ? std::nullopt : std::optional<scene::Handle>(held->second.material);
}

std::optional<scene::Handle> Materials::boundTo(const PXR_NS::SdfPath & prim, const prim::Placing::Bindings & bindings, const std::vector<std::string> & purposes) const {
    for (const std::string & purpose : purposes) {
        const auto bound = bindings.find(purpose);
        if (bound == bindings.end()) {
            continue;
        }
        if (const std::optional<scene::Handle> material = find(bound->second)) {
            return material;
        }
        setter_.warn("hdMoya: " + prim.GetString() + " is bound to " + bound->second.GetString() + ", which is no material, so it names none");
        return scene::Handle {};
    }
    return std::nullopt;
}

std::vector<PXR_NS::SdfPath> Materials::paths() const {
    std::vector<PXR_NS::SdfPath> held;
    held.reserve(materials_.size());
    for (const auto & [path, shading] : materials_) {
        held.push_back(path);
    }
    return held;
}

bool Materials::unshade(Shading & shading, const prim::Material & material) {
    bool edited = false;
    std::set<std::string> gone;
    for (const auto & [name, node] : shading.nodes) {
        const auto read = std::ranges::find(material.nodes, name, &prim::Material::Node::name);
        const auto lost = [&read](const auto & declared) {
            return std::ranges::none_of(read->inputs, [&declared](const scene::Declaration & input) { return input.name == declared.first; });
        };
        if (read == material.nodes.end() || read->shader != node.shader || std::ranges::any_of(node.declared, lost)) {
            gone.insert(name);
        }
    }
    // a connection goes before the nodes it joins, and with the network that no longer holds it
    for (auto linked = shading.connections.begin(); linked != shading.connections.end();) {
        const bool kept = !gone.contains(linked->second.from) && !gone.contains(linked->second.to) &&
            std::ranges::any_of(material.connections, [&linked](const prim::Material::Connection & one) { return one.name == linked->first; });
        if (kept) {
            ++linked;
            continue;
        }
        scene_.remove(linked->second.handle);
        linked = shading.connections.erase(linked);
        edited = true;
    }
    for (const std::string & name : gone) {
        scene_.remove(shading.nodes.at(name).handle);
        shading.nodes.erase(name);
        edited = true;
    }
    return edited;
}

bool Materials::shade(Shading & shading, const prim::Material & material) {
    bool edited = false;
    for (const prim::Material::Node & node : material.nodes) {
        auto held = shading.nodes.find(node.name);
        if (held == shading.nodes.end()) {
            try {
                held = shading.nodes.emplace(node.name, Shaded { .handle = scene_.create("shader", node.name), .shader = node.shader, .set = {}, .declared = {} }).first;
            } catch (const std::invalid_argument & refused) {
                // a node of another material's name, which the scene holds already
                setter_.warn("hdMoya: could not make the shader " + node.name + " - " + refused.what());
                continue;
            }
            edited = true;
        }
        Shaded & shaded = held->second;
        const scene::build::Parameters parameters { { "shader", scene::Value::string(node.shader) }, { "language", scene::Value::string(node.language) } };
        edited = setter_.assign(shaded.handle, shaded.set, parameters) || edited;
        for (const scene::Declaration & input : node.inputs) {
            const auto declared = shaded.declared.find(input.name);
            if (declared != shaded.declared.end() && sameAs(declared->second, input)) {
                continue;
            }
            try {
                // declaring an input again replaces it, its value its fallback
                scene_.declare(shaded.handle, input);
            } catch (const std::invalid_argument & refused) {
                // an input of a parameter's name, as a node's input called shader would be
                setter_.warn("hdMoya: the shader " + node.name + " could not take its input " + input.name + " - " + refused.what());
                continue;
            }
            shaded.declared.insert_or_assign(input.name, input);
            edited = true;
        }
    }
    return edited;
}

bool Materials::link(Shading & shading, const prim::Material & material) {
    bool edited = false;
    for (const prim::Material::Connection & connection : material.connections) {
        const auto from = shading.nodes.find(connection.from);
        const auto to = shading.nodes.find(connection.to);
        if (from == shading.nodes.end() || to == shading.nodes.end()) {
            continue;
        }
        auto held = shading.connections.find(connection.name);
        if (held == shading.connections.end()) {
            try {
                held = shading.connections.emplace(connection.name, Linked { .handle = scene_.create("connection", connection.name), .from = {}, .to = {}, .set = {} }).first;
            } catch (const std::invalid_argument & refused) {
                setter_.warn("hdMoya: could not make the connection " + connection.name + " - " + refused.what());
                continue;
            }
            edited = true;
        }
        held->second.from = connection.from;
        held->second.to = connection.to;
        const scene::build::Parameters parameters { { "from", scene::Value::handle(from->second.handle) }, { "output", scene::Value::string(connection.output) },
            { "to", scene::Value::handle(to->second.handle) }, { "input", scene::Value::string(connection.input) } };
        edited = setter_.reassign(held->second.handle, "connection", held->second.set, parameters) || edited;
    }
    scene::build::Parameters terminals;
    for (const auto & [terminal, given] : material.terminals) {
        const auto node = shading.nodes.find(given.node);
        if (node != shading.nodes.end()) {
            terminals.emplace_back(terminal, scene::Value::handle(node->second.handle));
            terminals.emplace_back(terminal + "Output", scene::Value::string(given.output));
        }
    }
    if (material.blend) {
        terminals.emplace_back("blend", scene::Value::integer(1));
    }
    return setter_.reassign(shading.material, "material", shading.set, terminals) || edited;
}

void Materials::drop(const std::map<PXR_NS::SdfPath, Shading>::iterator & shading) {
    // the material goes before its nodes, and the connections before the nodes they join
    scene_.remove(shading->second.material);
    for (const auto & [name, linked] : shading->second.connections) {
        scene_.remove(linked.handle);
    }
    for (const auto & [name, shaded] : shading->second.nodes) {
        scene_.remove(shaded.handle);
    }
    materials_.erase(shading);
}

};  // namespace v3d::moya::hydra
