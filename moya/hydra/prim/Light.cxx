/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Light.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/collectionSchema.h>
#include <pxr/imaging/hd/collectionsSchema.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/light.h>
#include <pxr/imaging/hd/lightSchema.h>
#include <pxr/imaging/hd/materialSchema.h>
#include <pxr/imaging/hd/materialNetworkSchema.h>
#include <pxr/imaging/hd/materialNodeParameterSchema.h>
#include <pxr/imaging/hd/materialNodeSchema.h>
#include <pxr/imaging/hd/schemaTypeDefs.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/pathExpression.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Motion.h"
#include "Placing.h"
#include "Settings.h"
#include "Value.h"

#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** The namespace of the inputs that set moya's own parameters, with its colon. **/
constexpr std::string_view kNamespace = "moya:";

/** The expression UsdLux gives a collection that holds everything. **/
constexpr const char * kEverything = "~//*.*";

using Held = Light::Held;
using Renamed = Light::Renamed;

/** UsdLux's light prim types, which are moya's kinds of the same name. **/
const std::set<PXR_NS::TfToken> & kinds() {
    static const std::set<PXR_NS::TfToken> types { PXR_NS::HdPrimTypeTokens->rectLight, PXR_NS::HdPrimTypeTokens->diskLight,
        PXR_NS::HdPrimTypeTokens->sphereLight, PXR_NS::HdPrimTypeTokens->cylinderLight, PXR_NS::HdPrimTypeTokens->distantLight,
        PXR_NS::HdPrimTypeTokens->domeLight };
    return types;
}

/** The parameters of a kind of light, as UsdLux names them and as moya does. **/
std::vector<Renamed> renamedFor(const std::string & kind) {
    std::vector<Renamed> renamed { { .from = "color", .to = "colour", .held = Held::Colour }, { .from = "intensity", .to = "intensity", .held = Held::Number },
        { .from = "exposure", .to = "exposure", .held = Held::Number },
        { .from = "enableColorTemperature", .to = "enableColorTemperature", .held = Held::Flag },
        { .from = "colorTemperature", .to = "colorTemperature", .held = Held::Number }, { .from = "lightGroup", .to = "lightGroup", .held = Held::Text } };
    // UsdLux never normalises a dome
    if (kind != "domeLight") {
        renamed.push_back({ .from = "normalize", .to = "normalize", .held = Held::Flag });
    }
    const bool shaped = kind != "distantLight" && kind != "domeLight";
    if (shaped) {
        renamed.insert(renamed.end(),
            { { .from = "shaping:cone:angle", .to = "coneAngle", .held = Held::Number },
                { .from = "shaping:cone:softness", .to = "coneSoftness", .held = Held::Number },
                { .from = "shaping:ies:file", .to = "iesFile", .held = Held::Text },
                { .from = "shaping:ies:angleScale", .to = "iesAngleScale", .held = Held::Number },
                { .from = "shaping:ies:normalize", .to = "iesNormalize", .held = Held::Flag } });
    }
    if (kind == "rectLight") {
        renamed.insert(renamed.end(),
            { { .from = "width", .to = "width", .held = Held::Number }, { .from = "height", .to = "height", .held = Held::Number },
                { .from = "texture:file", .to = "texture", .held = Held::Text } });
    } else if (kind == "diskLight") {
        renamed.push_back({ .from = "radius", .to = "radius", .held = Held::Number });
    } else if (kind == "sphereLight") {
        renamed.insert(renamed.end(),
            { { .from = "radius", .to = "radius", .held = Held::Number }, { .from = "treatAsPoint", .to = "treatAsPoint", .held = Held::Flag } });
    } else if (kind == "cylinderLight") {
        renamed.insert(renamed.end(),
            { { .from = "radius", .to = "radius", .held = Held::Number }, { .from = "length", .to = "length", .held = Held::Number } });
    } else if (kind == "distantLight") {
        renamed.push_back({ .from = "angle", .to = "angle", .held = Held::Number });
    } else if (kind == "domeLight") {
        renamed.insert(renamed.end(),
            { { .from = "texture:file", .to = "texture", .held = Held::Text }, { .from = "texture:format", .to = "format", .held = Held::Text } });
    }
    return renamed;
}

