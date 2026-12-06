/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Settings.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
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
#include <pxr/imaging/hd/utils.h>
#include <pxr/usd/sdf/assetPath.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** The namespace of moya's own settings, with its colon. **/
constexpr std::string_view kNamespace = "moya:";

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

std::expected<scene::Value, v3d::type::Failure> optionOf(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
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

};  // namespace v3d::moya::hydra::prim
