/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Definition.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Type.h>
#include <api/ui/graph/Graph.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Pattern.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 * A material as the graph widget shows it. Each terminal that has a shader is a node, and so is
 * each pattern node. Each input and output is a socket, and each input that reads an output has a
 * link.
 *
 * A socket is in its type's colour. A node that has no position in the material is placed by how
 * far it is from the terminals. What a terminal reads is to the left of it, and what that reads is
 * further left.
 *
 * The surface's node has the inputs of the OpenPBR lobes a pattern most often feeds and every input
 * that is set, or every input there is when all are asked for.
 **/
class PatternGraph final {
 public:
    using Address = command::Material::Address;
    using Graph = v3d::ui::graph::Graph;

    /**
     * How many of the graph's pixels the size of a node is, as a material's positions measure it.
     **/
    static constexpr float UNIT = 200.0F;

    /**
     * The name of the definition a terminal's shader or a pattern node of a material has.
     **/
    static std::string definitionOf(const v3d::material::Material& material, const Address& address);

    /**
     * Make the graph of a material, when it is not the one last shown.
     * @param all whether the surface's node has every input
     **/
    void show(const boost::shared_ptr<const v3d::material::Material>& material, bool all);

    const Graph::Model& model() const noexcept;

    /**
     * The pattern node or the shader of a terminal a node shows, or none for an id the graph lacks.
     **/
    std::optional<Address> addressOf(Graph::NodeId node) const;

    /**
     * The names of the inputs a node has a socket for, in order.
     **/
    std::vector<std::string> inputsOf(Graph::NodeId node) const;

    /**
     * Whether an output may feed an input: they are of one type, the input varies over the surface,
     * and what the output reads does not lead back to it.
     **/
    bool accepts(const Graph::Link& link) const;

    /**
     * What links to remove and one to add change of the material.
     **/
    command::Pattern::Links links(const std::vector<Graph::Link>& unlinked, const std::optional<Graph::Link>& linked) const;

    /**
     * Where nodes are once some have moved. A node the material has no position for is among them,
     * where it is shown, so it stays there when the others are placed again.
     **/
    std::vector<command::Pattern::Place> places(const std::vector<Graph::Move>& moved) const;

    /**
     * Let a pattern node keep its id under a new name, so it stays selected when it is renamed.
     **/
    void renamed(const std::string& from, const std::string& to);

 private:
    using Definition = v3d::material::materialx::Definition;

    /**
     * What is known of a node while the graph is made.
     **/
    struct Entry final {
        Address address{};
        const std::map<std::string, v3d::material::Input>* inputs = nullptr;
        const Definition* definition = nullptr;
        std::optional<glm::vec2> position{};
        std::string title{};
        int depth = 0;  /**< how many links it is from a terminal, 0 for a terminal **/
    };

    static glm::vec4 colourOf(v3d::material::Type type);

    std::vector<Entry> entries() const;
    void entry(const std::optional<v3d::material::Shader>& shader, const Address& address, std::vector<Entry>* into) const;

    /**
     * Set how far each pattern node is from the terminals.
     **/
    static void measure(std::vector<Entry>* entries);

    /**
     * Whether an entry's node has a socket for an input its definition has.
     **/
    bool shown(const Entry& entry, const std::string& input) const;

    Graph::Node node(const Entry& entry);
    Graph::NodeId idOf(const Address& address);

    /**
     * The name of the socket an output is, which a material leaves out when it is the only one.
     **/
    std::string socketOf(const v3d::material::Output& output) const;

    boost::shared_ptr<const v3d::material::Material> material_;
    bool all_ = false;
    Graph::Model model_;
    // the id of each node by its name, which is kept while the material is shown
    std::map<std::string, Graph::NodeId> ids_;
    Graph::NodeId next_ = 0;
};

};  // namespace v3d::editor::control::shading
