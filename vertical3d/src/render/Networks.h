/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::render {

/**
 * The shading networks of materials: the MaterialX nodes material::materialx::write() makes of
 * them, as one document and as the nodes and connections moya makes when it reads that document.
 *
 * The render view makes the nodes in moya's scene, and a RIB export names the document, so both
 * render the same network under the same names.
 *
 * Each material reads a mesh's attributes by the names layerPrimvar() gives them. An image's file
 * that is not absolute is taken from the working directory.
 **/
class Networks final {
 public:
    /** A shader node: its name, its definition, and a primvar for each value set on it. **/
    struct Node {
        std::string name;
        std::string definition;
        std::vector<v3d::moya::scene::Declaration> inputs;
    };

    /** A connection from one node's output to another's input. An empty output is the only one. **/
    struct Link {
        std::string name;
        std::size_t from = 0;
        std::string output;
        std::size_t to = 0;
        std::string input;
    };

    /** One material's network, its nodes and links in the order moya makes them. **/
    struct Network {
        /** The material's name in the editor's scene. **/
        std::string material;
        /** The name of its node in the document. **/
        std::string named;
        std::vector<Node> nodes;
        std::vector<Link> links;
        /** The node of each terminal the material has. **/
        std::optional<std::size_t> surface;
        std::optional<std::size_t> displacement;
        std::optional<std::size_t> volume;
    };

    /**
     * The networks of some materials. One that cannot be written is left out, and is a fault.
     **/
    static Networks of(const scene::Materials& materials);

    const std::vector<Network>& all() const noexcept;

    /**
     * Why each material left out has no network, as a sentence that names it.
     **/
    const std::vector<std::string>& faults() const noexcept;

    /**
     * The document, as MaterialX's XML.
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> text() const;

    /**
     * Write the document to a file. It is refused when a material was left out.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> write(const std::string& file) const;

 private:
    /** The materials written, as they are written. **/
    std::vector<v3d::material::Material> written_;
    std::vector<Network> networks_;
    std::vector<std::string> faults_;
};

};  // namespace v3d::editor::render