/** A parameter's value in a light's schema, or nothing when it gives none. **/
std::optional<PXR_NS::VtValue> valueIn(const PXR_NS::HdContainerDataSourceHandle & light, const char * name) {
    const PXR_NS::HdSampledDataSourceHandle sampled = PXR_NS::HdSampledDataSource::Cast(light->Get(PXR_NS::TfToken(name)));
    if (!sampled) {
        return std::nullopt;
    }
    PXR_NS::VtValue value = sampled->GetValue(0.0F);
    if (value.IsEmpty()) {
        return std::nullopt;
    }
    return value;
}

/** A number of a light's schema, or nothing when it gives none or no number. **/
std::optional<double> numberIn(const PXR_NS::HdContainerDataSourceHandle & light, const char * name) {
    const std::optional<PXR_NS::VtValue> value = valueIn(light, name);
    if (value && value->CanCast<double>()) {
        return PXR_NS::VtValue::Cast<double>(*value).UncheckedGet<double>();
    }
    return std::nullopt;
}

/** A value of UsdLux's as moya's parameter of what it holds, or nothing when it holds another. **/
std::optional<scene::Value> parameterOf(const PXR_NS::VtValue & value, Held held) {
    switch (held) {
        case Held::Number:
            if (value.CanCast<double>()) {
                return scene::Value::number(static_cast<float>(PXR_NS::VtValue::Cast<double>(value).UncheckedGet<double>()));
            }
            break;
        case Held::Flag:
            if (value.IsHolding<bool>()) {
                return scene::Value::integer(value.UncheckedGet<bool>() ? 1 : 0);
            }
            if (value.CanCast<int>()) {
                return scene::Value::integer(PXR_NS::VtValue::Cast<int>(value).UncheckedGet<int>() != 0 ? 1 : 0);
            }
            break;
        case Held::Colour:
            if (value.IsHolding<PXR_NS::GfVec3f>()) {
                const PXR_NS::GfVec3f & colour = value.UncheckedGet<PXR_NS::GfVec3f>();
                return scene::Value::colour(glm::vec3(colour[0], colour[1], colour[2]));
            }
            if (value.IsHolding<PXR_NS::GfVec3d>()) {
                const PXR_NS::GfVec3d & colour = value.UncheckedGet<PXR_NS::GfVec3d>();
                return scene::Value::colour(glm::vec3(static_cast<float>(colour[0]), static_cast<float>(colour[1]), static_cast<float>(colour[2])));
            }
            break;
        case Held::Text:
            if (value.IsHolding<PXR_NS::SdfAssetPath>()) {
                return scene::Value::string(fileOf(value.UncheckedGet<PXR_NS::SdfAssetPath>()));
            }
            if (value.IsHolding<PXR_NS::TfToken>()) {
                return scene::Value::string(value.UncheckedGet<PXR_NS::TfToken>().GetString());
            }
            if (value.IsHolding<std::string>()) {
                return scene::Value::string(value.UncheckedGet<std::string>());
            }
            break;
    }
    return std::nullopt;
}

/** A category token of a light's schema, empty when it gives none. **/
PXR_NS::TfToken categoryIn(const PXR_NS::HdContainerDataSourceHandle & light, const PXR_NS::TfToken & name) {
    const std::optional<PXR_NS::VtValue> value = valueIn(light, name.GetText());
    return value && value->IsHolding<PXR_NS::TfToken>() ? value->UncheckedGet<PXR_NS::TfToken>() : PXR_NS::TfToken();
}

