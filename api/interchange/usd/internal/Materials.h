/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Image.h>
#include <api/interchange/Mesh.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/valueTypeName.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdShade/input.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>
#include <pxr/usd/usdShade/shader.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::interchange::usd::internal {

/**
 * Reads a stage's materials as usd::read() describes them.
 *
 * Each is first a material whose surface is the one its network gives, of UsdPreviewSurface or of
 * one of MaterialX's definitions, and is then translated onto OpenPBR Surface as moya translates
 * one. A node graph's nodes are read as the material's own.
 **/
class Materials final {
 public:
    /**
     * @param rest the time each input is read at
     **/
    Materials(pxr::UsdStageRefPtr stage, pxr::UsdTimeCode rest);

    /**
     * Read every material of the stage, bound or not.
     *
     * @param libraries the directory of MaterialX's standard libraries
     **/
    void read(const boost::filesystem::path& libraries);

    /**
     * Put a mesh's faces in the slots of the materials bound to its prim. A face is in the slot of
     * the first subset of the materialBind family that names it and has a material, or else in
     * the slot of the prim's own. A subset's face the mesh does not have is left out with a note.
     **/
    void addSlots(const pxr::UsdPrim& content, Mesh* mesh);

    std::vector<v3d::material::Material>& materials();
    std::vector<Image>& images();
    const std::vector<std::string>& notes() const;

 private:
    /**
     * @return the index of the material bound to a prim for a full render, or by any binding when
     *         none is for one. None when no material is bound
     **/
    std::optional<std::size_t> boundTo(const pxr::UsdPrim& prim);

    /**
     * The path a material is known by: the one in its prototype for a material of an instance, and
     * the other material's for one that is a reference to it and nothing more.
     **/
    pxr::SdfPath pathOf(const pxr::UsdPrim& prim) const;

    void add(const pxr::UsdShadeMaterial& source);
    void addSurface(const pxr::UsdShadeMaterial& source);
    void addDisplacement(const pxr::UsdShadeMaterial& source);
    void addVolume(const pxr::UsdShadeMaterial& source);

    /**
     * A shader of one of MaterialX's definitions with every input the node sets.
     **/
    v3d::material::Shader shaderOf(const pxr::UsdShadeShader& node, const std::string& definition);

    /**
     * What an input of a node is given, or none, with a note when it is something that is not
     * read.
     **/
    std::optional<v3d::material::Input> inputOf(const pxr::UsdShadeInput& input);
    std::optional<v3d::material::Input> constantOf(const pxr::UsdAttribute& attribute, const std::string& name);
    /**
     * What an output of a node gives an input of a type.
     **/
    std::optional<v3d::material::Input> upstreamOf(const pxr::UsdAttribute& output, const pxr::UsdShadeInput& input);
    std::optional<v3d::material::Input> textureOf(const pxr::UsdShadeShader& node, const std::string& output, const pxr::UsdShadeInput& input);
    /**
     * Put the scale and bias of a texture onto it, as a normal map's strength and the way its
     * green points where it feeds a normal.
     *
     * @return whether they are a normal map's, for one
     **/
    bool adjust(const pxr::UsdShadeShader& node, bool normal, v3d::material::Texture* texture);
    /**
     * Put the UVs a node gives a texture onto it: a UV set, moved by one UsdTransform2d.
     **/
    void placeOf(const pxr::UsdShadeInput& uvs, v3d::material::Texture* texture);
    v3d::material::Texture::Wrap wrapOf(const pxr::UsdShadeShader& node, const char* input);
    /**
     * A node of MaterialX's definitions as one of the material's pattern nodes, by its name.
     **/
    std::string nodeOf(const pxr::UsdShadeShader& node, const std::string& definition);

    /**
     * The attribute that gives an input its value, or its only connection's output. Invalid when
     * nothing does.
     **/
    pxr::UsdAttribute producerOf(const pxr::UsdShadeInput& input);
    /**
     * The value an input of a node is given, or a fallback when it is given none, or a node's.
     **/
    template <typename T>
    T valueOf(const pxr::UsdShadeShader& node, const char* input, const T& fallback);
    /**
     * A name an input gives as a token or a string, such as a primvar's.
     **/
    std::string nameOf(const pxr::UsdShadeShader& node, const char* input);
    /**
     * The whole path of the file an attribute names, or the name of the scene's image for one
     * within a .usdz. Empty, with a note, when it names none.
     **/
    std::string fileOf(const pxr::UsdAttribute& attribute);

    /**
     * Add a note about the material being read.
     **/
    void note(const std::string& what);

    static std::optional<v3d::material::Type> typeOf(const pxr::SdfValueTypeName& name);

    pxr::UsdStageRefPtr stage_;
    pxr::UsdTimeCode rest_;
    pxr::UsdShadeMaterialBindingAPI::BindingsCache bindings_;
    pxr::UsdShadeMaterialBindingAPI::CollectionQueryCache collections_;
    std::map<pxr::SdfPath, std::size_t> indices_;
    std::vector<v3d::material::Material> materials_;
    std::vector<Image> images_;
    std::map<std::string, std::string> embedded_;
    std::vector<std::string> notes_;

    // the material being read, the names of its nodes by their paths, and whether any is keyed
    v3d::material::Material building_;
    std::map<pxr::SdfPath, std::string> nodes_;
    bool keyed_ = false;
};

};  // namespace v3d::interchange::usd::internal
