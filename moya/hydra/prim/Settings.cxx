/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Settings.h"

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/vec2d.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/renderProductSchema.h>
#include <pxr/imaging/hd/renderSettingsSchema.h>
#include <pxr/imaging/hd/renderVarSchema.h>
#include <pxr/imaging/hd/utils.h>
#include <pxr/usd/sdf/assetPath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Primvar.h"

#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** The namespace of moya's own settings, with its colon. **/
constexpr std::string_view kNamespace = "moya:";

/** The setting that names a var's channel, as RenderMan's and Karma's drivers read it. **/
constexpr std::string_view kAovName = "driver:parameters:aov:name";

/** The numbers a value holds, or nothing when it holds none. **/
std::optional<std::vector<double>> numbersOf(const PXR_NS::VtValue & value) {
    if (value.IsHolding<bool>()) {
        return std::vector<double> { value.UncheckedGet<bool>() ? 1.0 : 0.0 };
    }
    if (value.IsHolding<int>()) {
        return std::vector<double> { static_cast<double>(value.UncheckedGet<int>()) };
    }
    if (value.IsHolding<unsigned int>()) {
        return std::vector<double> { static_cast<double>(value.UncheckedGet<unsigned int>()) };
    }
    if (value.IsHolding<std::int64_t>()) {
        return std::vector<double> { static_cast<double>(value.UncheckedGet<std::int64_t>()) };
    }
    if (value.IsHolding<float>()) {
        return std::vector<double> { value.UncheckedGet<float>() };
    }
    if (value.IsHolding<double>()) {
        return std::vector<double> { value.UncheckedGet<double>() };
    }
    if (value.IsHolding<PXR_NS::GfVec2i>()) {
        const PXR_NS::GfVec2i & pair = value.UncheckedGet<PXR_NS::GfVec2i>();
        return std::vector<double> { static_cast<double>(pair[0]), static_cast<double>(pair[1]) };
    }
    if (value.IsHolding<PXR_NS::GfVec2f>()) {
        const PXR_NS::GfVec2f & pair = value.UncheckedGet<PXR_NS::GfVec2f>();
        return std::vector<double> { pair[0], pair[1] };
    }
    if (value.IsHolding<PXR_NS::GfVec2d>()) {
        const PXR_NS::GfVec2d & pair = value.UncheckedGet<PXR_NS::GfVec2d>();
        return std::vector<double> { pair[0], pair[1] };
    }
    if (value.IsHolding<PXR_NS::VtIntArray>()) {
        const PXR_NS::VtIntArray & array = value.UncheckedGet<PXR_NS::VtIntArray>();
        return std::vector<double>(array.begin(), array.end());
    }
    if (value.IsHolding<PXR_NS::VtFloatArray>()) {
        const PXR_NS::VtFloatArray & array = value.UncheckedGet<PXR_NS::VtFloatArray>();
        return std::vector<double>(array.begin(), array.end());
    }
    if (value.IsHolding<PXR_NS::VtDoubleArray>()) {
        const PXR_NS::VtDoubleArray & array = value.UncheckedGet<PXR_NS::VtDoubleArray>();
        return std::vector<double>(array.begin(), array.end());
    }
    return std::nullopt;
}

/** The strings a value holds, or nothing when it holds none. **/
std::optional<std::vector<std::string>> stringsOf(const PXR_NS::VtValue & value) {
    if (value.IsHolding<std::string>()) {
        return std::vector<std::string> { value.UncheckedGet<std::string>() };
    }
    if (value.IsHolding<PXR_NS::TfToken>()) {
        return std::vector<std::string> { value.UncheckedGet<PXR_NS::TfToken>().GetString() };
    }
    if (value.IsHolding<PXR_NS::SdfAssetPath>()) {
        const PXR_NS::SdfAssetPath & path = value.UncheckedGet<PXR_NS::SdfAssetPath>();
        return std::vector<std::string> { path.GetResolvedPath().empty() ? path.GetAssetPath() : path.GetResolvedPath() };
    }
    return std::nullopt;
}

