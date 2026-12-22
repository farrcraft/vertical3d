/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>

#include <string>
#include <vector>

namespace v3d::material::materialx {

/**
 * The definition of the translation onto OpenPBR Surface of a surface shader's definition:
 * ND_standard_surface_to_open_pbr_surface, which MaterialX ships, and
 * ND_UsdPreviewSurface_to_open_pbr_surface and ND_gltf_pbr_to_open_pbr_surface, which
 * readLibraries() adds. Empty for any other definition.
 **/
std::string translatorOf(const std::string& definition);

/**
 * The inputs a surface node sets that its translation onto OpenPBR Surface has no use for, such as
 * an occlusion. One set to its definition's default changes nothing, and is not among them.
 **/
std::vector<std::string> untranslated(const MaterialX::NodePtr& surface);

/**
 * A surface node translated onto OpenPBR Surface by the translation translatorOf() names, or the
 * node as it was for a definition with none.
 **/
MaterialX::NodePtr translated(const MaterialX::DocumentPtr& document, const MaterialX::NodePtr& surface, std::vector<std::string>& reports);

/**
 * A surface node translated onto OpenPBR Surface by a translation's definition, whose name is
 * ND_<shader>_to_open_pbr_surface, or the node as it was when translator is empty.
 *
 * The node is replaced by two in the document: a translation node of that definition, and an
 * open_pbr_surface node that each of its outputs feeds. The translation node takes every input of
 * the surface node's definition, with the value or the connection the node gives it, or its
 * definition's default. An input fed by a node graph's output is fed by the same output. An input
 * the translation does not take is left out.
 *
 * A normal, a tangent and a coat normal in world space pass to OpenPBR's geometry inputs directly
 * when a node feeds them, and Standard Surface's thin_walled passes as it is. Standard Surface's
 * dispersion passes as OpenPBR's Abbe number, at a dispersion scale of one. A translation missing
 * from the document's libraries is added to reports, and the node is left as it was.
 **/
MaterialX::NodePtr translated(const MaterialX::DocumentPtr& document, const MaterialX::NodePtr& surface, const std::string& translator, std::vector<std::string>& reports);

};  // namespace v3d::material::materialx
