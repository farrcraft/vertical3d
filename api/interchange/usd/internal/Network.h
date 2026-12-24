/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usdShade/output.h>
#include <pxr/usd/usdShade/shader.h>

#include <map>
#include <string>
#include <vector>

namespace v3d::interchange::usd::internal {

/**
 * The node graphs a document holds itself. Its getNodeGraphs() gives the graphs of its data library
 * too.
 **/
std::vector<MaterialX::NodeGraphPtr> graphsOf(const MaterialX::DocumentPtr& document);

/**
 * Writes a MaterialX document of one material into a USD material, for the mtlx render context.
 *
 * Each node is a shader of its name, whose id is its MaterialX definition's, and each node graph a
 * node graph. An input has the value or the connection the document gives it, in USD's type for its
 * own, with its colour space.
 **/
class Network final {
 public:
    /**
     * @param material the path of the material, which the stage has
     **/
    Network(pxr::UsdStageRefPtr stage, const pxr::SdfPath& material);

    void add(const MaterialX::DocumentPtr& document);

 private:
    /** Define a node's shader beneath a prim, with the inputs that are given values. **/
    void define(const MaterialX::NodePtr& node, const pxr::SdfPath& parent);

    /** Connect each input a node's shader is fed by another. **/
    void connect(const MaterialX::NodePtr& node);

    /** The output of a node's shader that a port of the document names, made when it has none. **/
    pxr::UsdShadeOutput outputOf(const MaterialX::NodePtr& node, const std::string& name);

    static void set(const MaterialX::InputPtr& input, pxr::UsdShadeShader* shader);

    pxr::UsdStageRefPtr stage_;
    pxr::SdfPath path_;
    std::map<std::string, pxr::UsdShadeShader> shaders_;
};

};  // namespace v3d::interchange::usd::internal
