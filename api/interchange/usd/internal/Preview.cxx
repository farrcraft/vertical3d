/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Preview.h"

#include <api/interchange/MaterialTools.h>
#include <api/interchange/Opacity.h>
#include <api/material/Attribute.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Texture.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdShade/connectableAPI.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/output.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "Textures.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

namespace {

using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Texture;
using Channel = Texture::Channel;

constexpr std::string_view SRGB = "srgb_rec709_scene";
constexpr std::string_view LINEAR = "lin_rec709_scene";
constexpr std::string_view DATA = "data";
/** The primvar USD's tools take as a mesh's first UV set. **/
constexpr std::string_view FIRST_UV = "st";

pxr::GfVec4f vector(const glm::vec4& value) {
    return { value.x, value.y, value.z, value.w };
}

pxr::TfToken wrapOf(Texture::Wrap wrap) {
    switch (wrap) {
        case Texture::Wrap::Clamp:
            return pxr::TfToken("clamp");
        case Texture::Wrap::Mirror:
            return pxr::TfToken("mirror");
        case Texture::Wrap::Repeat:
            break;
    }
    return pxr::TfToken("repeat");
}

/** The output of a UsdUVTexture that gives a channel. A whole image read as a number gives red. **/
const char* channelOf(Channel channel) {
    switch (channel) {
        case Channel::Green:
            return "g";
        case Channel::Blue:
            return "b";
        case Channel::Alpha:
            return "a";
        case Channel::Red:
        case Channel::All:
            break;
    }
    return "r";
}

/** Whether UsdUVTexture can read a texture's file as it is, for what the texture gives. **/
bool plain(const Texture& texture, bool colour, bool normal) {
    if (!Textures::common(texture.file)) {
        return false;
    }
    if (normal) {
        // USD's rules for a normal map give it one scale and one bias
        return texture.normalScale == 1.0F && texture.green == Texture::Green::Up;
    }
    const std::string& space = texture.colourSpace;
    return !colour || space.empty() || space == SRGB || space == LINEAR || space == DATA;
}

};  // namespace

Preview::Preview(const pxr::UsdStageWeakPtr& stage, const pxr::SdfPath& path, const v3d::material::Material& material, const MaterialTools& tools, Textures* textures) :
    stage_(stage),
    path_(path),
    material_(material),
    tools_(tools),
    textures_(textures) {
}

void Preview::run() {
    if (!material_.surface) {
        return;
    }
    surface_ = shader("Preview", "UsdPreviewSurface");
    setColour("diffuseColor", base());
    setNumber("metallic", fed("base_metalness"));
    setNumber("roughness", fed("specular_roughness"));
    surface_.CreateInput(pxr::TfToken("ior"), pxr::SdfValueTypeNames->Float).Set(index());
    if (shows("coat_weight")) {
        setNumber("clearcoat", fed("coat_weight"));
        setNumber("clearcoatRoughness", fed("coat_roughness"));
    }
    if (shows("emission_luminance")) {
        Fed colour = fed("emission_color");
        weigh(&colour, number("emission_luminance"));
        setColour("emissiveColor", colour);
    }
    addOpacity();
    addNormal();
    const pxr::UsdShadeMaterial material(stage_->GetPrimAtPath(path_));
    material.CreateSurfaceOutput().ConnectToSource(surface_.CreateOutput(pxr::TfToken("surface"), pxr::SdfValueTypeNames->Token));
    addDisplacement();
}

const Input* Preview::input(const std::string& name) const {
    if (!material_.surface) {
        return nullptr;
    }
    const auto found = material_.surface->inputs.find(name);
    return found == material_.surface->inputs.end() ? nullptr : &found->second;
}

Preview::Fed Preview::fed(const std::string& name) const {
    Fed made;
    const v3d::material::Value fallback = v3d::material::openPbrInput(name)->value;
    if (const float* const value = std::get_if<float>(&fallback)) {
        made.value = glm::vec3(*value);
    } else if (const glm::vec3* const colour = std::get_if<glm::vec3>(&fallback)) {
        made.value = *colour;
    }
    const Input* const given = input(name);
    return given == nullptr ? made : fedBy(*given, made);
}

