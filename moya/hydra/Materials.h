/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "prim/Material.h"
#include "prim/Placing.h"
#include "Setter.h"

namespace v3d::moya::hydra {

/**
 * The material prims the walk reads, each as moya's objects. A prim is a `material` of its path.
 * Each node of its network is a `shader`, and each input a node feeds a `connection`, as
 * `prim::Material` names them.
 *
 * **A material read again sets only what changed.** A node whose definition changes, or that
 * loses an input, is made again with its connections, since the scene cannot take an input back.
 * A node or a connection no longer in the network is removed.
 **/
class Materials final {
 public:
    Materials(scene::Scene & scene, Setter & setter);

    /** Writes a material prim's material, nodes and connections. Whether it edited. **/
    bool read(const PXR_NS::SdfPath & path, const prim::Material & material);

    /** Removes the material of a path, if it holds one. Whether it did. **/
    bool remove(const PXR_NS::SdfPath & path);

    /** Removes every material under a path. Whether it removed any. **/
    bool removeUnder(const PXR_NS::SdfPath & path);

    /** The `material` object of a material prim, or nothing when it holds none of that path. **/
    std::optional<scene::Handle> find(const PXR_NS::SdfPath & path) const;

    /**
     * The material a prim's bindings give it: the material of the first binding purpose that binds
     * one, or nothing when no purpose binds one. What is bound and is no material is logged, and is
     * the null handle.
     **/
    std::optional<scene::Handle> boundTo(const PXR_NS::SdfPath & prim, const prim::Placing::Bindings & bindings, const std::vector<std::string> & purposes) const;

    /** The path of every material prim it holds a material of. **/
    std::vector<PXR_NS::SdfPath> paths() const;

 private:
    /** A node of a material's network: its object, its definition, what was set and declared. **/
    struct Shaded {
        scene::Handle handle;
        std::string shader;
        std::map<std::string, scene::Value> set;
        std::map<std::string, scene::Declaration> declared;
    };

    /** A connection of a material's network: its object, the nodes it joins, and what was set. **/
    struct Linked {
        scene::Handle handle;
        std::string from;
        std::string to;
        std::map<std::string, scene::Value> set;
    };

    /** A material prim: its material, and its nodes and connections by their names. **/
    struct Shading {
        scene::Handle material;
        std::map<std::string, scene::Value> set;
        std::map<std::string, Shaded> nodes;
        std::map<std::string, Linked> connections;
    };

    /** Removes the nodes no longer in a material's network, or that it makes again. **/
    bool unshade(Shading & shading, const prim::Material & material);
    /** Makes or sets each node of a material's network, and declares its inputs. **/
    bool shade(Shading & shading, const prim::Material & material);
    /** Makes or sets each connection of a material's network, and the material's terminals. **/
    bool link(Shading & shading, const prim::Material & material);
    void drop(const std::map<PXR_NS::SdfPath, Shading>::iterator & shading);

    scene::Scene & scene_;
    Setter & setter_;
    std::map<PXR_NS::SdfPath, Shading> materials_;
};

};  // namespace v3d::moya::hydra
