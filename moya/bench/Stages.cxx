/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/Stages.h>

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>

#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/references.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/basisCurves.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xform.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdGeom/xformOp.h>
#include <pxr/usd/usdLux/diskLight.h>
#include <pxr/usd/usdLux/domeLight.h>
#include <pxr/usd/usdLux/lightAPI.h>
#include <pxr/usd/usdLux/rectLight.h>
#include <pxr/usd/usdLux/sphereLight.h>
#include <pxr/usd/usdRender/settings.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::bench {

namespace {

/** The focal length every camera is written with, against which its aperture gives its view. **/
constexpr double kFocalLength = 50.0;

/**
 * An orthographic camera's aperture, in tenths of the stage's unit as USD authors it, that spans
 * the screen window moya gives a square frame, from -1 to 1.
 **/
constexpr double kOrthographicAperture = 20.0;

/** The kinds the stage writes. **/
const std::set<std::string> & written() {
    static const std::set<std::string> kinds { "options", "camera", "mesh", "curves", "group", "instance", "shader", "material", "domeLight",
        "rectLight", "diskLight", "sphereLight" };
    return kinds;
}

/** A name made a prim's name: every character that is not a letter or a digit an underscore. **/
std::string primName(const std::string & name) {
    std::string out = name;
    std::ranges::replace_if(out, [](char character) { return !std::isalnum(static_cast<unsigned char>(character)); }, '_');
    if (out.empty() || std::isdigit(static_cast<unsigned char>(out.front())) != 0) {
        out.insert(0, "_");
    }
    return out;
}

/** The path of the prototype a geometry or a group is written as. **/
PXR_NS::SdfPath prototypePath(const std::string & name) {
    return PXR_NS::SdfPath("/Prototypes").AppendChild(PXR_NS::TfToken(primName(name)));
}

/** A matrix of moya's as USD's. glm's columns are USD's rows, so the floats keep their order. **/
PXR_NS::GfMatrix4d matrixOf(const glm::mat4 & matrix) {
    PXR_NS::GfMatrix4d out;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            out[row][column] = static_cast<double>(matrix[row][column]);
        }
    }
    return out;
}

/** The points of a value. **/
PXR_NS::VtVec3fArray pointsOf(const scene::Value & value) {
    PXR_NS::VtVec3fArray out(value.size());
    for (std::size_t at = 0; at < value.size(); ++at) {
        const glm::vec3 point = value.triple(at);
        out[at] = PXR_NS::GfVec3f(point.x, point.y, point.z);
    }
    return out;
}

/** The integers of a value. **/
PXR_NS::VtIntArray integersOf(const scene::Value & value) {
    const std::vector<std::int32_t> & integers = value.integerArray();
    return { integers.begin(), integers.end() };
}

/** The time a sample of a parameter is written at: its time in the shutter, or the default. **/
PXR_NS::UsdTimeCode timeOf(const scene::Samples & samples, std::size_t sample) {
    return samples.times.empty() ? PXR_NS::UsdTimeCode::Default() : PXR_NS::UsdTimeCode(static_cast<double>(samples.times[sample]));
}

/** USD's interpolation of a primvar's class. **/
PXR_NS::TfToken interpolationOf(scene::Interpolation interpolation) {
    switch (interpolation) {
        case scene::Interpolation::Constant:
            return PXR_NS::UsdGeomTokens->constant;
        case scene::Interpolation::Uniform:
            return PXR_NS::UsdGeomTokens->uniform;
        case scene::Interpolation::Varying:
            return PXR_NS::UsdGeomTokens->varying;
        case scene::Interpolation::Vertex:
            return PXR_NS::UsdGeomTokens->vertex;
        case scene::Interpolation::FaceVarying:
            return PXR_NS::UsdGeomTokens->faceVarying;
    }
    return PXR_NS::UsdGeomTokens->constant;
}

/** Writes an object's transform, each of its samples, as one matrix op, after a matrix. **/
void transform(const PXR_NS::UsdGeomXformable & prim, const scene::Scene & scene, const scene::Handle & object, const glm::mat4 & after) {
    const scene::Samples & samples = scene.samples(object, "transform");
    const PXR_NS::UsdGeomXformOp op = prim.AddTransformOp();
    for (std::size_t sample = 0; sample < samples.values.size(); ++sample) {
        op.Set(matrixOf(samples.values[sample].matrixAt(0) * after), timeOf(samples, sample));
    }
}