/** Whether a list of paths in a light's schema names any. **/
bool namesAny(const PXR_NS::HdContainerDataSourceHandle & light, const PXR_NS::TfToken & name) {
    const std::optional<PXR_NS::VtValue> value = valueIn(light, name.GetText());
    return value && value->IsArrayValued() && value->GetArraySize() > 0;
}

/** Notes what moya has no term for in a light's schema. **/
void noteUnheld(const PXR_NS::HdContainerDataSourceHandle & light, std::vector<std::string> & notes) {
    for (const char * const share : { "diffuse", "specular" }) {
        if (const std::optional<double> given = numberIn(light, share); given && *given != 1.0) {
            notes.push_back(std::string("has a ") + share + " of " + std::to_string(*given) + ", which moya does not scale a light by, so it is left out");
        }
    }
    if (const std::optional<double> focus = numberIn(light, "shaping:focus"); focus && *focus != 0.0) {
        notes.push_back("has a shaping:focus, which moya does not shape a light by, so it is left out");
    }
    if (namesAny(light, PXR_NS::HdTokens->filters)) {
        notes.push_back("has light filters, which moya has none of, so they are left out");
    }
    if (namesAny(light, PXR_NS::HdTokens->portals)) {
        notes.push_back("has portals, which moya has none of, so they are left out");
    }
}

/**
 * A light's inputs in moya's namespace, by their names with the namespace. The light schema lists
 * only a few of a light's inputs, so they are the parameters of the light's node in the material
 * network UsdImaging gives a light, which holds every input authored.
 **/
std::map<std::string, PXR_NS::VtValue> ownInputsOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    std::map<std::string, PXR_NS::VtValue> out;
    const PXR_NS::HdMaterialNodeContainerSchema nodes = PXR_NS::HdMaterialSchema::GetFromParent(prim).GetMaterialNetwork().GetNodes();
    if (!nodes) {
        return out;
    }
    for (const PXR_NS::TfToken & node : nodes.GetNames()) {
        const PXR_NS::HdMaterialNodeParameterContainerSchema parameters = nodes.Get(node).GetParameters();
        for (const PXR_NS::TfToken & name : parameters ? parameters.GetNames() : PXR_NS::TfTokenVector {}) {
            const PXR_NS::HdSampledDataSourceHandle value = parameters.Get(name).GetValue();
            if (name.GetString().starts_with(kNamespace) && value) {
                out.emplace(name.GetString(), value->GetValue(0.0F));
            }
        }
    }
    return out;
}

/**
 * Adds the parameters a light's inputs in moya's namespace set, and notes each that sets none. One
 * sets none when it names no parameter of the kind, one UsdLux gives or one the walk sets, or when
 * the parameter does not take its value.
 **/
void readOwn(Light & light, const PXR_NS::HdContainerDataSourceHandle & prim, const scene::Schema & declarations) {
    static const std::set<std::string> kWalkSets { "transform", "geometry", "includeRoot", "instances", "shadowIncludeRoot", "shadowInstances" };
    const std::optional<std::uint32_t> kind = declarations.find(light.kind);
    const std::vector<scene::Declaration> none;
    const std::vector<scene::Declaration> & parameters = kind ? declarations.kind(*kind).parameters : none;
    const std::vector<Renamed> given = renamedFor(light.kind);
    for (const auto & [input, value] : ownInputsOf(prim)) {
        const std::string name = input.substr(kNamespace.size());
        const bool fromUsdLux = std::ranges::any_of(given, [&name](const Renamed & each) { return name == each.to; });
        const auto declared = std::ranges::find_if(parameters, [&name](const scene::Declaration & declaration) { return declaration.name == name; });
        if (declared == parameters.end() || fromUsdLux || kWalkSets.contains(name)) {
            light.notes.push_back("has the input " + input + ", which names none of a " + light.kind + "'s parameters that UsdLux has no term for, so it is left out");
            continue;
        }
        const std::expected<scene::Value, v3d::type::Failure> parameter = prim::parameterOf(*declared, value);
        if (!parameter) {
            light.notes.push_back("has the input " + input + ", which " + parameter.error().describe() + ", so it is left out");
            continue;
        }
        light.parameters.emplace_back(name, *parameter);
    }
}

