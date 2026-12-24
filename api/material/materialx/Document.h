/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

/**
 * Materials as MaterialX documents: written and read back, checked against MaterialX's
 * definitions, and other surfaces translated onto OpenPBR Surface. This is a library of its own,
 * linked as `v3d::material_materialx`, and the one api library that links MaterialX.
 **/
namespace v3d::material::materialx {

/**
 * Materials written as one MaterialX document, whose node definitions are the libraries'.
 *
 * Each material is a surfacematerial node of its name, with a node of each terminal's shader. A
 * material with a volume and no surface is a volumematerial of its name, and one with both has a
 * volumematerial too, named as the material with _volume after it. A constant is the value of a
 * shader's input, with its colour space. Everything else is in a node graph of the material's own,
 * named NG_ and the material's name. It holds the pattern nodes by their names, and the nodes that
 * read each texture and attribute, and its outputs feed the shaders' inputs.
 *
 * A texture is an image node, read through the UVs of a geompropvalue node when it names a UV
 * layer, and through a multiply, a rotate2d and an add when it is placed. A channel is an extract
 * node, a scale a multiply and a bias an add. A normal map is a normalmap node, with its green
 * channel turned over first by a multiply and an add when it points down. On UsdPreviewSurface,
 * whose normal is in tangent space, it is a multiply and an add alone. An attribute is a
 * geompropvalue node. A name that MaterialX cannot hold is written with each character it cannot
 * hold made an underscore.
 *
 * @return the document, or why it cannot be written: a shader's or a node's definition is not in
 *         the libraries
 **/
[[nodiscard]] std::expected<MaterialX::DocumentPtr, v3d::type::Failure> write(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries);

/**
 * What reading a document gave: its materials, a note of each thing left out, and a line for each
 * surface that was translated onto OpenPBR Surface.
 **/
struct Read {
    std::vector<Material> materials;
    std::vector<std::string> notes;
    std::vector<std::string> translated;
};

/**
 * The materials of a MaterialX document, whose data library holds the definitions its nodes name.
 * Each surfacematerial and volumematerial node is a material of its name, with a new id. A
 * volumematerial named as a surfacematerial with _volume after it is that material's volume.
 *
 * A surface of a definition translatorOf() names is translated onto OpenPBR Surface. Each input
 * the translation comes to a value, a texture or an attribute for reads as one. Any other is fed
 * by the translation node, which becomes one of the material's pattern nodes, so the surface looks
 * as the translation makes it. An input that comes to OpenPBR's default is left out, and so are
 * those of a lobe whose weight is zero. An input the surface sets and OpenPBR has no counterpart
 * of is noted. Any other surface is kept as it is, with a note when it is not OpenPBR Surface.
 *
 * Each input is read back as write() writes it. A value is a constant. A chain of nodes that
 * write() makes of a texture or an attribute is one, when it sets nothing write() would not.
 * Every other node that feeds an input is a pattern node, named as the document names it, or
 * with its node graph's name and an underscore before it where two would share a name. An input
 * a node graph's interface gives takes what the graph's input is given. A node whose definition
 * the libraries do not hold is noted and left out, with the inputs it feeds.
 **/
Read read(const MaterialX::ConstDocumentPtr& document);

/**
 * Materials whose surfaces are of any model the libraries hold, each translated onto OpenPBR
 * Surface as read() translates it, for a reader of another format that has filled them in the
 * terms of its file. They are given in the same order, with the same names and ids. An input that
 * its definition does not declare is left out with a note. A material that cannot be translated
 * keeps its name and its id and has no shader, with a note of why.
 **/
Read onOpenPbr(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries);

/**
 * The same, against the libraries of a directory, which are read only when there is a material.
 * When they cannot be read no material has a shader, and one note says why.
 **/
Read onOpenPbr(const std::vector<Material>& materials, const boost::filesystem::path& libraries);

/** A document written as write() writes it, as MaterialX's XML. **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> writeText(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries);

/**
 * The materials of MaterialX's XML, as read() reads them, with the libraries as its data library.
 *
 * @return the materials, or MaterialX's reason the text is not a MaterialX document
 **/
[[nodiscard]] std::expected<Read, v3d::type::Failure> readText(const std::string& text, const MaterialX::ConstDocumentPtr& libraries);

};  // namespace v3d::material::materialx