/** Writes a mesh's points, faces and primvars of two floats to a prim. **/
void mesh(const PXR_NS::UsdStagePtr & stage, const PXR_NS::SdfPath & path, const scene::Scene & scene, const scene::Handle & object) {
    const PXR_NS::UsdGeomMesh out = PXR_NS::UsdGeomMesh::Define(stage, path);
    out.CreateSubdivisionSchemeAttr(PXR_NS::VtValue(PXR_NS::UsdGeomTokens->none));
    const scene::Samples & points = scene.samples(object, "P");
    const PXR_NS::UsdAttribute moving = out.CreatePointsAttr();
    for (std::size_t sample = 0; sample < points.values.size(); ++sample) {
        moving.Set(pointsOf(points.values[sample]), timeOf(points, sample));
    }
    out.CreateFaceVertexCountsAttr(PXR_NS::VtValue(integersOf(scene.value(object, "vertices"))));
    out.CreateFaceVertexIndicesAttr(PXR_NS::VtValue(integersOf(scene.value(object, "indices"))));
    const PXR_NS::UsdGeomPrimvarsAPI primvars(out);
    for (const scene::Declaration & declared : scene.primvars(object)) {
        if (declared.type != scene::Type::Float || declared.width != 2U) {
            throw std::invalid_argument("the stage writes no primvar " + declared.name + " but one of two floats");
        }
        const std::vector<float> & floats = scene.value(object, declared.name).floatArray();
        PXR_NS::VtVec2fArray pairs(floats.size() / 2U);
        for (std::size_t at = 0; at < pairs.size(); ++at) {
            pairs[at] = PXR_NS::GfVec2f(floats[at * 2U], floats[(at * 2U) + 1U]);
        }
        primvars.CreatePrimvar(PXR_NS::TfToken(declared.name), PXR_NS::SdfValueTypeNames->TexCoord2fArray, interpolationOf(declared.interpolation))
            .Set(pairs);
    }
}

/** Writes curves' points, counts, type, basis and constant width to a prim. **/
void curves(const PXR_NS::UsdStagePtr & stage, const PXR_NS::SdfPath & path, const scene::Scene & scene, const scene::Handle & object) {
    PXR_NS::UsdGeomBasisCurves out = PXR_NS::UsdGeomBasisCurves::Define(stage, path);
    out.CreatePointsAttr(PXR_NS::VtValue(pointsOf(scene.value(object, "P"))));
    out.CreateCurveVertexCountsAttr(PXR_NS::VtValue(integersOf(scene.value(object, "vertices"))));
    const bool cubic = scene.value(object, "type").stringArray().front() == "cubic";
    out.CreateTypeAttr(PXR_NS::VtValue(cubic ? PXR_NS::UsdGeomTokens->cubic : PXR_NS::UsdGeomTokens->linear));
    const std::string & basis = scene.value(object, "basis").stringArray().front();
    PXR_NS::TfToken basisToken = PXR_NS::UsdGeomTokens->bezier;
    if (basis == "b-spline") {
        basisToken = PXR_NS::UsdGeomTokens->bspline;
    } else if (basis == "catmull-rom") {
        basisToken = PXR_NS::UsdGeomTokens->catmullRom;
    } else if (basis != "bezier") {
        throw std::invalid_argument("the stage writes no curves of the basis " + basis);
    }
    out.CreateBasisAttr(PXR_NS::VtValue(basisToken));
    out.CreateWidthsAttr(PXR_NS::VtValue(PXR_NS::VtFloatArray { scene.value(object, "constantWidth").floatArray().front() }));
    out.SetWidthsInterpolation(PXR_NS::UsdGeomTokens->constant);
}

/** Writes a geometry, a mesh or curves, to a prim. **/
void geometry(const PXR_NS::UsdStagePtr & stage, const PXR_NS::SdfPath & path, const scene::Scene & scene, const scene::Handle & object) {
    if (scene.schema().kind(object.kind).name == "mesh") {
        mesh(stage, path, scene, object);
    } else {
        curves(stage, path, scene, object);
    }
}

