/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <api/type/Failure.h>
#include <moya/hydra/prim/figure/Pose.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/xformSchema.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Curves.h"
#include "Mesh.h"
#include "Motion.h"
#include "Points.h"
#include "Quadric.h"
#include "Settings.h"
#include "Value.h"
#include "Volume.h"

namespace v3d::moya::hydra::prim {

namespace {

/** The parameters a prim's points and widths give, which move over the shutter. **/
constexpr std::array<const char *, 2> kMoving { "P", "width" };

/** The shape a prim gives with its primvars at a time from the frame. **/
Shape shapeAt(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    if (type == PXR_NS::HdPrimTypeTokens->basisCurves) {
        return curvesOf(prim, time);
    }
    if (type == PXR_NS::HdPrimTypeTokens->points) {
        return pointsOf(prim, time);
    }
    if (type == PXR_NS::HdPrimTypeTokens->volume) {
        return volumeOf(prim);
    }
    if (type != PXR_NS::HdPrimTypeTokens->mesh) {
        return quadricOf(type, prim);
    }
    Mesh mesh = Mesh::read(prim, time);
    Shape shape { .placing = mesh.placing, .notes = std::move(mesh.notes) };
    shape.parts.push_back(Shape::Part { .suffix = {}, .kind = mesh.shape.kind(), .parameters = mesh.shape.parameters(), .motion = {}, .primvars = std::move(mesh.primvars) });
    shape.parts.back().faces = std::move(mesh.faces);
    return shape;
}

/** A parameter's value in a part, or nothing when the part does not give it. **/
std::optional<scene::Value> valueIn(const Shape::Part & part, const std::string & name) {
    const auto found = std::ranges::find(part.parameters, name, &std::pair<std::string, scene::Value>::first);
    return found != part.parameters.end() ? std::optional<scene::Value>(found->second) : std::nullopt;
}

/**
 * A part's parameter at each time, from the shape read again at each, or nothing when a time
 * gives it no value of the frame's size.
 **/
std::optional<scene::Samples> samplesOf(const std::vector<float> & times, const std::vector<Shape> & posed, std::size_t at, const char * name,
    const scene::Value & frame) {
    scene::Samples samples { .times = times, .values = {} };
    samples.values.reserve(posed.size());
    for (const Shape & pose : posed) {
        const std::optional<scene::Value> value = at < pose.parts.size() ? valueIn(pose.parts[at], name) : std::nullopt;
        if (!value || value->size() != frame.size()) {
            return std::nullopt;
        }
        samples.values.push_back(*value);
    }
    return samples;
}

/**
 * Gives each part the samples of its points and widths, from the shape read again at each time.
 * Samples whose size differs from the frame's are noted and left out.
 **/
void move(const std::vector<float> & times, const std::vector<Shape> & posed, Shape & shape) {
    for (std::size_t at = 0; at < shape.parts.size(); at++) {
        Shape::Part & part = shape.parts[at];
        for (const char * name : kMoving) {
            const std::optional<scene::Value> frame = valueIn(part, name);
            if (!frame) {
                continue;
            }
            std::optional<scene::Samples> samples = posed.size() == times.size() ? samplesOf(times, posed, at, name, *frame) : std::nullopt;
            if (!samples) {
                const std::string what = std::string_view(name) == "P" ? "points" : "widths";
                shape.notes.push_back("changes its number of " + what + " over the shutter, so it holds the frame's alone");
                continue;
            }
            // samples all alike hold one value, as a prim whose widths move and points do not
            part.motion.emplace_back(name, settled(*samples));
        }
    }
}

/** The parameters a kind declares, or none when the scene has no such kind. **/
const std::vector<scene::Declaration> & parametersOf(const scene::Schema & declarations, const std::string & kind) {
    static const std::vector<scene::Declaration> kNone;
    const std::optional<std::uint32_t> at = declarations.find(kind);
    return at ? declarations.kind(*at).parameters : kNone;
}

/** The declaration of a parameter of a name, or nothing when there is none. **/
const scene::Declaration * declarationIn(const std::vector<scene::Declaration> & parameters, const std::string & name) {
    const auto found = std::ranges::find(parameters, name, &scene::Declaration::name);
    return found != parameters.end() ? &*found : nullptr;
}

/** A primvar's value as a declaration's parameter, or why the parameter does not take it. **/
std::expected<scene::Value, v3d::type::Failure> takenBy(const scene::Declaration & declaration, const PXR_NS::VtValue & value) {
    if (declaration.motion) {
        return v3d::type::fail("names a parameter that moves over the shutter, which the prim's schema gives");
    }
    std::expected<scene::Value, v3d::type::Failure> parameter = parameterOf(declaration, value);
    if (parameter && !declaration.choices.empty() && !std::ranges::contains(declaration.choices, parameter->stringArray().front())) {
        return v3d::type::fail("is none of the values " + declaration.name + " takes");
    }
    return parameter;
}

/** Sets a parameter in place of the one of its name, or adds it when there is none. **/
void setIn(scene::build::Parameters & parameters, const std::string & name, const scene::Value & value) {
    const auto found = std::ranges::find(parameters, name, &std::pair<std::string, scene::Value>::first);
    if (found != parameters.end()) {
        found->second = value;
    } else {
        parameters.emplace_back(name, value);
    }
}

/**
 * Sets the parameter a constant primvar in moya's namespace names, by the name without the
 * namespace: the instance's when an instance has the parameter, and otherwise each part's whose
 * kind has it. Notes, after what it is about, why it sets nothing.
 **/
void setOwn(const std::string & name, const PXR_NS::VtValue & value, const std::string & about, const scene::Schema & declarations, Shape & shape) {
    static const std::set<std::string> kWalkSets { "prototype", "group", "transform", "material", "doubleSided", "slot" };
    if (kWalkSets.contains(name)) {
        shape.notes.push_back(about + "names a parameter the walk sets, so it is left out");
        return;
    }
    if (const scene::Declaration * placed = declarationIn(parametersOf(declarations, "instance"), name)) {
        if (const std::expected<scene::Value, v3d::type::Failure> taken = takenBy(*placed, value)) {
            shape.placing.own.emplace_back(name, *taken);
        } else {
            shape.notes.push_back(about + taken.error().describe() + ", so it is left out");
        }
        return;
    }
    bool named = false;
    for (Shape::Part & part : shape.parts) {
        const scene::Declaration * declared = declarationIn(parametersOf(declarations, part.kind), name);
        if (declared == nullptr) {
            continue;
        }
        if (const std::expected<scene::Value, v3d::type::Failure> taken = takenBy(*declared, value)) {
            setIn(part.parameters, name, *taken);
        } else {
            shape.notes.push_back(about + taken.error().describe() + ", so it is left out of the " + part.kind);
        }
        named = true;
    }
    if (!named) {
        shape.notes.push_back(about + "names no parameter of its instance or of its geometry, so it is left out");
    }
}

/**
 * Sets the parameters a prim's constant primvars in moya's namespace name, as setOwn() does. One
 * with no value sets nothing, and is not noted.
 **/
void readOwn(const PXR_NS::HdContainerDataSourceHandle & prim, const scene::Schema & declarations, Shape & shape) {
    const PXR_NS::HdPrimvarsSchema primvars = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    for (const PXR_NS::TfToken & token : primvars ? primvars.GetPrimvarNames() : PXR_NS::TfTokenVector {}) {
        const std::string & primvar = token.GetString();
        if (!primvar.starts_with(kNamespace)) {
            continue;
        }
        const std::string about = "has the primvar " + primvar + ", which ";
        const PXR_NS::HdPrimvarSchema schema = primvars.GetPrimvar(token);
        const PXR_NS::TfToken interpolation = valueOf(schema.GetInterpolation(), PXR_NS::HdPrimvarSchemaTokens->constant);
        const PXR_NS::HdSampledDataSourceHandle source = schema.GetFlattenedPrimvarValue();
        if (!source) {
            continue;
        }
        if (interpolation != PXR_NS::HdPrimvarSchemaTokens->constant) {
            shape.notes.push_back(about + "is not constant, so it is left out");
            continue;
        }
        setOwn(primvar.substr(kNamespace.size()), source->GetValue(0.0F), about, declarations, shape);
    }
}

};  // namespace

bool Shape::reads(const PXR_NS::TfToken & type) {
    return type == PXR_NS::HdPrimTypeTokens->mesh || type == PXR_NS::HdPrimTypeTokens->basisCurves || type == PXR_NS::HdPrimTypeTokens->points ||
        type == PXR_NS::HdPrimTypeTokens->sphere || type == PXR_NS::HdPrimTypeTokens->cone || type == PXR_NS::HdPrimTypeTokens->cylinder ||
        type == PXR_NS::HdPrimTypeTokens->volume;
}

Shape Shape::read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval, const scene::Schema & declarations) {
    Shape shape = shapeAt(type, prim, 0.0F);
    readOwn(prim, declarations, shape);
    const PXR_NS::HdPrimvarsSchema primvars = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    const PXR_NS::HdSampledDataSourceHandle points = primvars.GetPrimvar(PXR_NS::HdTokens->points).GetFlattenedPrimvarValue();
    const PXR_NS::HdSampledDataSourceHandle widths = primvars.GetPrimvar(PXR_NS::HdTokens->widths).GetFlattenedPrimvarValue();
    std::vector<float> times = timesOf({ points, widths }, interval);
    if (figure::Pose::isPart(shape.placing.own)) {
        const std::vector<float> every = figure::Pose::timesOf(prim, timesOf({ PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix(), points, widths }, interval));
        shape.placing.transform = transformsOf(prim, every);
        times = times.empty() ? times : every;
    } else {
        shape.placing.transform = transformsOf(prim, interval);
    }
    if (times.empty()) {
        return shape;
    }
    std::vector<Shape> posed;
    posed.reserve(times.size());
    for (const float time : times) {
        posed.push_back(shapeAt(type, prim, time));
    }
    move(times, posed, shape);
    return shape;
}

};  // namespace v3d::moya::hydra::prim
