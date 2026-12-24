/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PatternGraph.h"

#include <api/material/Material.h>
#include <api/material/materialx/Port.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Type.h>
#include <api/ui/graph/Graph.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Pattern.h>
#include <vertical3d/src/scene/look/Libraries.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

namespace {

using Owner = command::Material::Address::Owner;

/**
 * The ids of the terminals' nodes. The pattern nodes' follow them.
 **/
constexpr PatternGraph::Graph::NodeId SURFACE = 1;
constexpr PatternGraph::Graph::NodeId DISPLACEMENT = 2;
constexpr PatternGraph::Graph::NodeId VOLUME = 3;

/**
 * Where nodes with no position go, in the size of a node: how far apart the columns are, how tall a
 * title and a row are, and the room between two nodes of a column.
 **/
constexpr float COLUMN = 1.2F;
constexpr float TITLE = 0.11F;
constexpr float ROW = 0.09F;
constexpr float ROOM = 0.15F;

/**
 * The colours of sockets. A type's own is in colourOf().
 **/
constexpr glm::vec4 PINK(0.85F, 0.45F, 0.65F, 1.0F);
constexpr glm::vec4 GREEN(0.40F, 0.72F, 0.48F, 1.0F);
constexpr glm::vec4 GREY(0.68F, 0.70F, 0.72F, 1.0F);
constexpr glm::vec4 BLUE(0.36F, 0.68F, 0.86F, 1.0F);
constexpr glm::vec4 YELLOW(0.88F, 0.74F, 0.30F, 1.0F);
constexpr glm::vec4 VIOLET(0.48F, 0.50F, 0.90F, 1.0F);
constexpr glm::vec4 ORANGE(0.80F, 0.55F, 0.36F, 1.0F);

/**
 * The shader of a terminal, or null for a terminal that has none and for a pattern node.
 **/
const v3d::material::Shader* shaderOf(const v3d::material::Material& material, Owner owner) {
    switch (owner) {
        case Owner::Surface: return material.surface ? &*material.surface : nullptr;
        case Owner::Displacement: return material.displacement ? &*material.displacement : nullptr;
        case Owner::Volume: return material.volume ? &*material.volume : nullptr;
        case Owner::Node: return nullptr;
    }
    return nullptr;
}

/**
 * Whether an input of a surface is of a lobe that a pattern most often feeds.
 **/
bool common(const std::string& input) {
    const v3d::material::Parameter* const parameter = v3d::material::openPbrInput(input);
    if (parameter == nullptr) {
        return true;
    }
    const std::string_view lobe = parameter->lobe;
    return lobe == "Base" || lobe == "Specular" || lobe == "Emission" || lobe == "Geometry";
}

};  // namespace

/**
 **/
std::string PatternGraph::definitionOf(const v3d::material::Material& material, const Address& address) {
    if (address.owner == Owner::Node) {
        return material.nodes.at(address.node).definition;
    }
    const v3d::material::Shader* const shader = shaderOf(material, address.owner);
    return shader == nullptr ? std::string() : shader->definition;
}

/**
 **/
void PatternGraph::show(const boost::shared_ptr<const v3d::material::Material>& material, bool all) {
    if (material == material_ && all == all_) {
        return;
    }
    if (!material_ || !material || material_->id != material->id) {
        ids_.clear();
        next_ = VOLUME + 1;
    }
    material_ = material;
    all_ = all;
    model_ = {};
    if (!material_) {
        return;
    }
    std::vector<Entry> each = entries();
    measure(&each);
    const auto tall = [](const Graph::Node& made) {
        return TITLE + (ROW * static_cast<float>(std::max(made.inputs.size(), made.outputs.size()))) + ROOM;
    };
    // the terminals are down from the surface's corner, and every other column has its middle
    // beside theirs
    std::map<int, float> heights;
    for (const Entry& entry : each) {
        model_.nodes.push_back(node(entry));
        if (!entry.position || entry.depth == 0) {
            heights[entry.depth] += tall(model_.nodes.back());
        }
    }
    const glm::vec2 corner = material_->surface ? material_->surface->position.value_or(glm::vec2(0.0F)) : glm::vec2(0.0F);
    std::map<int, float> filled;
    for (std::size_t index = 0; index < each.size(); index++) {
        const Entry& entry = each[index];
        Graph::Node& made = model_.nodes[index];
        float& used = filled[entry.depth];
        const glm::vec2 placed = corner + glm::vec2(static_cast<float>(-entry.depth) * COLUMN, ((heights[0] - heights[entry.depth]) * 0.5F) + used);
        made.position = entry.position.value_or(placed) * UNIT;
        if (!entry.position || entry.depth == 0) {
            used += tall(made);
        }
    }
    for (const Entry& entry : each) {
        for (const auto& [name, input] : *entry.inputs) {
            const v3d::material::Output* const output = std::get_if<v3d::material::Output>(&input);
            if (output != nullptr && material_->nodes.contains(output->node)) {
                model_.links.push_back({ .from = { .node = idOf({ .owner = Owner::Node, .node = output->node }), .socket = socketOf(*output) },
                    .to = { .node = idOf(entry.address), .socket = name } });
            }
        }
    }
}