/** The colours a value holds, or nothing when it holds none. **/
std::optional<std::vector<glm::vec3>> coloursOf(const PXR_NS::VtValue & value) {
    if (value.IsHolding<PXR_NS::GfVec3f>()) {
        const PXR_NS::GfVec3f & colour = value.UncheckedGet<PXR_NS::GfVec3f>();
        return std::vector<glm::vec3> { glm::vec3 { colour[0], colour[1], colour[2] } };
    }
    if (value.IsHolding<PXR_NS::GfVec3d>()) {
        const PXR_NS::GfVec3d & colour = value.UncheckedGet<PXR_NS::GfVec3d>();
        return std::vector<glm::vec3> { glm::vec3 { static_cast<float>(colour[0]), static_cast<float>(colour[1]), static_cast<float>(colour[2]) } };
    }
    if (value.IsHolding<PXR_NS::VtVec3fArray>()) {
        std::vector<glm::vec3> colours;
        for (const PXR_NS::GfVec3f & colour : value.UncheckedGet<PXR_NS::VtVec3fArray>()) {
            colours.emplace_back(colour[0], colour[1], colour[2]);
        }
        return colours;
    }
    return std::nullopt;
}

/** Whether a count of elements is what a declaration holds. **/
bool fits(const scene::Declaration & declaration, std::size_t count) {
    return declaration.count == scene::Declaration::kAny || count == declaration.count;
}

/** Why a value is not what a declaration holds. **/
std::string wrongFor(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
    std::string shape;
    if (declaration.count == scene::Declaration::kAny) {
        shape = " array";
    } else if (declaration.count != 1) {
        shape = "[" + std::to_string(declaration.count) + "]";
    }
    return "holds a " + value.GetTypeName() + ", which is no " + scene::name(declaration.type) + shape;
}

/** A value as an integer parameter holds it, or why it cannot. **/
std::expected<scene::Value, v3d::type::Failure> integerOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
    const std::optional<std::vector<double>> numbers = numbersOf(value);
    if (!numbers || !fits(declaration, numbers->size())) {
        return v3d::type::fail(wrongFor(declaration, value));
    }
    std::vector<std::int32_t> integers;
    for (const double number : *numbers) {
        if (number != std::trunc(number) || number < std::numeric_limits<std::int32_t>::lowest() || number > std::numeric_limits<std::int32_t>::max()) {
            return v3d::type::fail("holds " + std::to_string(number) + ", which is no integer moya holds");
        }
        integers.push_back(static_cast<std::int32_t>(number));
    }
    return declaration.count == 1 ? scene::Value::integer(integers.front()) : scene::Value::integers(integers);
}

/** A value as a float parameter holds it, or why it cannot. **/
std::expected<scene::Value, v3d::type::Failure> floatOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
    const std::optional<std::vector<double>> numbers = numbersOf(value);
    if (!numbers || !fits(declaration, numbers->size())) {
        return v3d::type::fail(wrongFor(declaration, value));
    }
    std::vector<float> floats;
    for (const double number : *numbers) {
        floats.push_back(static_cast<float>(number));
    }
    return declaration.count == 1 ? scene::Value::number(floats.front()) : scene::Value::floats(floats);
}

/** A token's text, or empty when there is no token. **/
std::string textOf(const PXR_NS::HdTokenDataSourceHandle & token) {
    return token ? token->GetTypedValue(0.0F).GetString() : std::string();
}

/** The text a namespaced setting holds, or empty when it holds none. **/
std::string settingText(const PXR_NS::HdContainerDataSourceHandle & settings, std::string_view name) {
    if (!settings) {
        return {};
    }
    const PXR_NS::HdSampledDataSourceHandle value = PXR_NS::HdSampledDataSource::Cast(settings->Get(PXR_NS::TfToken(std::string(name))));
    if (!value) {
        return {};
    }
    const PXR_NS::VtValue held = value->GetValue(0.0F);
    if (held.IsHolding<std::string>()) {
        return held.UncheckedGet<std::string>();
    }
    if (held.IsHolding<PXR_NS::TfToken>()) {
        return held.UncheckedGet<PXR_NS::TfToken>().GetString();
    }
    return {};
}

