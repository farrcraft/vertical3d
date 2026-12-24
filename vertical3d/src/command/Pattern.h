/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Output.h>
#include <vertical3d/src/scene/Scene.h>

#include <optional>
#include <string>
#include <vector>

#include "Material.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command {

/**
 * The changes to a material's pattern nodes: adding, deleting, renaming, moving and joining them.
 *
 * Each makes a command::Material, which holds the whole material from before the change and after
 * it. A terminal's shader is moved, joined and deleted as a node is, by an address that names no
 * input. Each is refused as command::Material::change() refuses one.
 **/
class Pattern final {
 public:
    using Address = Material::Address;
    using Made = Material::Made;

    /**
     * A node to add.
     **/
    struct Node final {
        std::string definition{};             /**< its MaterialX definition, such as ND_noise3d_color3 **/
        std::string name{};                   /**< what it is called, or empty for its definition's category **/
        std::optional<glm::vec2> position{};  /**< where a graph shows it, in the size of a node **/
    };

    /**
     * A node or a terminal's shader, and where a graph shows it.
     **/
    struct Place final {
        Address node{};
        glm::vec2 position{ 0.0F };
    };

    /**
     * What a change of links does, in this order: the inputs it clears, and the one it feeds.
     **/
    struct Links final {
        std::vector<Address> cleared{};
        std::optional<Address> fed{};
        v3d::material::Output from{};  /**< the output that feeds it **/
    };

    /**
     * Add a pattern node, or the shader of a terminal that has none when the definition is of one,
     * as a displacement's is. A definition MaterialX does not have, or whose outputs a material
     * does not hold, is refused.
     *
     * A node's name is made one MaterialX can hold, of letters, digits and underscores, and is
     * given a number when another node has it.
     **/
    [[nodiscard]] static Made add(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Node& node);

    /**
     * Delete pattern nodes and the shaders of terminals, and clear each input that read one of
     * them. The surface is not deleted.
     **/
    [[nodiscard]] static Made remove(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::vector<Address>& nodes);

    /**
     * Give a pattern node a name, made as add() makes one. What reads it reads it by the new name.
     **/
    [[nodiscard]] static Made rename(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::string& node,
        const std::string& name);

    /**
     * Set where a graph shows nodes.
     **/
    [[nodiscard]] static Made move(  // NOLINT(build/include_what_you_use) - not std::move
        const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::vector<Place>& places);

    /**
     * Clear inputs and feed one from a node's output, as one change.
     **/
    [[nodiscard]] static Made link(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Links& links);

 private:
    /**
     * A name MaterialX can hold that no other node of a material has.
     * @param own the name of the node that is named, which may keep it, or empty for a new node
     **/
    static std::string available(const std::string& wanted, const v3d::material::Material& material, const std::string& own);

    /**
     * Where a node or a terminal's shader keeps its position, or null when the material has none.
     **/
    static std::optional<glm::vec2>* positionOf(v3d::material::Material* material, const Address& address);

    /**
     * The shader of a terminal, which may be none, or null for a pattern node.
     **/
    static std::optional<v3d::material::Shader>* shaderOf(v3d::material::Material* material, Address::Owner owner);
};

};  // namespace v3d::editor::command