/** Notes a mesh light's links that hold less than everything, which no category gives. **/
void noteMeshLinks(const PXR_NS::HdContainerDataSourceHandle & prim, std::vector<std::string> & notes) {
    const PXR_NS::HdCollectionsSchema collections = PXR_NS::HdCollectionsSchema::GetFromParent(prim);
    if (!collections) {
        return;
    }
    for (const PXR_NS::TfToken & name : { PXR_NS::HdTokens->lightLink, PXR_NS::HdTokens->shadowLink }) {
        const PXR_NS::HdPathExpressionDataSourceHandle expression = collections.GetCollection(name).GetMembershipExpression();
        if (expression && expression->GetTypedValue(0.0F).GetText() != kEverything) {
            notes.push_back("has a " + name.GetString() + " collection, which OpenUSD resolves for no mesh light, so it links everything");
        }
    }
}

};  // namespace

bool Light::reads(const PXR_NS::TfToken & type) {
    return kinds().contains(type);
}

bool Light::glows(const PXR_NS::HdContainerDataSourceHandle & prim) {
    const PXR_NS::HdLightSchema schema = PXR_NS::HdLightSchema::GetFromParent(prim);
    if (!schema) {
        return false;
    }
    const std::optional<PXR_NS::VtValue> isLight = valueIn(schema.GetContainer(), PXR_NS::HdTokens->isLight.GetText());
    return isLight && isLight->IsHolding<bool>() && isLight->UncheckedGet<bool>();
}

Light Light::read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval, const scene::Schema & declarations) {
    Light light { .kind = reads(type) ? type.GetString() : "meshLight" };
    light.placing = Placing::read(prim, light.notes);
    light.placing.transform = transformsOf(prim, interval);
    const PXR_NS::HdLightSchema schema = PXR_NS::HdLightSchema::GetFromParent(prim);
    if (!schema) {
        return light;
    }
    const PXR_NS::HdContainerDataSourceHandle container = schema.GetContainer();
    for (const Renamed & each : renamedFor(light.kind)) {
        const std::optional<PXR_NS::VtValue> value = valueIn(container, each.from);
        if (!value) {
            continue;
        }
        if (const std::optional<scene::Value> parameter = parameterOf(*value, each.held)) {
            light.parameters.emplace_back(each.to, *parameter);
        } else {
            light.notes.push_back(std::string("has a ") + each.from + " of a type moya's " + each.to + " does not take, so it is left out");
        }
    }
    readOwn(light, prim, declarations);
    // a DomeLight_1's offset puts its pole on the axis its poleAxis names
    if (const std::optional<PXR_NS::VtValue> offset = valueIn(container, PXR_NS::HdLightTokens->domeOffset.GetText()); offset && offset->IsHolding<PXR_NS::GfMatrix4d>()) {
        light.placing.transform = after(light.placing.transform, matrixOf(offset->UncheckedGet<PXR_NS::GfMatrix4d>()));
    }
    if (const std::optional<PXR_NS::VtValue> enabled = valueIn(container, PXR_NS::HdLightTokens->shadowEnable.GetText()); enabled && enabled->IsHolding<bool>()) {
        light.shadows = enabled->UncheckedGet<bool>();
    }
    light.lightLink = categoryIn(container, PXR_NS::HdTokens->lightLink);
    light.shadowLink = categoryIn(container, PXR_NS::HdTokens->shadowLink);
    noteUnheld(container, light.notes);
    if (light.kind == "meshLight") {
        noteMeshLinks(prim, light.notes);
    }
    return light;
}

};  // namespace v3d::moya::hydra::prim