/**
 **/
std::vector<PatternGraph::Entry> PatternGraph::entries() const {
    std::vector<Entry> made;
    entry(material_->surface, { .owner = Owner::Surface }, &made);
    entry(material_->displacement, { .owner = Owner::Displacement }, &made);
    entry(material_->volume, { .owner = Owner::Volume }, &made);
    for (const auto& [name, node] : material_->nodes) {
        made.push_back({ .address = { .owner = Owner::Node, .node = name }, .inputs = &node.inputs,
            .definition = scene::look::definitions().find(node.definition), .position = node.position, .title = name, .depth = 1 });
    }
    return made;
}

/**
 **/
void PatternGraph::entry(const std::optional<v3d::material::Shader>& shader, const Address& address, std::vector<Entry>* into) {
    if (shader) {
        const std::string owner = command::Material::ownerOf(address);
        into->push_back({ .address = address, .inputs = &shader->inputs, .definition = scene::look::definitions().find(shader->definition),
            .position = shader->position, .title = static_cast<char>(owner.front() - 'a' + 'A') + owner.substr(1) });
    }
}

/**
 **/
void PatternGraph::measure(std::vector<Entry>* entries) {
    // no path is longer than the entries, so a material whose nodes read each other in a circle
    // ends too
    bool moved = true;
    for (std::size_t round = 0; moved && round < entries->size(); round++) {
        moved = false;
        for (const Entry& reader : *entries) {
            for (const auto& [name, input] : *reader.inputs) {
                const v3d::material::Output* const output = std::get_if<v3d::material::Output>(&input);
                if (output == nullptr) {
                    continue;
                }
                const auto read = std::ranges::find_if(*entries, [output](const Entry& each) {
                    return each.address.owner == Owner::Node && each.address.node == output->node;
                });
                if (read != entries->end() && read->depth <= reader.depth) {
                    read->depth = reader.depth + 1;
                    moved = true;
                }
            }
        }
    }
}

/**
 **/
bool PatternGraph::shown(const Entry& entry, const std::string& input) const {
    return all_ || entry.address.owner != Owner::Surface || entry.inputs->contains(input) || common(input);
}

/**
 **/
PatternGraph::Graph::Node PatternGraph::node(const Entry& entry) {
    Graph::Node made{ .id = idOf(entry.address), .title = entry.title };
    std::set<std::string> known;
    if (entry.definition != nullptr) {
        for (const v3d::material::materialx::Port& port : entry.definition->inputs) {
            known.insert(port.name);
            if (shown(entry, port.name)) {
                made.inputs.push_back({ .name = port.name, .colour = colourOf(port.type) });
            }
        }
        for (const v3d::material::materialx::Port& port : entry.definition->outputs) {
            made.outputs.push_back({ .name = port.name, .colour = colourOf(port.type) });
        }
    } else if (entry.address.owner == Owner::Node) {
        made.outputs.push_back({ .name = "out", .colour = {} });
    }
    // an input the definition lacks is one the material holds all the same
    for (const auto& [name, input] : *entry.inputs) {
        if (!known.contains(name)) {
            made.inputs.push_back({ .name = name, .colour = {} });
        }
    }
    return made;
}

/**
 **/
PatternGraph::Graph::NodeId PatternGraph::idOf(const Address& address) {
    switch (address.owner) {
        case Owner::Surface: return SURFACE;
        case Owner::Displacement: return DISPLACEMENT;
        case Owner::Volume: return VOLUME;
        case Owner::Node: break;
    }
    const auto [found, added] = ids_.try_emplace(address.node, next_);
    if (added) {
        next_++;
    }
    return found->second;
}

/**
 **/
std::string PatternGraph::socketOf(const v3d::material::Output& output) const {
    if (!output.output.empty()) {
        return output.output;
    }
    const v3d::material::materialx::Port* const port = scene::look::definitions().outputOf(*material_, output);
    return port == nullptr ? std::string("out") : port->name;
}

/**
 **/
glm::vec4 PatternGraph::colourOf(v3d::material::Type type) {
    switch (type) {
        case v3d::material::Type::Boolean: return PINK;
        case v3d::material::Type::Integer: return GREEN;
        case v3d::material::Type::Float: return GREY;
        case v3d::material::Type::Vector2: return BLUE;
        case v3d::material::Type::Color3:
        case v3d::material::Type::Color4: return YELLOW;
        case v3d::material::Type::Vector3:
        case v3d::material::Type::Vector4: return VIOLET;
        case v3d::material::Type::String:
        case v3d::material::Type::Filename: return ORANGE;
    }
    return glm::vec4(1.0F);
}

