/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/MaterialTools.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usdShade/output.h>
#include <pxr/usd/usdShade/shader.h>

#include <cstdint>
#include <optional>
#include <string>

#include "Textures.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

/**
 * Writes a UsdPreviewSurface that stands for a material whose surface is OpenPBR Surface, for the
 * universal render context, which tools without MaterialX read.
 *
 * It is the reverse of how one is translated onto OpenPBR: the base, its metalness and roughness,
 * the index, the coat, the emission, the opacity and the normal. What passes through a surface
 * makes it that much less opaque, a subsurface's colour is mixed into the base's, and the
 * specular's weight lowers the index. Every other input is left out, and one a pattern gives has
 * its default. The network of the whole material says the rest.
 **/
class Preview final {
 public:
    /**
     * @param path the path of the material, which the stage has
     **/
    Preview(const pxr::UsdStageWeakPtr& stage, const pxr::SdfPath& path, const v3d::material::Material& material, const MaterialTools& tools, Textures* textures);

    void run();

 private:
    /** What feeds an input: a value, or a texture or a primvar in place of it. **/
    struct Fed {
        glm::vec3 value { 0.0F };
        std::optional<v3d::material::Texture> texture {};
        std::string primvar {};
    };

    /** What a texture gives an input, which says how its numbers are read. **/
    enum class Use : std::uint8_t { Colour, Number, Normal };

    const v3d::material::Input* input(const std::string& name) const;
    Fed fed(const std::string& name) const;
    Fed fedBy(const v3d::material::Input& input, const Fed& otherwise) const;

    /** The number an input is given, or its default when it is not a constant. **/
    float number(const std::string& name) const;

    /** Whether an input is not zero everywhere. **/
    bool shows(const std::string& name) const;

    /** Multiply what feeds an input. A primvar is taken as it is. **/
    static void weigh(Fed* fed, float weight);

    Fed base() const;

    /** The index of refraction whose reflectance is the specular's with its weight. **/
    float index() const;
    void addOpacity();
    void addNormal();
    void addDisplacement();

    void setColour(const std::string& name, const Fed& fed);
    void setNumber(const std::string& name, const Fed& fed);

    /** A UsdUVTexture that reads a texture for an input, or none when no file holds it. **/
    std::optional<pxr::UsdShadeShader> textureOf(const std::string& name, const v3d::material::Texture& texture, Use use);

    /**
     * Where a texture's image is, made into one USD's tools read when it is not. The texture is
     * then as the image holds it.
     **/
    std::string imageOf(const std::string& name, v3d::material::Texture* texture, Use use);

    /** The UVs a texture is read through, placed by a UsdTransform2d when the texture is. **/
    pxr::UsdShadeOutput uvsOf(const std::string& name, const v3d::material::Texture& texture);

    pxr::UsdShadeShader shader(const std::string& name, const char* id);

    pxr::UsdStageWeakPtr stage_;
    const pxr::SdfPath path_;
    const v3d::material::Material& material_;
    const MaterialTools& tools_;
    Textures* textures_;
    pxr::UsdShadeShader surface_;
};

};  // namespace v3d::interchange::usd::internal
