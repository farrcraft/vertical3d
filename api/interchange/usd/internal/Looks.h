/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Type.h>
#include <MaterialXCore/Document.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Primvars.h"
#include "Textures.h"

namespace v3d::interchange::usd::internal {

/**
 * Writes a scene's materials into a scope of a stage, each with its network of MaterialX's
 * definitions for the mtlx render context and a UsdPreviewSurface for the universal one.
 *
 * Each names the attributes and the UV sets it reads by the primvars they are on the meshes that
 * wear it, and its images by their files in the folder beside the stage. One a part of a figure
 * wears has its look's preview for the universal context. Looks run once.
 **/
class Looks final {
 public:
    Looks(const Scene& scene, const MaterialTools& tools, Textures* textures);

    /**
     * @param scope the path the materials go beneath, which the stage has
     **/
    void run(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& scope);

    /** The path of the material of an index in the scene, or an empty one when it has none. **/
    pxr::SdfPath pathOf(std::size_t material) const;

    const std::vector<std::string>& notes() const noexcept;

 private:
    /** Change an input of a material, which is of a type where that is known. **/
    using Change = std::function<void(v3d::material::Input* input, std::optional<v3d::material::Type> type)>;

    /** Change every input of a material's shaders and pattern nodes. **/
    static void changeEach(v3d::material::Material* material, const Change& change);

    /**
     * A material that names each attribute and UV set by its primvar, on the meshes that wear it.
     **/
    v3d::material::Material named(std::size_t index);

    /** A material whose colours each say their space, and whose images are those of the folder. **/
    v3d::material::Material held(v3d::material::Material material);

    /** The primvar of an attribute on the meshes that wear a material. **/
    std::string primvarOf(const std::string& attribute, const std::vector<const Primvars*>& wearers, const std::string& material);

    void addNetwork(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const v3d::material::Material& material);
    void addPreview(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const v3d::material::Material& material);

    /** Mark the surface of a material's network, if it has one, as moya takes a blended one. **/
    static void markBlended(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path);

    void note(const std::string& text);

    const Scene& scene_;
    const MaterialTools& tools_;
    Textures* textures_;
    MaterialX::DocumentPtr libraries_;
    std::vector<Primvars> primvars_;
    std::vector<pxr::SdfPath> paths_;
    std::vector<std::string> notes_;
};

};  // namespace v3d::interchange::usd::internal