/**
 **/
const PatternGraph::Graph::Model& PatternGraph::model() const noexcept {
    return model_;
}

/**
 **/
std::optional<PatternGraph::Address> PatternGraph::addressOf(Graph::NodeId node) const {
    if (std::ranges::find(model_.nodes, node, &Graph::Node::id) == model_.nodes.end()) {
        return std::nullopt;
    }
    switch (node) {
        case SURFACE: return Address{ .owner = Owner::Surface };
        case DISPLACEMENT: return Address{ .owner = Owner::Displacement };
        case VOLUME: return Address{ .owner = Owner::Volume };
        default: break;
    }
    const auto found = std::ranges::find_if(ids_, [node](const auto& each) { return each.second == node; });
    return Address{ .owner = Owner::Node, .node = found->first };
}

/**
 **/
std::vector<std::string> PatternGraph::inputsOf(Graph::NodeId node) const {
    std::vector<std::string> made;
    const auto found = std::ranges::find(model_.nodes, node, &Graph::Node::id);
    if (found != model_.nodes.end()) {
        for (const Graph::Socket& socket : found->inputs) {
            made.push_back(socket.name);
        }
    }
    return made;
}

/**
 **/
bool PatternGraph::accepts(const Graph::Link& link) const {
    const std::optional<Address> from = addressOf(link.from.node);
    const std::optional<Address> to = addressOf(link.to.node);
    if (!from || !to || from->owner != Owner::Node) {
        return false;
    }
    const v3d::material::materialx::Port* const output =
        scene::look::definitions().outputOf(*material_, { .node = from->node, .output = link.from.socket });
    const Definition* const held = scene::look::definitions().find(definitionOf(*material_, *to));
    const v3d::material::materialx::Port* const input = held == nullptr ? nullptr : held->input(link.to.socket);
    if (output == nullptr || input == nullptr || input->uniform || output->type != input->type) {
        return false;
    }
    // walk up what the output reads
    std::set<Graph::NodeId> seen{ link.from.node };
    std::vector<Graph::NodeId> next{ link.from.node };
    while (!next.empty()) {
        const Graph::NodeId at = next.back();
        next.pop_back();
        if (at == link.to.node) {
            return false;
        }
        for (const Graph::Link& each : model_.links) {
            if (each.to.node == at && seen.insert(each.from.node).second) {
                next.push_back(each.from.node);
            }
        }
    }
    return true;
}

/**
 **/
command::Pattern::Links PatternGraph::links(const std::vector<Graph::Link>& unlinked, const std::optional<Graph::Link>& linked) const {
    command::Pattern::Links made;
    const auto input = [this](const Graph::End& end) {
        std::optional<Address> address = addressOf(end.node);
        if (address) {
            address->input = end.socket;
        }
        return address;
    };
    for (const Graph::Link& link : unlinked) {
        if (const std::optional<Address> address = input(link.to)) {
            made.cleared.push_back(*address);
        }
    }
    const std::optional<Address> from = linked ? addressOf(linked->from.node) : std::nullopt;
    if (from) {
        made.fed = input(linked->to);
        made.from = { .node = from->node };
        const auto node = std::ranges::find(model_.nodes, linked->from.node, &Graph::Node::id);
        // MaterialX names an output only when the node has others
        if (node != model_.nodes.end() && node->outputs.size() > 1) {
            made.from.output = linked->from.socket;
        }
    }
    return made;
}

/**
 **/
std::vector<command::Pattern::Place> PatternGraph::places(const std::vector<Graph::Move>& moved) const {
    std::vector<command::Pattern::Place> made;
    for (const Graph::Node& node : model_.nodes) {
        const std::optional<Address> address = addressOf(node.id);
        if (!address) {
            continue;
        }
        const auto move = std::ranges::find(moved, node.id, &Graph::Move::node);
        if (move != moved.end()) {
            made.push_back({ .node = *address, .position = move->position / UNIT });
            continue;
        }
        const v3d::material::Shader* const shader = shaderOf(*material_, address->owner);
        const std::optional<glm::vec2>& held = shader == nullptr ? material_->nodes.at(address->node).position : shader->position;
        if (!held) {
            made.push_back({ .node = *address, .position = node.position / UNIT });
        }
    }
    return made;
}

/**
 **/
void PatternGraph::renamed(const Address& node, const std::string& name) {
    auto entry = ids_.extract(node.node);
    if (!entry.empty()) {
        entry.key() = name;
        ids_.insert(std::move(entry));
    }
}

};  // namespace v3d::editor::control::shading