Preview::Fed Preview::fedBy(const Input& input, const Fed& otherwise) const {
    Fed made = otherwise;
    if (const Texture* const texture = std::get_if<Texture>(&input)) {
        made.texture = *texture;
    } else if (const Attribute* const attribute = std::get_if<Attribute>(&input)) {
        made.primvar = attribute->name;
    } else if (const Constant* const constant = std::get_if<Constant>(&input)) {
        if (const float* const value = std::get_if<float>(&constant->value)) {
            made.value = glm::vec3(*value);
        } else if (const glm::vec3* const colour = std::get_if<glm::vec3>(&constant->value)) {
            made.value = *colour;
            if (tools_.convert && constant->colourSpace != LINEAR) {
                made.value = tools_.convert(*colour, constant->colourSpace).value_or(*colour);
            }
        }
    }
    return made;
}

float Preview::number(const std::string& name) const {
    const Fed found = fed(name);
    return found.value.x;
}

bool Preview::shows(const std::string& name) const {
    const Fed found = fed(name);
    return found.texture || !found.primvar.empty() || found.value.x != 0.0F;
}

void Preview::weigh(Fed* fed, float weight) {
    fed->value *= weight;
    if (fed->texture) {
        fed->texture->scale *= glm::vec4(glm::vec3(weight), 1.0F);
        fed->texture->bias *= glm::vec4(glm::vec3(weight), 1.0F);
    }
}

Preview::Fed Preview::base() const {
    Fed colour = fed("base_color");
    weigh(&colour, number("base_weight"));
    const float weight = std::clamp(number("subsurface_weight"), 0.0F, 1.0F);
    if (weight <= 0.0F) {
        return colour;
    }
    const Fed under = fed("subsurface_color");
    const bool mixed = !colour.texture && !under.texture && colour.primvar.empty() && under.primvar.empty();
    if (mixed) {
        return { .value = glm::mix(colour.value, under.value, weight) };
    }
    // two images are not mixed, and the one that weighs more stands for both
    return weight > 0.5F ? under : colour;
}

float Preview::index() const {
    const float index = number("specular_ior");
    const float weight = number("specular_weight");
    if (weight == 1.0F || index <= 0.0F) {
        return index;
    }
    // a reflectance at normal incidence is the square of (n - 1) / (n + 1)
    constexpr float MOST = 0.99F;
    const float root = std::sqrt(std::max(weight, 0.0F)) * std::abs((index - 1.0F) / (index + 1.0F));
    const float held = std::min(root, MOST);
    return (1.0F + held) / (1.0F - held);
}

void Preview::addOpacity() {
    const interchange::Opacity opaque = opacityOf(material_);
    Fed alpha{ .value = glm::vec3(1.0F) };
    if (opaque.alpha) {
        alpha = fedBy(*opaque.alpha, alpha);
    }
    const float through = std::clamp(number("transmission_weight"), 0.0F, 1.0F);
    weigh(&alpha, 1.0F - through);
    const bool varies = alpha.texture || !alpha.primvar.empty();
    if (!varies && alpha.value.x >= 1.0F) {
        return;
    }
    setNumber("opacity", alpha);
    if (opaque.cutoff) {
        surface_.CreateInput(pxr::TfToken("opacityThreshold"), pxr::SdfValueTypeNames->Float).Set(*opaque.cutoff);
    } else if (through <= 0.0F) {
        // OpenPBR's opacity is how much of the surface is there, highlights and all
        surface_.CreateInput(pxr::TfToken("opacityMode"), pxr::SdfValueTypeNames->Token).Set(pxr::TfToken("presence"));
    }
}

void Preview::addNormal() {
    const Input* const given = input("geometry_normal");
    const Texture* const texture = given == nullptr ? nullptr : std::get_if<Texture>(given);
    if (texture == nullptr) {
        return;
    }
    if (std::optional<pxr::UsdShadeShader> map = textureOf("normal", *texture, Use::Normal)) {
        surface_.CreateInput(pxr::TfToken("normal"), pxr::SdfValueTypeNames->Normal3f)
            .ConnectToSource(map->CreateOutput(pxr::TfToken("rgb"), pxr::SdfValueTypeNames->Float3));
    }
}