/** A var as a product's schema gives it. **/
Settings::Product::Var varOf(const PXR_NS::HdRenderVarSchema & schema) {
    Settings::Product::Var var;
    if (const PXR_NS::HdPathDataSourceHandle path = schema.GetPath()) {
        var.path = path->GetTypedValue(0.0F);
    }
    var.dataType = textOf(schema.GetDataType());
    var.sourceType = textOf(schema.GetSourceType());
    var.sourceName = textOf(schema.GetSourceName());
    const PXR_NS::HdContainerDataSourceHandle settings = schema.GetNamespacedSettings();
    var.moya = moyaSettingsOf(settings);
    var.name = settingText(settings, kAovName);
    if (var.name.empty()) {
        var.name = var.path.GetName();
    }
    return var;
}

};  // namespace

Settings Settings::read(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Settings settings;
    const PXR_NS::HdRenderSettingsSchema schema = PXR_NS::HdRenderSettingsSchema::GetFromParent(prim);
    if (!schema) {
        return settings;
    }
    if (const PXR_NS::HdPathDataSourceHandle camera = schema.GetCamera()) {
        settings.camera = camera->GetTypedValue(0.0F);
    }
    if (const PXR_NS::HdBoolDataSourceHandle off = schema.GetDisableDepthOfField()) {
        settings.depthOfField = !off->GetTypedValue(0.0F);
    }
    if (const PXR_NS::HdBoolDataSourceHandle off = schema.GetDisableMotionBlur()) {
        settings.motionBlur = !off->GetTypedValue(0.0F);
    }
    if (const PXR_NS::HdTokenArrayDataSourceHandle purposes = schema.GetIncludedPurposes()) {
        settings.purposes.clear();
        for (const PXR_NS::TfToken & purpose : purposes->GetTypedValue(0.0F)) {
            settings.purposes.push_back(purpose.GetString());
        }
    }
    if (const PXR_NS::HdTokenArrayDataSourceHandle purposes = schema.GetMaterialBindingPurposes()) {
        settings.bindingPurposes.clear();
        for (const PXR_NS::TfToken & purpose : purposes->GetTypedValue(0.0F)) {
            settings.bindingPurposes.push_back(purpose.GetString());
        }
    }
    settings.products = Product::readAll(schema);
    const PXR_NS::HdRenderProductVectorSchema products = schema.GetRenderProducts();
    if (products && products.GetNumElements() > 0) {
        if (const PXR_NS::HdTokenDataSourceHandle policy = products.GetElement(0).GetAspectRatioConformPolicy()) {
            settings.policy = PXR_NS::HdUtils::ToConformWindowPolicy(policy->GetTypedValue(0.0F));
        }
    }
    const PXR_NS::HdSampledDataSourceContainerSchema named = schema.GetNamespacedSettings();
    if (named) {
        for (const PXR_NS::TfToken & name : named.GetNames()) {
            if (!name.GetString().starts_with(kNamespace)) {
                continue;
            }
            if (const PXR_NS::HdSampledDataSourceHandle value = named.Get(name)) {
                settings.moya.emplace_back(name.GetString().substr(kNamespace.size()), value->GetValue(0.0F));
            }
        }
    }
    return settings;
}

std::expected<scene::Value, v3d::type::Failure> parameterOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
    switch (declaration.type) {
        case scene::Type::Integer:
            return integerOf(declaration, value);
        case scene::Type::Float:
            return floatOf(declaration, value);
        case scene::Type::String: {
            const std::optional<std::vector<std::string>> strings = stringsOf(value);
            if (!strings || declaration.count != 1) {
                return v3d::type::fail(wrongFor(declaration, value));
            }
            return scene::Value::string(strings->front());
        }
        case scene::Type::Colour: {
            const std::optional<std::vector<glm::vec3>> colours = coloursOf(value);
            if (!colours || !fits(declaration, colours->size())) {
                return v3d::type::fail(wrongFor(declaration, value));
            }
            return declaration.count == 1 ? scene::Value::colour(colours->front()) : scene::Value::colours(*colours);
        }
        default:
            return v3d::type::fail("is a " + std::string(scene::name(declaration.type)) + ", which no setting gives");
    }
}