/** Binds an instance's material, if it has one, to a prim. **/
void bind(const PXR_NS::UsdStagePtr & stage, const PXR_NS::UsdPrim & prim, const scene::Scene & scene, const scene::Handle & instance) {
    if (const std::optional<scene::Handle> material = scene.target(instance, "material"); material) {
        PXR_NS::UsdShadeMaterialBindingAPI::Apply(prim).Bind(PXR_NS::UsdShadeMaterial::Get(stage, materialPath(scene.name(*material))));
    }
}

/** Writes an instance as an instanceable prim that references its prototype's. **/
void instance(const PXR_NS::UsdStagePtr & stage, const PXR_NS::SdfPath & path, const scene::Scene & scene, const scene::Handle & object) {
    const PXR_NS::UsdGeomXform out = PXR_NS::UsdGeomXform::Define(stage, path);
    out.GetPrim().GetReferences().AddInternalReference(prototypePath(scene.name(*scene.target(object, "prototype"))));
    out.GetPrim().SetInstanceable(true);
    transform(out, scene, object, glm::mat4(1.0F));
    bind(stage, out.GetPrim(), scene, object);
}

/** Writes a camera, its field of view as its aperture, and its shutter. **/
void camera(const PXR_NS::UsdStagePtr & stage, const scene::Scene & scene, const scene::Handle & object) {
    const PXR_NS::UsdGeomCamera out = PXR_NS::UsdGeomCamera::Define(stage, worldPath(scene.name(object)));
    // moya's camera looks down +z and USD's down -z, so the camera's z is turned round
    glm::mat4 turn { 1.0F };
    turn[2][2] = -1.0F;
    transform(out, scene, object, turn);
    if (!scene.value(object, "screen").floatArray().empty()) {
        throw std::invalid_argument("the stage writes no camera of a screen window");
    }
    double aperture = 0.0;
    if (scene.value(object, "projection").stringArray().front() == "perspective") {
        aperture = 2.0 * kFocalLength * std::tan(glm::radians(static_cast<double>(scene.value(object, "fov").floatArray().front())) / 2.0);
    } else {
        out.CreateProjectionAttr(PXR_NS::VtValue(PXR_NS::UsdGeomTokens->orthographic));
        aperture = kOrthographicAperture;
    }
    out.CreateFocalLengthAttr(PXR_NS::VtValue(static_cast<float>(kFocalLength)));
    out.CreateHorizontalApertureAttr(PXR_NS::VtValue(static_cast<float>(aperture)));
    out.CreateVerticalApertureAttr(PXR_NS::VtValue(static_cast<float>(aperture)));
    out.CreateClippingRangeAttr(
        PXR_NS::VtValue(PXR_NS::GfVec2f(scene.value(object, "near").floatArray().front(), scene.value(object, "far").floatArray().front())));
    const std::vector<float> & shutter = scene.value(object, "shutter").floatArray();
    out.CreateShutterOpenAttr(PXR_NS::VtValue(static_cast<double>(shutter[0])));
    out.CreateShutterCloseAttr(PXR_NS::VtValue(static_cast<double>(shutter[1])));
}

