/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Quadric.h"

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/coneSchema.h>
#include <pxr/imaging/hd/cylinderSchema.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/sphereSchema.h>
#include <pxr/imaging/hd/tokens.h>

#include <string>
#include <utility>
#include <vector>

#include "Placing.h"
#include "Primvar.h"
#include "Shape.h"
#include "Value.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** A quadric's sweep about z, in degrees: the whole turn. **/
constexpr float kTurn = 360.0F;
/** UsdGeom's dimensions where a prim gives none. **/
constexpr double kRadius = 1.0;
constexpr double kHeight = 2.0;

/** A dimension a data source gives, as the scene holds it. **/
float dimensionOf(const PXR_NS::HdDoubleDataSourceHandle & source, double fallback) {
    return static_cast<float>(valueOf(source, fallback));
}

/** Turns a disk, which faces +z, to face -z: half a turn about x, which negates y and z. **/
glm::mat4 downward() {
    glm::mat4 turned { 1.0F };
    turned[1][1] = -1.0F;
    turned[2][2] = -1.0F;
    return turned;
}

/** A disk at a height, of a radius. **/
Shape::Part disk(const std::string & suffix, float height, float radius, const glm::mat4 & transform) {
    return Shape::Part { .suffix = suffix,
        .kind = "disk",
        .parameters = { { "height", scene::Value::number(height) }, { "radius", scene::Value::number(radius) }, { "thetamax", scene::Value::number(kTurn) } },
        .primvars = {},
        .transform = transform };
}

/** The parts of a cone, whose base lies at z = 0 and whose apex at its height. **/
std::vector<Shape::Part> coneOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    const PXR_NS::HdConeSchema cone = PXR_NS::HdConeSchema::GetFromParent(prim);
    const float height = dimensionOf(cone.GetHeight(), kHeight);
    const float radius = dimensionOf(cone.GetRadius(), kRadius);
    std::vector<Shape::Part> parts { Shape::Part { .suffix = ".side",
        .kind = "cone",
        .parameters = { { "height", scene::Value::number(height) }, { "radius", scene::Value::number(radius) }, { "thetamax", scene::Value::number(kTurn) } } } };
    if (radius > 0.0F) {
        parts.push_back(disk(".bottom", 0.0F, radius, downward()));
    }
    return parts;
}

/** The parts of a cylinder, centred on z = 0, of a radius at each end. **/
std::vector<Shape::Part> cylinderOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    const PXR_NS::HdCylinderSchema cylinder = PXR_NS::HdCylinderSchema::GetFromParent(prim);
    const float height = dimensionOf(cylinder.GetHeight(), kHeight);
    const float radius = dimensionOf(cylinder.GetRadius(), kRadius);
    const float top = dimensionOf(cylinder.GetRadiusTop(), radius);
    const float bottom = dimensionOf(cylinder.GetRadiusBottom(), radius);
    const float half = height / 2.0F;
    std::vector<Shape::Part> parts;
    if (top == bottom) {
        parts.push_back(Shape::Part { .suffix = ".side",
            .kind = "cylinder",
            .parameters = { { "radius", scene::Value::number(top) }, { "zmin", scene::Value::number(-half) }, { "zmax", scene::Value::number(half) },
                { "thetamax", scene::Value::number(kTurn) } } });
    } else {
        parts.push_back(Shape::Part { .suffix = ".side",
            .kind = "hyperboloid",
            .parameters = { { "point1", scene::Value::point(glm::vec3 { bottom, 0.0F, -half }) },
                { "point2", scene::Value::point(glm::vec3 { top, 0.0F, half }) }, { "thetamax", scene::Value::number(kTurn) } } });
    }
    if (top > 0.0F) {
        parts.push_back(disk(".top", half, top, glm::mat4 { 1.0F }));
    }
    if (bottom > 0.0F) {
        // half a turn about x takes a disk at half the height to the bottom, facing down
        parts.push_back(disk(".bottom", half, bottom, downward()));
    }
    return parts;
}

};  // namespace

Shape quadricOf(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim) {
    Shape shape;
    shape.placing = Placing::read(prim, shape.notes);
    if (type == PXR_NS::HdPrimTypeTokens->sphere) {
        const float radius = dimensionOf(PXR_NS::HdSphereSchema::GetFromParent(prim).GetRadius(), kRadius);
        shape.parts.push_back(Shape::Part { .suffix = {},
            .kind = "sphere",
            .parameters = { { "radius", scene::Value::number(radius) }, { "zmin", scene::Value::number(-radius) }, { "zmax", scene::Value::number(radius) },
                { "thetamax", scene::Value::number(kTurn) } } });
    } else if (type == PXR_NS::HdPrimTypeTokens->cone) {
        shape.parts = coneOf(prim);
    } else {
        shape.parts = cylinderOf(prim);
    }

    std::vector<Primvar> constant;
    for (Primvar & primvar : Primvar::readAll(prim, 0.0F, shape.notes)) {
        if (primvar.interpolation == scene::Interpolation::Constant) {
            constant.push_back(std::move(primvar));
        } else {
            shape.notes.push_back("has the primvar " + primvar.name + ", which is not constant, so it is left out");
        }
    }
    for (Shape::Part & part : shape.parts) {
        part.primvars = constant;
    }
    return shape;
}

};  // namespace v3d::moya::hydra::prim
