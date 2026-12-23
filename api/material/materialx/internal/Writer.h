/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::material::materialx::internal {

/** One material's nodes being added to a document, as materialx::write() describes them. **/
class Writer {
 public:
    /** A writer of a material into a document, with nodes of the libraries' definitions. **/
    Writer(MaterialX::DocumentPtr document, MaterialX::ConstDocumentPtr libraries, const Material& material);

    /** Adds the material's nodes, or says why the material cannot be written. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> write();

 private:
    /** The surface whose normal is in tangent space, where every other's is in world space. **/
    static constexpr std::string_view kTangentNormals = "ND_UsdPreviewSurface_surfaceshader";

    using Written = std::expected<void, v3d::type::Failure>;

    /** The node that feeds an input, and which of its outputs does when it has several. **/
    struct Feeding {
        MaterialX::NodePtr node;
        std::string output;
    };

    /** A node of a definition, named as near to a name as is free in a graph, or none. **/
    MaterialX::NodePtr addNode(const std::string& definition, const MaterialX::GraphElementPtr& graph, const std::string& name) const;

    /** Sets where a graph shows a node, or nothing when the material has no position for it. **/
    static void place(const MaterialX::NodePtr& node, const std::optional<glm::vec2>& position);

    /** The graph of the material's patterns, textures and attributes, made when first needed. **/
    const MaterialX::NodeGraphPtr& graph();

    /** Adds the material's pattern nodes to the graph, then sets their inputs. **/
    Written writeNodes();

    /** Adds the node of a shader on one of the material's terminals, with its inputs set. **/
    std::expected<MaterialX::NodePtr, v3d::type::Failure> writeShader(const Shader& shader, const std::string& terminal);

    /**
     * Sets an input of a node: a value, or a connection to the node that feeds it. A shader's
     * input, outside the graph, is connected through an output of the graph.
     **/
    Written setInput(const MaterialX::NodePtr& node, const std::string& name, const Input& input, bool outside);

    /**
     * What feeds an input that has no value, as its definition declares it: a pattern node of the
     * material, or nodes added for the attribute or the texture. The failure when nothing can
     * starts with the text that says where the input is.
     **/
    std::expected<Feeding, v3d::type::Failure> feedingOf(const MaterialX::NodePtr& node, const MaterialX::InputPtr& declared, const Input& input,
        const std::string& where);

    /** Connects an input of a node, or an output of the graph, to the node that feeds it. **/
    static void connect(const MaterialX::PortElementPtr& port, const Feeding& feeding);

    /** Connects the input of a node to the output of another, and gives the second back. **/
    static MaterialX::NodePtr fed(const MaterialX::NodePtr& node, const std::string& input, const MaterialX::NodePtr& from);

    /**
     * A node of a definition whose input is fed by another node, or none when either is none or
     * the libraries do not hold the definition.
     **/
    MaterialX::NodePtr step(const std::string& definition, const std::string& name, const std::string& input, const MaterialX::NodePtr& from);

    /** The UVs a texture reads through, or none for the mesh's first layer unplaced. **/
    MaterialX::NodePtr uvNodes(const Texture& texture, const std::string& base);

    /** The nodes that read a texture onto an input of a type, and the last of them. **/
    MaterialX::NodePtr textureNodes(const Texture& texture, Type type, bool normal, const std::string& base);

    /** The image node that samples a texture as a type, through its UVs, or none. **/
    MaterialX::NodePtr imageNode(const Texture& texture, Type type, const std::string& base);

    /**
     * Adds the nodes after the top one that turn a normal map's samples into a normal, and gives
     * the last.
     **/
    MaterialX::NodePtr normalNodes(const Texture& texture, MaterialX::NodePtr top, const std::string& base);

    /** The nodes that read a normal map as a normal in tangent space, and the last of them. **/
    MaterialX::NodePtr tangentNodes(const Texture& texture, const std::string& base);

    /** Adds the nodes after the top one for a texture's scale and bias, and gives the last. **/
    MaterialX::NodePtr adjustedNodes(const Texture& texture, Type type, MaterialX::NodePtr top, const std::string& base);

    /** MaterialX's name for a texture's wrap and filter. **/
    static const char* wrapName(Texture::Wrap wrap);
    static const char* filterName(Texture::Filter filter);

    /** Whether the first components of a scale or a bias, as many as a type has, are one value. **/
    static bool all(const glm::vec4& components, Type type, float value);

    MaterialX::DocumentPtr document_;
    MaterialX::ConstDocumentPtr libraries_;
    const Material& material_;
    std::string name_;
    MaterialX::NodeGraphPtr graph_;
    std::map<std::string, MaterialX::NodePtr> nodes_;
};

/**
 * Adds a material to a document as materialx::write() describes it, with nodes of the libraries'
 * definitions.
 *
 * @return nothing, or why the material cannot be written. A definition is not in the libraries,
 *         an input is not one its definition declares or cannot be fed so, or an output reads a
 *         node the material lacks.
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> writeMaterial(const MaterialX::DocumentPtr& document, const MaterialX::ConstDocumentPtr& libraries,
    const Material& material);

};  // namespace v3d::material::materialx::internal