void Preview::addDisplacement() {
    if (!material_.displacement || material_.displacement->definition != "ND_displacement_float") {
        return;
    }
    const std::map<std::string, Input>& inputs = material_.displacement->inputs;
    const auto given = inputs.find("displacement");
    if (given == inputs.end()) {
        return;
    }
    Fed height = fedBy(given->second, {});
    if (const auto scale = inputs.find("scale"); scale != inputs.end()) {
        weigh(&height, fedBy(scale->second, { .value = glm::vec3(1.0F) }).value.x);
    }
    setNumber("displacement", height);
    const pxr::UsdShadeMaterial material(stage_->GetPrimAtPath(path_));
    material.CreateDisplacementOutput().ConnectToSource(surface_.CreateOutput(pxr::TfToken("displacement"), pxr::SdfValueTypeNames->Token));
}

void Preview::setColour(const std::string& name, const Fed& fed) {
    const pxr::UsdShadeInput made = surface_.CreateInput(pxr::TfToken(name), pxr::SdfValueTypeNames->Color3f);
    if (!fed.primvar.empty()) {
        pxr::UsdShadeShader reader = shader(name + "_primvar", "UsdPrimvarReader_float3");
        reader.CreateInput(pxr::TfToken("varname"), pxr::SdfValueTypeNames->String).Set(fed.primvar);
        reader.CreateInput(pxr::TfToken("fallback"), pxr::SdfValueTypeNames->Float3).Set(pxr::GfVec3f(fed.value.x, fed.value.y, fed.value.z));
        made.ConnectToSource(reader.CreateOutput(pxr::TfToken("result"), pxr::SdfValueTypeNames->Float3));
        return;
    }
    std::optional<pxr::UsdShadeShader> image = fed.texture ? textureOf(name, *fed.texture, Use::Colour) : std::nullopt;
    if (image) {
        made.ConnectToSource(image->CreateOutput(pxr::TfToken("rgb"), pxr::SdfValueTypeNames->Float3));
    } else {
        made.Set(pxr::GfVec3f(fed.value.x, fed.value.y, fed.value.z));
    }
}

void Preview::setNumber(const std::string& name, const Fed& fed) {
    const pxr::UsdShadeInput made = surface_.CreateInput(pxr::TfToken(name), pxr::SdfValueTypeNames->Float);
    if (!fed.primvar.empty()) {
        pxr::UsdShadeShader reader = shader(name + "_primvar", "UsdPrimvarReader_float");
        reader.CreateInput(pxr::TfToken("varname"), pxr::SdfValueTypeNames->String).Set(fed.primvar);
        reader.CreateInput(pxr::TfToken("fallback"), pxr::SdfValueTypeNames->Float).Set(fed.value.x);
        made.ConnectToSource(reader.CreateOutput(pxr::TfToken("result"), pxr::SdfValueTypeNames->Float));
        return;
    }
    std::optional<pxr::UsdShadeShader> image = fed.texture ? textureOf(name, *fed.texture, Use::Number) : std::nullopt;
    if (image) {
        const char* const channel = channelOf(fed.texture->channel);
        made.ConnectToSource(image->CreateOutput(pxr::TfToken(channel), pxr::SdfValueTypeNames->Float));
    } else {
        made.Set(fed.value.x);
    }
}

std::string Preview::imageOf(const std::string& name, Texture* texture, Use use) {
    if (!plain(*texture, use == Use::Colour, use == Use::Normal) && textures_->composes(texture->file)) {
        Texture source;
        source.file = texture->file;
        source.colourSpace = texture->colourSpace;
        source.normalScale = texture->normalScale;
        source.green = texture->green;
        v3d::material::Composition composition;
        composition.normal = use == Use::Normal;
        composition.colourSpace = use == Use::Colour ? SRGB : DATA;
        if (use == Use::Number) {
            // the channel read stays the one that holds the numbers
            source.channel = texture->channel == Channel::All ? Channel::Red : texture->channel;
            composition.channels.emplace(source.channel, source);
        } else {
            composition.colour = source;
        }
        if (const std::optional<std::string> made = textures_->compose(composition, path_.GetName() + "_" + name)) {
            texture->colourSpace = composition.colourSpace;
            texture->normalScale = 1.0F;
            texture->green = Texture::Green::Up;
            return *made;
        }
    }
    return textures_->place(texture->file, &texture->colourSpace);
}