/** Writes a light of its kind, with its transform, colour, intensity, exposure and size. **/
void light(const PXR_NS::UsdStagePtr & stage, const scene::Scene & scene, const scene::Handle & object) {
    const std::string & kind = scene.schema().kind(object.kind).name;
    const PXR_NS::SdfPath path = worldPath(scene.name(object));
    const auto number = [&](const char * parameter) { return PXR_NS::VtValue(scene.value(object, parameter).floatArray().front()); };
    PXR_NS::UsdPrim prim;
    if (kind == "domeLight") {
        prim = PXR_NS::UsdLuxDomeLight::Define(stage, path).GetPrim();
    } else if (kind == "rectLight") {
        const PXR_NS::UsdLuxRectLight rect = PXR_NS::UsdLuxRectLight::Define(stage, path);
        rect.CreateWidthAttr(number("width"));
        rect.CreateHeightAttr(number("height"));
        prim = rect.GetPrim();
    } else if (kind == "diskLight") {
        const PXR_NS::UsdLuxDiskLight disk = PXR_NS::UsdLuxDiskLight::Define(stage, path);
        disk.CreateRadiusAttr(number("radius"));
        prim = disk.GetPrim();
    } else {
        const PXR_NS::UsdLuxSphereLight sphere = PXR_NS::UsdLuxSphereLight::Define(stage, path);
        sphere.CreateRadiusAttr(number("radius"));
        prim = sphere.GetPrim();
    }
    transform(PXR_NS::UsdGeomXformable(prim), scene, object, glm::mat4(1.0F));
    const PXR_NS::UsdLuxLightAPI lit(prim);
    const glm::vec3 colour = scene.value(object, "colour").triple(0);
    lit.CreateColorAttr(PXR_NS::VtValue(PXR_NS::GfVec3f(colour.x, colour.y, colour.z)));
    lit.CreateIntensityAttr(number("intensity"));
    lit.CreateExposureAttr(number("exposure"));
}

/** Writes a material of a MaterialX surface shader and the shader's constant inputs. **/
void material(const PXR_NS::UsdStagePtr & stage, const scene::Scene & scene, const scene::Handle & object) {
    const std::string & name = scene.name(object);
    const PXR_NS::UsdShadeMaterial out = PXR_NS::UsdShadeMaterial::Define(stage, materialPath(name));
    const std::optional<scene::Handle> surface = scene.target(object, "surface");
    if (!surface) {
        return;
    }
    if (scene.value(*surface, "language").stringArray().front() != "materialx") {
        throw std::invalid_argument("the stage writes no shader but a MaterialX one");
    }
    PXR_NS::UsdShadeShader shader = PXR_NS::UsdShadeShader::Define(stage, shaderPath(name, scene.name(*surface)));
    shader.CreateIdAttr(PXR_NS::VtValue(PXR_NS::TfToken(scene.value(*surface, "shader").stringArray().front())));
    for (const scene::Declaration & declared : scene.primvars(*surface)) {
        const scene::Value & value = scene.value(*surface, declared.name);
        if (declared.type == scene::Type::Colour) {
            const glm::vec3 colour = value.triple(0);
            shader.CreateInput(PXR_NS::TfToken(declared.name), PXR_NS::SdfValueTypeNames->Color3f).Set(PXR_NS::GfVec3f(colour.x, colour.y, colour.z));
        } else if (declared.type == scene::Type::Float) {
            shader.CreateInput(PXR_NS::TfToken(declared.name), PXR_NS::SdfValueTypeNames->Float).Set(value.floatArray().front());
        } else {
            throw std::invalid_argument("the stage writes no input " + declared.name + " but a colour or a float");
        }
    }
    out.CreateSurfaceOutput(PXR_NS::TfToken("mtlx")).ConnectToSource(shader.ConnectableAPI(), PXR_NS::TfToken("out"));
}

/** Writes the options as a settings prim of their resolution, samples and camera. **/
void options(const PXR_NS::UsdStagePtr & stage, const scene::Scene & scene, const scene::Handle & object) {
    const PXR_NS::UsdRenderSettings out = PXR_NS::UsdRenderSettings::Define(stage, settingsPath());
    const std::vector<std::int32_t> & resolution = scene.value(object, "resolution").integerArray();
    out.CreateResolutionAttr(PXR_NS::VtValue(PXR_NS::GfVec2i(resolution[0], resolution[1])));
    out.GetPrim()
        .CreateAttribute(PXR_NS::TfToken("moya:samples"), PXR_NS::SdfValueTypeNames->Int)
        .Set(scene.value(object, "samples").integerArray().front());
    if (const std::optional<scene::Handle> looking = scene.target(object, "camera"); looking) {
        out.CreateCameraRel().SetTargets({ worldPath(scene.name(*looking)) });
    }
}

/** The instances of a scene that place a prototype. **/
std::vector<scene::Handle> placing(const scene::Scene & scene, const scene::Handle & prototype) {
    std::vector<scene::Handle> out;
    for (const scene::Handle & instance : scene.objects("instance")) {
        if (scene.target(instance, "prototype") == prototype) {
            out.push_back(instance);
        }
    }
    return out;
}

