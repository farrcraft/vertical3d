/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include <glm/vec2.hpp>

namespace v3d::material::materialx::internal {

/** One document's materials being read, as materialx::read() describes them. **/
class Reader {
 public:
    /** A reader of a document, which it changes as it translates surfaces onto OpenPBR. **/
    explicit Reader(MaterialX::DocumentPtr document);

    /** The document's materials, and the notes on what was left out or translated. **/
    Read read();

    /** The node and the output of it that an input reads. **/
    struct Upstream {
        MaterialX::NodePtr node;
        std::string output;
    };

    /**
     * What an input reads: its value, or the node and the output that feed it. An input a node
     * graph's interface gives reads what the graph's input is given, and one fed by an output of
     * a node graph reads the node inside the graph that feeds the output.
     **/
    struct Source {
        MaterialX::InputPtr value;
        Upstream upstream;
    };

    /** What an input reads, or none when it reads nothing. **/
    static std::optional<Source> sourceOf(const MaterialX::InputPtr& input);

    /**
     * A texture read as the writer writes one onto an input of a type: an image, then a channel's
     * extract, a scale's multiply and a bias's add, each there only when it changes the image.
     * None for any other shape.
     **/
    static std::optional<Texture> textureOf(const MaterialX::NodePtr& top, Type type);

 private:
    /** The name of the translation node a material keeps as a pattern, and the inputs it needs. **/
    struct Kept {
        std::string node;
        std::set<std::string> inputs;
    };

    /** Starts a material of a name, with a new id and no terminal, whose shaders are read next. **/
    void begin(const std::string& name);

    /**
     * The shader on a terminal of a material node, read from its input named for the terminal, as
     * surfaceshader is for the surface. A surface is translated onto OpenPBR where it can be.
     **/
    std::optional<Shader> shader(const MaterialX::NodePtr& material, const std::string& terminal);

    /** The inputs a node sets, each as an input of the material. **/
    std::map<std::string, Input> inputsOf(const MaterialX::NodePtr& node, const MaterialX::NodeDefPtr& def);

    /** Where a node says a graph shows it, or none when it does not say or holds no number. **/
    static std::optional<glm::vec2> positionOf(const MaterialX::NodePtr& node);

    /** What feeds an input of a type, or none when nothing does or what does is left out. **/
    std::optional<Input> inputOf(const MaterialX::InputPtr& input, Type type);

    /** The name of a pattern node read into the material, reading it the first time, or none. **/
    std::optional<std::string> pattern(const MaterialX::NodePtr& node);

    /**
     * The inputs of OpenPBR's node that a translation node feeds, each as the value, the texture
     * or the attribute the translation comes to. An input it does not come to one for is fed by
     * the translation node, which becomes a pattern node with only the inputs those need. An
     * input at OpenPBR's default is left out, and so are the inputs of a lobe whose weight is
     * zero.
     **/
    std::map<std::string, Input> translatedInputs(const MaterialX::NodePtr& node, const MaterialX::NodeDefPtr& def);

    /**
     * What an input of OpenPBR's node is, of a type, or none when it needs no input. An input the
     * translation does not come to a value or a texture for is fed by the translation node, and
     * adds the inputs it needs to those kept.
     **/
    std::optional<Input> translatedInput(const MaterialX::InputPtr& input, Type type, Kept* kept);

    /** Whether an input of OpenPBR's holds its default, which is left out. **/
    static bool atDefault(const std::string& name, const Input& input);

    /** Takes out of a surface's inputs those of each lobe that a weight of zero leaves unseen. **/
    static void dropUnseen(std::map<std::string, Input>* inputs);

    /** Takes out of the material being read the pattern nodes that nothing reads. **/
    void dropUnread();

    /** The node that feeds an input of a node by its only output, or none. **/
    static MaterialX::NodePtr feeding(const MaterialX::NodePtr& node, const std::string& input);

    /** The value of an input of a node, of a type, or none when it is not set or is connected. **/
    static std::optional<Value> valueAt(const MaterialX::NodePtr& node, const std::string& input, Type type);

    /** Whether a node is of a category and sets only inputs of the names given. **/
    static bool shaped(const MaterialX::NodePtr& node, std::string_view category, std::initializer_list<std::string_view> inputs);

    /** A texture's wrap and filter by MaterialX's names for them, or none for another name. **/
    static std::optional<Texture::Wrap> wrapNamed(const std::string& name);
    static std::optional<Texture::Filter> filterNamed(const std::string& name);

    /**
     * The string an input of a node holds, or its definition's default when the node does not
     * set it. None when the value is not a string, or no definition of the node declares the
     * input.
     **/
    static std::optional<std::string> textAt(const MaterialX::NodePtr& node, const std::string& input);

    /**
     * Reads the UVs an image node reads through into a texture, as the writer writes them. They
     * are a texcoord or a geompropvalue node, then a multiply, a rotate2d and an add, each there
     * only when it changes the UVs. False for any other shape.
     **/
    static bool readUvs(const MaterialX::NodePtr& image, Texture& texture);

    /** Reads an image node into a texture, or false when it sets what a texture does not hold. **/
    static bool readImage(const MaterialX::NodePtr& image, Texture& texture);

    /** A texture read as a normal map, as the writer writes one, or none. **/
    static std::optional<Texture> normalMap(const MaterialX::NodePtr& top);

    MaterialX::DocumentPtr document_;
    Read out_;
    std::string material_;
    Material building_;
    std::set<std::string> names_;
    std::map<const MaterialX::Node*, std::string> nodes_;
};

/** The materials of a document, as materialx::read() describes them. **/
Read readDocument(const MaterialX::ConstDocumentPtr& document);

};  // namespace v3d::material::materialx::internal
