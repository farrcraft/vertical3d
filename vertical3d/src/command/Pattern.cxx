/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pattern.h"

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/look/EachInput.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Material.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command {

namespace {

/**
 * Why a change to a material the scene does not hold is refused.
 **/
const char* const MISSING = "the scene has no such material";

};  // namespace

/**
 **/
std::string Pattern::available(const v3d::material::Material& material, const std::string& wanted, const std::string& own) {
    std::string base = wanted;
    // whatever the locale, only what MaterialX's names hold
    std::ranges::replace_if(base, [](char letter) {
        return (letter < 'a' || letter > 'z') && (letter < 'A' || letter > 'Z') && (letter < '0' || letter > '9');
    }, '_');
    if (base.front() >= '0' && base.front() <= '9') {
        base.insert(base.begin(), '_');
    }
    std::string name = base;
    for (int number = 2; name != own && material.nodes.contains(name); number++) {
        name = base + std::to_string(number);
    }
    return name;
}

/**
 **/
std::optional<v3d::material::Shader>* Pattern::shaderOf(v3d::material::Material* material, Address::Owner owner) {
    switch (owner) {
        case Address::Owner::Surface: return &material->surface;
        case Address::Owner::Displacement: return &material->displacement;
        case Address::Owner::Volume: return &material->volume;
        case Address::Owner::Node: return nullptr;
    }
    return nullptr;
}

/**
 **/
std::optional<glm::vec2>* Pattern::positionOf(v3d::material::Material* material, const Address& address) {
    if (std::optional<v3d::material::Shader>* const shader = shaderOf(material, address.owner)) {
        return shader->has_value() ? &(*shader)->position : nullptr;
    }
    const auto found = material->nodes.find(address.node);
    return found == material->nodes.end() ? nullptr : &found->second.position;
}

/**
 **/
Pattern::Made Pattern::add(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Node& node) {
    const Material::Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    const v3d::material::materialx::Definition* const definition = scene::look::definitions().find(node.definition);
    if (definition == nullptr) {
        return v3d::type::fail(scene::look::libraries() ? "MaterialX has no definition " + node.definition : scene::look::libraries().error().describe());
    }
    v3d::material::Material changed = *held;
    if (!definition->terminal.empty()) {
        Address address{ .owner = Address::Owner::Surface };
        if (definition->terminal == "displacement") {
            address.owner = Address::Owner::Displacement;
        } else if (definition->terminal == "volume") {
            address.owner = Address::Owner::Volume;
        }
        std::optional<v3d::material::Shader>* const shader = shaderOf(&changed, address.owner);
        if (shader->has_value()) {
            return v3d::type::fail("material " + held->name + " has a " + definition->terminal + " already");
        }
        *shader = v3d::material::Shader{ .definition = definition->name, .version = definition->version, .position = node.position };
        return Material::change(scene, held, changed, "add " + definition->terminal);
    }
    if (!definition->completeOutputs || definition->outputs.empty()) {
        return v3d::type::fail(node.definition + " gives nothing an input of a material takes");
    }
    const std::string name = available(changed, node.name.empty() ? definition->category : node.name, "");
    changed.nodes[name] = v3d::material::Node{ .definition = definition->name, .position = node.position };
    return Material::change(scene, held, changed, "add node " + name);
}

/**
 **/
Pattern::Made Pattern::remove(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::vector<Address>& nodes) {
    const Material::Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    v3d::material::Material changed = *held;
    std::set<std::string> gone;
    for (const Address& address : nodes) {
        if (address.owner == Address::Owner::Surface) {
            return v3d::type::fail("a material keeps its surface");
        }
        if (positionOf(&changed, address) == nullptr) {
            return v3d::type::fail("material " + held->name + " has no " + Material::ownerOf(address));
        }
        if (std::optional<v3d::material::Shader>* const shader = shaderOf(&changed, address.owner)) {
            shader->reset();
        } else {
            changed.nodes.erase(address.node);
            gone.insert(address.node);
        }
    }
    scene::look::eachInput(&changed, [&gone](const std::string&, const std::string&, v3d::material::Input* input) {
        const v3d::material::Output* const output = std::get_if<v3d::material::Output>(input);
        return output == nullptr || !gone.contains(output->node);
    });
    return Material::change(scene, held, changed, nodes.size() == 1 ? "delete " + Material::ownerOf(nodes.front()) : std::string("delete nodes"));
}

/**
 **/
Pattern::Made Pattern::rename(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::string& node,
    const std::string& name) {
    const Material::Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    if (!held->nodes.contains(node)) {
        return v3d::type::fail("material " + held->name + " has no node " + node);
    }
    if (name.empty()) {
        return v3d::type::fail("a name is given");
    }
    v3d::material::Material changed = *held;
    const std::string made = available(changed, name, node);
    auto entry = changed.nodes.extract(node);
    entry.key() = made;
    changed.nodes.insert(std::move(entry));
    scene::look::eachInput(&changed, [&node, &made](const std::string&, const std::string&, v3d::material::Input* input) {
        if (v3d::material::Output* const output = std::get_if<v3d::material::Output>(input); output != nullptr && output->node == node) {
            output->node = made;
        }
        return true;
    });
    return Material::change(scene, held, changed, "rename node");
}

/**
 **/
Pattern::Made Pattern::move(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::vector<Place>& places) {
    const Material::Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    v3d::material::Material changed = *held;
    for (const Place& place : places) {
        std::optional<glm::vec2>* const position = positionOf(&changed, place.node);
        if (position == nullptr) {
            return v3d::type::fail("material " + held->name + " has no " + Material::ownerOf(place.node));
        }
        *position = place.position;
    }
    return Material::change(scene, held, changed, places.size() == 1 ? "move node" : "move nodes");
}

/**
 **/
Pattern::Made Pattern::link(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Links& links) {
    const Material::Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    v3d::material::Material changed = *held;
    for (const Address& address : links.cleared) {
        if (std::map<std::string, v3d::material::Input>* const inputs = Material::inputsOf(&changed, address)) {
            inputs->erase(address.input);
        }
    }
    if (links.fed) {
        std::map<std::string, v3d::material::Input>* const inputs = Material::inputsOf(&changed, *links.fed);
        if (inputs == nullptr) {
            return v3d::type::fail("material " + held->name + " has no " + Material::ownerOf(*links.fed));
        }
        inputs->insert_or_assign(links.fed->input, links.from);
    }
    return Material::change(scene, held, changed, links.fed ? "link " + links.fed->input : std::string("unlink"));
}

};  // namespace v3d::editor::command