Namespaced moyaSettingsOf(const PXR_NS::HdContainerDataSourceHandle & settings) {
    Namespaced out;
    if (!settings) {
        return out;
    }
    for (const PXR_NS::TfToken & name : settings->GetNames()) {
        if (!name.GetString().starts_with(kNamespace)) {
            continue;
        }
        if (const PXR_NS::HdSampledDataSourceHandle value = PXR_NS::HdSampledDataSource::Cast(settings->Get(name))) {
            out.emplace_back(name.GetString().substr(kNamespace.size()), value->GetValue(0.0F));
        }
    }
    return out;
}

bool Settings::Product::Var::beauty() const {
    static const std::array<std::string_view, 6> kBeauty { "color", "Ci", "C", "rgb", "rgba", "a" };
    return (sourceType.empty() || sourceType == "raw") && std::ranges::find(kBeauty, sourceName) != kBeauty.end();
}

std::expected<scene::build::Parameters, v3d::type::Failure> Settings::Product::Var::channel() const {
    scene::build::Parameters out;
    const std::string kind = sourceType.empty() ? std::string("raw") : sourceType;
    std::string source = sourceName;
    if (kind == "raw") {
        static const std::map<std::string, std::string> kHydra { { "primId", "instance" }, { "elementId", "face" }, { "cameraDepth", "depth" } };
        if (const auto renamed = kHydra.find(source); renamed != kHydra.end()) {
            source = renamed->second;
        }
    } else if (kind == "primvar") {
        source = Primvar::nameOf(source);
    } else if (kind == "lpe") {
        constexpr std::string_view kLpe = "lpe:";
        if (source.starts_with(kLpe)) {
            source = source.substr(kLpe.size());
        }
    } else {
        return v3d::type::fail("is of the source type " + kind + ", which moya does not render");
    }
    if (source.empty()) {
        return v3d::type::fail("names no source");
    }
    out.emplace_back("sourceType", scene::Value::string(kind));
    out.emplace_back("sourceName", scene::Value::string(source));
    std::optional<std::int32_t> components = componentsOf(dataType);
    if (const channel::Raw * raw = channel::rawNamed(source); !components && kind == "raw" && raw != nullptr) {
        components = static_cast<std::int32_t>(raw->components);
    }
    if (components) {
        out.emplace_back("components", scene::Value::integer(*components));
    }
    return out;
}

std::vector<Settings::Product> Settings::Product::readAll(const PXR_NS::HdRenderSettingsSchema & schema) {
    std::vector<Product> out;
    const PXR_NS::HdRenderProductVectorSchema products = schema.GetRenderProducts();
    if (!products) {
        return out;
    }
    for (std::size_t at = 0; at < products.GetNumElements(); at++) {
        const PXR_NS::HdRenderProductSchema given = products.GetElement(at);
        Product product;
        if (const PXR_NS::HdPathDataSourceHandle path = given.GetPath()) {
            product.path = path->GetTypedValue(0.0F);
        }
        product.type = textOf(given.GetType());
        product.file = textOf(given.GetName());
        product.moya = moyaSettingsOf(given.GetNamespacedSettings());
        const PXR_NS::HdRenderVarVectorSchema vars = given.GetRenderVars();
        for (std::size_t var = 0; vars && var < vars.GetNumElements(); var++) {
            product.vars.push_back(varOf(vars.GetElement(var)));
        }
        out.push_back(product);
    }
    return out;
}

std::optional<std::int32_t> componentsOf(const std::string & dataType) {
    static const std::map<std::string, std::int32_t> kComponents { { "float", 1 }, { "half", 1 }, { "int", 1 }, { "uint", 1 }, { "double", 1 },
        { "float2", 2 }, { "half2", 2 }, { "int2", 2 }, { "double2", 2 }, { "texCoord2f", 2 }, { "texCoord2h", 2 }, { "float3", 3 }, { "half3", 3 },
        { "int3", 3 }, { "double3", 3 }, { "color3f", 3 }, { "color3h", 3 }, { "point3f", 3 }, { "vector3f", 3 }, { "normal3f", 3 },
        { "float4", 4 }, { "half4", 4 }, { "int4", 4 }, { "double4", 4 }, { "color4f", 4 }, { "color4h", 4 } };
    const auto found = kComponents.find(dataType);
    return found != kComponents.end() ? std::optional<std::int32_t>(found->second) : std::nullopt;
}

};  // namespace v3d::moya::hydra::prim