/** Whether a geometry is placed once, in the world, and so is written where its instance lies. **/
bool alone(const scene::Scene & scene, const scene::Handle & geometry) {
    const std::vector<scene::Handle> instances = placing(scene, geometry);
    return instances.size() == 1U && !scene.target(instances.front(), "group");
}

};  // namespace

PXR_NS::SdfPath worldPath(const std::string & name) {
    return PXR_NS::SdfPath("/World").AppendChild(PXR_NS::TfToken(primName(name)));
}

PXR_NS::SdfPath materialPath(const std::string & material) {
    return PXR_NS::SdfPath("/Looks").AppendChild(PXR_NS::TfToken(primName(material)));
}

PXR_NS::SdfPath shaderPath(const std::string & material, const std::string & shader) {
    return materialPath(material).AppendChild(PXR_NS::TfToken(primName(shader)));
}

PXR_NS::SdfPath settingsPath() {
    return PXR_NS::SdfPath("/Render/settings");
}

PXR_NS::UsdStageRefPtr stageOf(const scene::Scene & scene) {
    const scene::Schema & schema = scene.schema();
    for (std::uint32_t kind = 0; kind < schema.size(); ++kind) {
        const std::string & name = schema.kind(kind).name;
        if (!written().contains(name) && !scene.objects(name).empty()) {
            throw std::invalid_argument("the stage writes no " + name);
        }
    }
    const PXR_NS::UsdStageRefPtr made = PXR_NS::UsdStage::CreateInMemory();
    // every prim is defined through a weak pointer to the stage, as USD's schemas take it
    const PXR_NS::UsdStagePtr stage(made);
    PXR_NS::UsdGeomXform::Define(stage, PXR_NS::SdfPath("/World"));
    // a prototype is abstract, so only what references it is rendered
    stage->CreateClassPrim(PXR_NS::SdfPath("/Prototypes"));

    for (const scene::Handle & object : scene.objects("material")) {
        material(stage, scene, object);
    }
    std::vector<scene::Handle> geometries = scene.objects("mesh");
    const std::vector<scene::Handle> strands = scene.objects("curves");
    geometries.insert(geometries.end(), strands.begin(), strands.end());
    for (const scene::Handle & object : geometries) {
        if (!alone(scene, object)) {
            PXR_NS::UsdGeomXform::Define(stage, prototypePath(scene.name(object)));
            geometry(stage, prototypePath(scene.name(object)).AppendChild(PXR_NS::TfToken("shape")), scene, object);
        }
    }
    for (const scene::Handle & group : scene.objects("group")) {
        PXR_NS::UsdGeomXform::Define(stage, prototypePath(scene.name(group)));
    }
    for (const scene::Handle & object : scene.objects("instance")) {
        const scene::Handle prototype = *scene.target(object, "prototype");
        const std::optional<scene::Handle> group = scene.target(object, "group");
        const PXR_NS::SdfPath parent = group ? prototypePath(scene.name(*group)) : PXR_NS::SdfPath("/World");
        const PXR_NS::SdfPath path = parent.AppendChild(PXR_NS::TfToken(primName(scene.name(object))));
        if (schema.kind(prototype.kind).name != "group" && alone(scene, prototype)) {
            geometry(stage, path, scene, prototype);
            transform(PXR_NS::UsdGeomXformable(stage->GetPrimAtPath(path)), scene, object, glm::mat4(1.0F));
            bind(stage, stage->GetPrimAtPath(path), scene, object);
        } else {
            instance(stage, path, scene, object);
        }
    }
    for (const scene::Handle & object : scene.objects("camera")) {
        camera(stage, scene, object);
    }
    for (const char * kind : { "domeLight", "rectLight", "diskLight", "sphereLight" }) {
        for (const scene::Handle & object : scene.objects(kind)) {
            light(stage, scene, object);
        }
    }
    for (const scene::Handle & object : scene.objects("options")) {
        options(stage, scene, object);
    }
    return made;
}

};  // namespace v3d::moya::bench
