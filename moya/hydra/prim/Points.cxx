/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Points.h"

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/tokens.h>

#include <optional>
#include <utility>
#include <vector>

#include "Placing.h"
#include "Primvar.h"
#include "Shape.h"

namespace v3d::moya::hydra::prim {

Shape pointsOf(const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    Shape shape;
    shape.placing = Placing::read(prim, shape.notes);
    std::vector<Primvar> primvars = Primvar::readAll(prim, time, shape.notes);
    const std::optional<Primvar> points = Primvar::take(primvars, "P");
    const std::optional<Primvar> widths = Primvar::take(primvars, PXR_NS::HdTokens->widths.GetString());

    scene::build::Parameters parameters;
    const std::optional<scene::Value> made = points ? points->points() : std::nullopt;
    if (points && !made) {
        shape.notes.push_back("has points that are not points of three floats, so it has none");
    }
    parameters.emplace_back("P", made.value_or(scene::Value::points({})));
    if (widths && widths->type == scene::Type::Float && widths->width == 1) {
        if (widths->interpolation == scene::Interpolation::Constant) {
            parameters.emplace_back("constantWidth", scene::Value::number(widths->floats.empty() ? 1.0F : widths->floats.front()));
        } else {
            parameters.emplace_back("width", scene::Value::floats(widths->floats));
        }
    } else if (widths) {
        shape.notes.push_back("has widths that are not floats, so it takes the constant width");
    }
    parameters.emplace_back("profile", scene::Value::string("round"));

    shape.parts.push_back(Shape::Part { .suffix = {}, .kind = "points", .parameters = std::move(parameters), .primvars = std::move(primvars) });
    return shape;
}

};  // namespace v3d::moya::hydra::prim
