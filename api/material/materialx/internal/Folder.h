/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Constant.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <MaterialXCore/Element.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <optional>
#include <set>
#include <string>
#include <string_view>

#include <glm/vec4.hpp>

namespace v3d::material::materialx::internal {

/**
 * Works out what a translation node gives each input of OpenPBR's, so that an input reads as the
 * value or the texture an artist would set there. The node's graph is followed from an output to
 * the node's own inputs.
 *
 * Constants are worked out through every operation the translations use. A texture is carried
 * through a multiplication, a division, a sum or a difference with a constant, and through a
 * channel's extraction, as its scale, its bias and its channel. An output that depends on a
 * texture in any other way, such as a comparison of one with a threshold, cannot be folded.
 **/
class Folder {
 public:
    /** What an output gives. One of the four is set. **/
    struct Term {
        Type type = Type::Float;
        /** A value, with its colour space. **/
        std::optional<Constant> constant;
        /** A texture, changed as the graph changes it. **/
        std::optional<Texture> texture;
        /** An input of the translation node that passes through unchanged, whatever feeds it. **/
        MaterialX::InputPtr given;
        /** Whether it is the shading point's own normal, which needs no input. **/
        bool absent = false;
    };

    /** A folder of the outputs of a translation node, which a node graph implements. **/
    explicit Folder(const MaterialX::NodePtr& translation);

    /** What an output of the node gives, or none when it cannot be folded. **/
    std::optional<Term> output(const std::string& name) const;

    /** The inputs of the node an output depends on. **/
    std::set<std::string> needs(const std::string& name) const;

 private:
    using Folded = std::optional<Term>;

    /** A sum or a product's constant, as a component of each a type has. **/
    static std::optional<glm::vec4> spread(const Term& term, Type type);
    /** Whether arithmetic on a constant's components means what it does in the space it is in. **/
    static bool linear(const Constant& constant);
    static bool zero(const Term& term);
    static bool same(const Term& one, const Term& other);
    static Term made(const glm::vec4& components, Type type, const std::string& space);
    /**
     * What a constant multiplies each component a type has by, or its inverse for a division.
     * None when it is not a constant, or when a division is by zero.
     **/
    static std::optional<glm::vec4> factorOf(const Term& term, Type type, bool inverse);
    /**
     * A value or a texture multiplied by a factor. The product of a value that names no colour
     * space is in the factor's.
     **/
    static std::optional<Term> scaled(const Term& term, const glm::vec4& factor, Type type, const std::string& space);

    /** What feeds an input of a node of the graph. **/
    Folded input(const MaterialX::NodePtr& node, const std::string& name) const;
    /** What feeds an input of the translation node itself. **/
    Folded given(const std::string& name, Type type) const;
    Folded node(const MaterialX::NodePtr& node) const;

    Folded converted(const MaterialX::NodePtr& node, Type type) const;
    Folded extracted(const MaterialX::NodePtr& node) const;
    Folded product(const MaterialX::NodePtr& node, Type type, bool inverse) const;
    Folded sum(const MaterialX::NodePtr& node, Type type, float sign) const;
    Folded mixed(const MaterialX::NodePtr& node, Type type) const;
    Folded chosen(const MaterialX::NodePtr& node, std::string_view category) const;
    /** An operation on constants alone, worked out component by component. **/
    Folded computed(const MaterialX::NodePtr& node, std::string_view category, Type type) const;
    Folded normal(const MaterialX::NodePtr& node) const;

    void gather(const MaterialX::NodePtr& node, std::set<std::string>* names) const;

    MaterialX::NodePtr translation_;
    MaterialX::NodeGraphPtr graph_;
};

};  // namespace v3d::material::materialx::internal
