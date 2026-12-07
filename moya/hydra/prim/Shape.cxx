/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/tokens.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Curves.h"
#include "Mesh.h"
#include "Motion.h"
#include "Points.h"
#include "Quadric.h"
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
    scene::build::Parameters parameters = mesh.shape.parameters();
    if (mesh.displacementBound) {
        parameters.emplace_back("displacementBound", scene::Value::number(*mesh.displacementBound));
    }
    shape.parts.push_back(Shape::Part { .suffix = {}, .kind = mesh.shape.kind(), .parameters = std::move(parameters), .motion = {}, .primvars = std::move(mesh.primvars) });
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

};  // namespace

bool Shape::reads(const PXR_NS::TfToken & type) {
    return type == PXR_NS::HdPrimTypeTokens->mesh || type == PXR_NS::HdPrimTypeTokens->basisCurves || type == PXR_NS::HdPrimTypeTokens->points ||
        type == PXR_NS::HdPrimTypeTokens->sphere || type == PXR_NS::HdPrimTypeTokens->cone || type == PXR_NS::HdPrimTypeTokens->cylinder ||
        type == PXR_NS::HdPrimTypeTokens->volume;
}

Shape Shape::read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval) {
    Shape shape = shapeAt(type, prim, 0.0F);
    shape.placing.transform = transformsOf(prim, interval);
    const PXR_NS::HdPrimvarsSchema primvars = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    const std::vector<float> times = timesOf(
        { primvars.GetPrimvar(PXR_NS::HdTokens->points).GetFlattenedPrimvarValue(), primvars.GetPrimvar(PXR_NS::HdTokens->widths).GetFlattenedPrimvarValue() },
        interval);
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