std::optional<pxr::UsdShadeShader> Preview::textureOf(const std::string& name, const Texture& texture, Use use) {
    if (texture.file.empty()) {
        return std::nullopt;
    }
    Texture held = texture;
    const std::string file = imageOf(name, &held, use);
    // a colour that names no space is in sRGB, but in an OpenEXR image, whose numbers are linear
    const bool linear = held.colourSpace == LINEAR || held.colourSpace == DATA || (held.colourSpace.empty() && file.ends_with(".exr"));
    const bool raw = use != Use::Colour ? held.colourSpace != SRGB : linear;
    pxr::UsdShadeShader made = shader(name + "_texture", "UsdUVTexture");
    made.CreateInput(pxr::TfToken("file"), pxr::SdfValueTypeNames->Asset).Set(pxr::SdfAssetPath(file));
    made.CreateInput(pxr::TfToken("sourceColorSpace"), pxr::SdfValueTypeNames->Token).Set(pxr::TfToken(raw ? "raw" : "sRGB"));
    made.CreateInput(pxr::TfToken("wrapS"), pxr::SdfValueTypeNames->Token).Set(wrapOf(held.wrapU));
    made.CreateInput(pxr::TfToken("wrapT"), pxr::SdfValueTypeNames->Token).Set(wrapOf(held.wrapV));
    glm::vec4 scale = held.scale;
    glm::vec4 bias = held.bias;
    if (use == Use::Number) {
        scale = glm::vec4(held.scale.x);
        bias = glm::vec4(held.bias.x);
    } else if (use == Use::Normal) {
        // a sample t stands for the normal 2t - 1, with x and y scaled by the map's strength
        const float down = held.green == Texture::Green::Down ? -held.normalScale : held.normalScale;
        scale = glm::vec4(2.0F * held.normalScale, 2.0F * down, 2.0F, 1.0F);
        bias = glm::vec4(-held.normalScale, -down, -1.0F, 0.0F);
    }
    if (scale != glm::vec4(1.0F)) {
        made.CreateInput(pxr::TfToken("scale"), pxr::SdfValueTypeNames->Float4).Set(vector(scale));
    }
    if (bias != glm::vec4(0.0F)) {
        made.CreateInput(pxr::TfToken("bias"), pxr::SdfValueTypeNames->Float4).Set(vector(bias));
    }
    made.CreateInput(pxr::TfToken("st"), pxr::SdfValueTypeNames->Float2).ConnectToSource(uvsOf(name, held));
    return made;
}

pxr::UsdShadeOutput Preview::uvsOf(const std::string& name, const Texture& texture) {
    pxr::UsdShadeShader reader = shader(name + "_uvs", "UsdPrimvarReader_float2");
    reader.CreateInput(pxr::TfToken("varname"), pxr::SdfValueTypeNames->String).Set(texture.uvs.empty() ? std::string(FIRST_UV) : texture.uvs);
    pxr::UsdShadeOutput read = reader.CreateOutput(pxr::TfToken("result"), pxr::SdfValueTypeNames->Float2);
    if (texture.uvScale == glm::vec2(1.0F) && texture.rotation == 0.0F && texture.offset == glm::vec2(0.0F)) {
        return read;
    }
    pxr::UsdShadeShader placed = shader(name + "_placement", "UsdTransform2d");
    placed.CreateInput(pxr::TfToken("in"), pxr::SdfValueTypeNames->Float2).ConnectToSource(read);
    placed.CreateInput(pxr::TfToken("scale"), pxr::SdfValueTypeNames->Float2).Set(pxr::GfVec2f(texture.uvScale.x, texture.uvScale.y));
    placed.CreateInput(pxr::TfToken("rotation"), pxr::SdfValueTypeNames->Float).Set(glm::degrees(texture.rotation));
    placed.CreateInput(pxr::TfToken("translation"), pxr::SdfValueTypeNames->Float2).Set(pxr::GfVec2f(texture.offset.x, texture.offset.y));
    return placed.CreateOutput(pxr::TfToken("result"), pxr::SdfValueTypeNames->Float2);
}

pxr::UsdShadeShader Preview::shader(const std::string& name, const char* id) {
    const pxr::UsdShadeShader made = pxr::UsdShadeShader::Define(stage_, path_.AppendChild(pxr::TfToken(name)));
    made.CreateIdAttr().Set(pxr::TfToken(id));
    return made;
}

};  // namespace v3d::interchange::usd::internal
