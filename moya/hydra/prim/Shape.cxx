/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/tokens.h>

#include <utility>

#include "Curves.h"
#include "Mesh.h"
#include "Points.h"
#include "Quadric.h"
#include "Volume.h"

namespace v3d::moya::hydra::prim {

bool Shape::reads(const PXR_NS::TfToken & type) {
    return type == PXR_NS::HdPrimTypeTokens->mesh || type == PXR_NS::HdPrimTypeTokens->basisCurves || type == PXR_NS::HdPrimTypeTokens->points ||
        type == PXR_NS::HdPrimTypeTokens->sphere || type == PXR_NS::HdPrimTypeTokens->cone || type == PXR_NS::HdPrimTypeTokens->cylinder ||
        type == PXR_NS::HdPrimTypeTokens->volume;
}

Shape Shape::read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim) {
    if (type == PXR_NS::HdPrimTypeTokens->basisCurves) {
        return curvesOf(prim);
    }
    if (type == PXR_NS::HdPrimTypeTokens->points) {
        return pointsOf(prim);
    }
    if (type == PXR_NS::HdPrimTypeTokens->volume) {
        return volumeOf(prim);
    }
    if (type != PXR_NS::HdPrimTypeTokens->mesh) {
        return quadricOf(type, prim);
    }
    Mesh mesh = Mesh::read(prim);
    Shape shape { .placing = mesh.placing, .notes = std::move(mesh.notes) };
    scene::build::Parameters parameters = mesh.shape.parameters();
    if (mesh.displacementBound) {
        parameters.emplace_back("displacementBound", scene::Value::number(*mesh.displacementBound));
    }
    shape.parts.push_back(Part { .suffix = {}, .kind = mesh.shape.kind(), .parameters = std::move(parameters), .primvars = std::move(mesh.primvars) });
    return shape;
}

};  // namespace v3d::moya::hydra::prim
