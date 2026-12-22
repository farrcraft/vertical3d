/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/Node.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/Marks.h>
#include <api/interchange/usd/internal/Rotation.h>
#include <api/type/Checked.h>
#include <pxr/base/gf/range1f.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/valueTypeName.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/references.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/basisCurves.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdGeom/curves.h>
#include <pxr/usd/usdGeom/imageable.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/metrics.h>
#include <pxr/usd/usdGeom/nurbsCurves.h>
#include <pxr/usd/usdGeom/pointBased.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/scope.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xform.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdGeom/xformOp.h>
#include <pxr/usd/usdLux/distantLight.h>
#include <pxr/usd/usdLux/lightAPI.h>
#include <pxr/usd/usdLux/shapingAPI.h>
#include <pxr/usd/usdLux/sphereLight.h>
#include <pxr/usd/usdShade/connectableAPI.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

namespace {

pxr::GfVec3f degreesOf(const glm::vec3& radians) {
    const glm::vec3 degrees = glm::degrees(radians);
    return { degrees.x, degrees.y, degrees.z };
}

glm::quat quaternionOf(const glm::vec4& value) {
    return { value.w, value.x, value.y, value.z };
}

std::size_t partsOf(const Mesh& mesh, mesh::Domain domain) {
    switch (domain) {
        case mesh::Domain::Face:
            return mesh.counts.size();
        case mesh::Domain::Point:
            return mesh.points.size();
        case mesh::Domain::Corner:
            return mesh.indices.size();
        case mesh::Domain::Mesh:
            break;
    }
    return 1;
}

pxr::TfToken interpolationOf(mesh::Domain domain) {
    switch (domain) {
        case mesh::Domain::Face:
            return pxr::UsdGeomTokens->uniform;
        case mesh::Domain::Point:
            return pxr::UsdGeomTokens->vertex;
        case mesh::Domain::Corner:
            return pxr::UsdGeomTokens->faceVarying;
        case mesh::Domain::Mesh:
            break;
    }
    return pxr::UsdGeomTokens->constant;
}

/**
 * The numbers of a value, so values can be told apart in a map.
 **/
template <typename T>
std::array<float, 4> keyOf(const T& value) {
    std::array<float, 4> key{};
    if constexpr (std::is_same_v<T, bool>) {
        key[0] = value ? 1.0F : 0.0F;
    } else if constexpr (std::is_same_v<T, std::int32_t>) {
        key[0] = static_cast<float>(value);
    } else if constexpr (std::is_same_v<T, float>) {
        key[0] = value;
    } else {
        for (glm::length_t index = 0; index < T::length(); index++) {
            key[static_cast<std::size_t>(index)] = value[index];
        }
    }
    return key;
}

/**
 * A corner attribute moved onto the points, when every corner at a point holds the same value.
 **/
template <typename T>
std::optional<std::vector<T>> onPoints(const Mesh& mesh, const std::vector<T>& corners) {
    std::vector<std::optional<T>> points(mesh.points.size());
    for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
        std::optional<T>& point = points[mesh.indices[corner]];
        if (point && *point != corners[corner]) {
            return std::nullopt;
        }
        point = corners[corner];
    }
    std::vector<T> values;
    values.reserve(points.size());
    for (const std::optional<T>& point : points) {
        values.push_back(point.value_or(T{}));
    }
    return values;
}

/**
 * A vector of two or four floats as OpenUSD holds it.
 **/
pxr::GfVec2f vector2(const glm::vec2& value) {
    return { value.x, value.y };
}

pxr::GfVec4f vector4(const glm::vec4& value) {
    return { value.x, value.y, value.z, value.w };
}

/**
 * The clamped uniform knots of an open curve: order knots at each end, and the ones between
 * spaced one apart.
 **/
std::vector<double> clampedKnots(std::size_t points, unsigned int order) {
    const std::size_t spans = points >= order ? points - order + 1 : 1;
    std::vector<double> knots;
    knots.reserve((2 * static_cast<std::size_t>(order)) + spans);
    for (unsigned int each = 0; each < order; each++) {
        knots.push_back(0.0);
    }
    for (std::size_t inner = 1; inner < spans; inner++) {
        knots.push_back(static_cast<double>(inner));
    }
    for (unsigned int each = 0; each < order; each++) {
        knots.push_back(static_cast<double>(spans));
    }
    return knots;
}

pxr::GfVec3f toUsd(const glm::vec3& value) {
    return { value.x, value.y, value.z };
}

};  // namespace

bool Writer::Form::operator<(const Form& other) const {
    return std::tie(type, basis, wrap) < std::tie(other.type, other.basis, other.wrap);
}

Writer::Writer(const Scene& scene, double metresPerUnit) :
    scene_(scene), metres_(metresPerUnit), rate_(scene.timeline.rate > 0.0F ? scene.timeline.rate : DEFAULT_RATE), startCode_(0.0),
    endCode_(0.0) {
    rescale(&scene_, static_cast<float>(1.0 / metres_));
}

pxr::UsdStageRefPtr Writer::run() {
    stage_ = pxr::UsdStage::CreateInMemory();
    addMetadata();
    const pxr::UsdGeomXform root = pxr::UsdGeomXform::Define(stage_, pxr::SdfPath("/root"));
    root.GetPrim().SetCustomDataByKey(pxr::TfToken(std::string(GENERATED)), pxr::VtValue(true));
    stage_->SetDefaultPrim(root.GetPrim());
    addSurface(root.GetPrim());

    users_.assign(scene_.meshes.size(), 0);
    parents_.assign(scene_.nodes.size(), false);
    for (const Node& node : scene_.nodes) {
        if (node.mesh && *node.mesh < users_.size()) {
            users_[*node.mesh]++;
        }
        if (node.parent && *node.parent < parents_.size()) {
            parents_[*node.parent] = true;
        }
    }
    addPrototypes();
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        addNode(index);
    }
    for (const Channel& channel : scene_.channels) {
        if (channel.node >= scene_.nodes.size()) {
            notes_.push_back("a channel keys a node the scene does not have, and is left out");
        }
    }
    return stage_;
}

const std::vector<std::string>& Writer::notes() const {
    return notes_;
}

std::string Writer::identifierOf(const std::string& name, std::string_view fallback) {
    if (name.empty()) {
        return std::string(fallback);
    }
    if (pxr::SdfPath::IsValidIdentifier(name)) {
        return name;
    }
    std::string made;
    std::size_t at = 0;
    while (at < name.size()) {
        const auto lead = static_cast<unsigned char>(name[at]);
        std::size_t length = 1;
        // the lead byte of a UTF-8 character says how many bytes it takes
        constexpr unsigned int FOUR = 0xF0U;
        constexpr unsigned int THREE = 0xE0U;
        constexpr unsigned int TWO = 0xC0U;
        if (lead >= FOUR) {
            length = 4;
        } else if (lead >= THREE) {
            length = 3;
        } else if (lead >= TWO) {
            length = 2;
        }
        const std::string character = name.substr(at, length);
        at += length;
        if (made.empty() && pxr::SdfPath::IsValidIdentifier(character)) {
            made += character;
        } else if (pxr::SdfPath::IsValidIdentifier("_" + character)) {
            made += made.empty() ? "_" + character : character;
        } else {
            made += "_";
        }
    }
    return pxr::SdfPath::IsValidIdentifier(made) ? made : std::string(fallback);
}

std::string Writer::childName(const pxr::SdfPath& parent, const std::string& name, std::string_view fallback) {
    std::set<std::string>& taken = taken_[parent];
    const std::string base = identifierOf(name, fallback);
    std::string chosen = base;
    for (std::size_t suffix = 1; taken.contains(chosen); suffix++) {
        chosen = base + "_" + std::to_string(suffix);
    }
    taken.insert(chosen);
    return chosen;
}

std::vector<double> Writer::frames() const {
    std::vector<double> codes;
    codes.reserve(static_cast<std::size_t>(steps_) + 1);
    for (std::uint32_t step = 0; step <= steps_; step++) {
        codes.push_back(std::min(startCode_ + static_cast<double>(step), endCode_));
    }
    return codes;
}

void Writer::addMetadata() {
    pxr::UsdGeomSetStageUpAxis(stage_, pxr::UsdGeomTokens->y);
    pxr::UsdGeomSetStageMetersPerUnit(stage_, metres_);
    float start = scene_.timeline.start;
    float end = scene_.timeline.end;
    if (end <= start) {
        for (const Channel& channel : scene_.channels) {
            if (!channel.times.empty()) {
                start = std::min(start, channel.times.front());
                end = std::max(end, channel.times.back());
            }
        }
    }
    if (scene_.timeline.rate <= 0.0F && !scene_.channels.empty()) {
        notes_.push_back("the scene gives no frame rate, so its keys are sampled at 24 frames a second");
    }
    // a time is a frame's when it is within a thousandth of a frame of it, since a frame number
    // over the rate does not come back whole when multiplied by it
    constexpr double ROUNDING = 1.0e-3;
    startCode_ = std::floor((static_cast<double>(start) * rate_) + ROUNDING);
    endCode_ = std::max(startCode_, std::ceil((static_cast<double>(end) * rate_) - ROUNDING));
    const std::optional<std::uint32_t> steps = v3d::type::toCount(static_cast<float>(endCode_ - startCode_), MOST_FRAMES);
    if (!steps) {
        notes_.push_back("the timeline is longer than " + std::to_string(MOST_FRAMES) + " frames, so its keys are sampled on its first frame only");
        endCode_ = startCode_;
    }
    steps_ = steps.value_or(0);
    if (scene_.timeline.rate > 0.0F || !scene_.channels.empty()) {
        stage_->SetTimeCodesPerSecond(rate_);
        stage_->SetFramesPerSecond(rate_);
        stage_->SetStartTimeCode(startCode_);
        stage_->SetEndTimeCode(endCode_);
    }
}

void Writer::addPrototypes() {
    prototypes_.assign(scene_.meshes.size(), pxr::SdfPath());
    const pxr::SdfPath group("/Prototypes");
    bool made = false;
    for (std::size_t mesh = 0; mesh < scene_.meshes.size(); mesh++) {
        if (users_[mesh] < 2) {
            continue;
        }
        if (!made) {
            stage_->CreateClassPrim(group);
            made = true;
        }
        const std::string name = childName(group, scene_.meshes[mesh].name, "mesh");
        const pxr::SdfPath prototype = group.AppendChild(pxr::TfToken(name));
        pxr::UsdGeomXform::Define(stage_, prototype);
        fillMesh(pxr::UsdGeomMesh::Define(stage_, prototype.AppendChild(pxr::TfToken(name))), scene_.meshes[mesh]);
        prototypes_[mesh] = prototype;
    }
}

void Writer::addSurface(const pxr::UsdPrim& root) {
    const pxr::SdfPath scope = root.GetPath().AppendChild(pxr::TfToken("_materials"));
    pxr::UsdGeomScope::Define(stage_, scope).GetPrim().SetCustomDataByKey(pxr::TfToken(std::string(SURFACE)), pxr::VtValue(true));
    const pxr::SdfPath path = scope.AppendChild(pxr::TfToken("Surface"));
    const pxr::UsdShadeMaterial material = pxr::UsdShadeMaterial::Define(stage_, path);

    pxr::UsdShadeShader colour = pxr::UsdShadeShader::Define(stage_, path.AppendChild(pxr::TfToken("Colour")));
    colour.CreateIdAttr().Set(pxr::TfToken("UsdPrimvarReader_float3"));
    colour.CreateInput(pxr::TfToken("varname"), pxr::SdfValueTypeNames->String).Set(std::string("displayColor"));
    colour.CreateInput(pxr::TfToken("fallback"), pxr::SdfValueTypeNames->Float3).Set(pxr::GfVec3f(1.0F));
    const pxr::UsdShadeOutput read = colour.CreateOutput(pxr::TfToken("result"), pxr::SdfValueTypeNames->Float3);

    // the specular workflow with no specular colour leaves only the diffuse lobe, as a matte has
    pxr::UsdShadeShader surface = pxr::UsdShadeShader::Define(stage_, path.AppendChild(pxr::TfToken("Matte")));
    surface.CreateIdAttr().Set(pxr::TfToken("UsdPreviewSurface"));
    surface.CreateInput(pxr::TfToken("diffuseColor"), pxr::SdfValueTypeNames->Color3f).ConnectToSource(read);
    surface.CreateInput(pxr::TfToken("useSpecularWorkflow"), pxr::SdfValueTypeNames->Int).Set(1);
    surface.CreateInput(pxr::TfToken("specularColor"), pxr::SdfValueTypeNames->Color3f).Set(pxr::GfVec3f(0.0F));
    surface.CreateInput(pxr::TfToken("roughness"), pxr::SdfValueTypeNames->Float).Set(1.0F);
    material.CreateSurfaceOutput().ConnectToSource(surface.ConnectableAPI(), pxr::TfToken("surface"));

    pxr::UsdShadeMaterialBindingAPI::Apply(root).Bind(material);
}

Writer::Contents Writer::contentsOf(std::size_t index) {
    const Node& node = scene_.nodes[index];
    Contents contents{ .mesh = node.mesh && *node.mesh < scene_.meshes.size(),
        .camera = node.camera && *node.camera < scene_.cameras.size(),
        .light = node.light && *node.light < scene_.lights.size(),
        .curves = node.curves && *node.curves < scene_.curves.size() };
    if (contents.curves) {
        contents.groups = groupsOf(scene_.curves[*node.curves]);
    }
    return contents;
}

void Writer::addNode(std::size_t index) {
    const Node& node = scene_.nodes[index];
    const pxr::SdfPath parent = node.parent && *node.parent < index ? paths_[*node.parent] : pxr::SdfPath("/root");
    const pxr::SdfPath path = parent.AppendChild(pxr::TfToken(childName(parent, node.name, "node")));
    paths_.push_back(path);

    const Contents contents = contentsOf(index);
    const bool holds = addOwn(path, index, contents);
    if (!holds) {
        pxr::UsdGeomXform::Define(stage_, path);
    }
    const pxr::UsdPrim prim = stage_->GetPrimAtPath(path);
    place(pxr::UsdGeomXformable(prim), index);
    show(prim, node);
    addHeld(path, index, contents, holds);
    noteMissingKeys(index, contents);
}

bool Writer::addOwn(const pxr::SdfPath& path, std::size_t index, const Contents& contents) {
    // the node's prim holds its first content itself where it can. A mesh or curves with
    // children of their own cannot, since a gprim holds no gprim, and neither can a shared mesh,
    // since an instance holds no children of its own
    const Node& node = scene_.nodes[index];
    if (contents.mesh) {
        const bool holds = users_[*node.mesh] < 2 && !parents_[index];
        if (holds) {
            addMeshPrim(path, *node.mesh, false);
        }
        return holds;
    }
    if (contents.camera) {
        addCamera(path, *node.camera, index);
        return true;
    }
    if (contents.light) {
        addLight(path, *node.light, index);
        return true;
    }
    if (contents.curves && contents.groups.size() == 1 && !parents_[index]) {
        addCurvesPrim(path, scene_.curves[*node.curves], contents.groups.front());
        return true;
    }
    return false;
}

void Writer::addHeld(const pxr::SdfPath& path, std::size_t index, const Contents& contents, bool holds) {
    // whatever the prim does not hold itself is a child marked as part of it
    const Node& node = scene_.nodes[index];
    const auto holder = [this, &path](const std::string& name, std::string_view fallback) {
        return path.AppendChild(pxr::TfToken(childName(path, name, fallback)));
    };
    std::vector<std::string> extra;
    if (contents.mesh && !holds) {
        addMeshPrim(holder(scene_.meshes[*node.mesh].name, "mesh"), *node.mesh, true);
    }
    if (contents.camera && contents.mesh) {
        const pxr::SdfPath at = holder(scene_.cameras[*node.camera].name, "camera");
        addCamera(at, *node.camera, index);
        markHolder(stage_->GetPrimAtPath(at));
        extra.emplace_back("a camera");
    }
    const bool before = contents.mesh || contents.camera;
    if (contents.light && before) {
        const pxr::SdfPath at = holder(scene_.lights[*node.light].name, "light");
        addLight(at, *node.light, index);
        markHolder(stage_->GetPrimAtPath(at));
        extra.emplace_back("a light");
    }
    const bool other = before || contents.light;
    if (contents.curves && (other || contents.groups.size() > 1 || parents_[index])) {
        for (const CurveGroup& group : contents.groups) {
            const pxr::SdfPath at = holder(scene_.curves[*node.curves].name, "curves");
            addCurvesPrim(at, scene_.curves[*node.curves], group);
            markHolder(stage_->GetPrimAtPath(at));
        }
        if (other) {
            extra.emplace_back("curves");
        }
    }
    for (const std::string& what : extra) {
        notes_.push_back("node " + node.name + " holds " + what + " beside another, which reads back as a node of its own beneath it");
    }
}

void Writer::noteMissingKeys(std::size_t index, const Contents& contents) {
    for (const Channel& channel : scene_.channels) {
        const bool lens = channel.path == Channel::Path::Yfov || channel.path == Channel::Path::Magnification || channel.path == Channel::Path::Clipping;
        const bool emission = channel.path == Channel::Path::Colour || channel.path == Channel::Path::Intensity || channel.path == Channel::Path::Cone;
        if (channel.node == index && ((lens && !contents.camera) || (emission && !contents.light))) {
            notes_.push_back("node " + scene_.nodes[index].name + " is keyed on a camera or light it does not have, and the keys are left out");
        }
    }
}

void Writer::markHolder(const pxr::UsdPrim& prim) {
    prim.SetCustomDataByKey(pxr::TfToken(std::string(HOLDS_PARENT)), pxr::VtValue(true));
}

const Channel* Writer::channelOf(std::size_t node, Channel::Path path) const {
    const auto found = std::ranges::find_if(scene_.channels, [node, path](const Channel& channel) {
        return channel.node == node && channel.path == path && !channel.times.empty() && channel.values.size() >= channel.times.size();
    });
    return found == scene_.channels.end() ? nullptr : &*found;
}

void Writer::place(const pxr::UsdGeomXformable& xformable, std::size_t node) {
    const Node& source = scene_.nodes[node];
    const pxr::UsdGeomXformOp translate = xformable.AddTranslateOp(pxr::UsdGeomXformOp::PrecisionDouble);
    const pxr::UsdGeomXformOp rotate = xformable.AddXformOp(Rotation::operationOf(source.order), pxr::UsdGeomXformOp::PrecisionFloat);
    const pxr::UsdGeomXformOp scale = xformable.AddScaleOp(pxr::UsdGeomXformOp::PrecisionFloat);
    const std::vector<double> codes = frames();
    const auto secondsOf = [this](double code) { return static_cast<float>(code / rate_); };

    if (const Channel* moved = channelOf(node, Channel::Path::Translation)) {
        for (const double code : codes) {
            const glm::vec4 value = sample(*moved, secondsOf(code));
            translate.Set(pxr::GfVec3d(value.x, value.y, value.z), pxr::UsdTimeCode(code));
        }
    } else {
        const glm::vec3& position = source.placement.position;
        translate.Set(pxr::GfVec3d(position.x, position.y, position.z));
    }
    if (const Channel* turned = channelOf(node, Channel::Path::Rotation)) {
        std::optional<glm::vec3> before;
        for (const double code : codes) {
            const glm::quat rotation = glm::normalize(quaternionOf(sample(*turned, secondsOf(code))));
            const glm::vec3 angles = before ? Rotation::anglesNear(rotation, source.order, *before) : Rotation::anglesOf(rotation, source.order);
            rotate.Set(degreesOf(angles), pxr::UsdTimeCode(code));
            before = angles;
        }
    } else {
        rotate.Set(degreesOf(Rotation::anglesOf(glm::normalize(source.placement.rotation), source.order)));
    }
    if (const Channel* scaled = channelOf(node, Channel::Path::Scale)) {
        for (const double code : codes) {
            const glm::vec4 value = sample(*scaled, secondsOf(code));
            scale.Set(pxr::GfVec3f(value.x, value.y, value.z), pxr::UsdTimeCode(code));
        }
    } else {
        scale.Set(toUsd(source.placement.scale));
    }
}

void Writer::show(const pxr::UsdPrim& prim, const Node& node) {
    const pxr::UsdGeomImageable imageable(prim);
    if (!node.visible) {
        imageable.CreateVisibilityAttr().Set(pxr::UsdGeomTokens->invisible);
    } else if (!node.renders) {
        imageable.CreatePurposeAttr().Set(pxr::UsdGeomTokens->guide);
    }
}

void Writer::addMeshPrim(const pxr::SdfPath& path, std::size_t mesh, bool holder) {
    if (!prototypes_[mesh].IsEmpty()) {
        const pxr::UsdPrim instance = pxr::UsdGeomXform::Define(stage_, path).GetPrim();
        instance.GetReferences().AddInternalReference(prototypes_[mesh]);
        instance.SetInstanceable(true);
        if (holder) {
            markHolder(instance);
        }
        return;
    }
    const pxr::UsdGeomMesh prim = pxr::UsdGeomMesh::Define(stage_, path);
    fillMesh(prim, scene_.meshes[mesh]);
    if (holder) {
        markHolder(prim.GetPrim());
    }
}

void Writer::fillMesh(const pxr::UsdGeomMesh& prim, const Mesh& mesh) {
    pxr::VtVec3fArray points;
    points.reserve(mesh.points.size());
    for (const glm::vec3& point : mesh.points) {
        points.push_back(toUsd(point));
    }
    pxr::VtIntArray counts;
    for (const std::uint32_t count : mesh.counts) {
        counts.push_back(static_cast<int>(count));
    }
    pxr::VtIntArray indices;
    for (const std::uint32_t index : mesh.indices) {
        indices.push_back(static_cast<int>(index));
    }
    prim.CreatePointsAttr().Set(points);
    prim.CreateFaceVertexCountsAttr().Set(counts);
    prim.CreateFaceVertexIndicesAttr().Set(indices);
    prim.CreateSubdivisionSchemeAttr().Set(pxr::UsdGeomTokens->none);
    pxr::VtVec3fArray extent;
    if (pxr::UsdGeomPointBased::ComputeExtent(points, &extent)) {
        prim.CreateExtentAttr().Set(extent);
    }
    addPrimvars(prim, mesh);
    addCreases(prim, mesh);
}

template <typename T>
bool Writer::fits(const Mesh& mesh, const mesh::Attribute<T>& attribute) {
    if (attribute.values.size() == partsOf(mesh, attribute.domain)) {
        return true;
    }
    notes_.push_back("mesh " + mesh.name + " has " + attribute.name + " whose values do not match its parts, and it is left out");
    return false;
}

std::string Writer::primvarName(const std::string& name, std::set<std::string>* taken) {
    const std::string base = identifierOf(name, "primvar");
    std::string chosen = base;
    for (std::size_t suffix = 1; taken->contains(chosen); suffix++) {
        chosen = base + "_" + std::to_string(suffix);
    }
    taken->insert(chosen);
    return chosen;
}

void Writer::addPrimvars(const pxr::UsdGeomMesh& prim, const Mesh& mesh) {
    const pxr::UsdGeomPrimvarsAPI primvars(prim.GetPrim());
    // the names USD gives a meaning are kept for the attributes that have it
    std::set<std::string> taken{ "normals", "st", "displayColor", "displayOpacity" };
    if (mesh.normals && fits(mesh, *mesh.normals)) {
        addNormals(prim, mesh);
    }
    for (std::size_t set = 0; set < mesh.uvs.size(); set++) {
        if (fits(mesh, mesh.uvs[set])) {
            const std::string name = set == 0 ? "st" : primvarName(mesh.uvs[set].name, &taken);
            addPrimvar<glm::vec2, pxr::GfVec2f>(primvars, name, mesh.uvs[set], pxr::SdfValueTypeNames->TexCoord2fArray, vector2);
        }
    }
    addColours(primvars, mesh, &taken);
    addOthers(primvars, mesh, &taken);
}

void Writer::addNormals(const pxr::UsdGeomMesh& prim, const Mesh& mesh) {
    const mesh::Attribute<glm::vec3>& normals = *mesh.normals;
    mesh::Domain domain = normals.domain;
    std::vector<glm::vec3> values = normals.values;
    if (domain == mesh::Domain::Corner) {
        if (std::optional<std::vector<glm::vec3>> points = onPoints(mesh, values)) {
            domain = mesh::Domain::Point;
            values = std::move(*points);
        }
    }
    pxr::VtVec3fArray written;
    for (const glm::vec3& normal : values) {
        written.push_back(toUsd(normal));
    }
    prim.CreateNormalsAttr().Set(written);
    // the setter is not const, though it changes the stage and not the schema object
    pxr::UsdGeomMesh(prim).SetNormalsInterpolation(interpolationOf(domain));
}

void Writer::addColours(const pxr::UsdGeomPrimvarsAPI& primvars, const Mesh& mesh, std::set<std::string>* taken) {
    for (std::size_t set = 0; set < mesh.colors.size(); set++) {
        const mesh::Attribute<glm::vec4>& colour = mesh.colors[set];
        if (!fits(mesh, colour)) {
            continue;
        }
        if (set > 0) {
            addPrimvar<glm::vec4, pxr::GfVec4f>(primvars, primvarName(colour.name, taken), colour, pxr::SdfValueTypeNames->Color4fArray, vector4);
            continue;
        }
        // displayColor holds no alpha, so displayOpacity holds it, where any is not opaque
        addPrimvar<glm::vec4, pxr::GfVec3f>(primvars, "displayColor", colour, pxr::SdfValueTypeNames->Color3fArray,
            [](const glm::vec4& value) { return pxr::GfVec3f(value.x, value.y, value.z); });
        const bool clear = std::ranges::any_of(colour.values, [](const glm::vec4& value) { return value.w != 1.0F; });
        if (clear) {
            addPrimvar<glm::vec4, float>(primvars, "displayOpacity", colour, pxr::SdfValueTypeNames->FloatArray,
                [](const glm::vec4& value) { return value.w; });
        }
    }
}

void Writer::addOthers(const pxr::UsdGeomPrimvarsAPI& primvars, const Mesh& mesh, std::set<std::string>* taken) {
    for (const mesh::AnyAttribute& other : mesh.others) {
        std::visit(
            [this, &primvars, &mesh, taken](const auto& attribute) {
                using T = std::decay_t<decltype(attribute.values)>::value_type;
                if (!this->fits(mesh, attribute)) {
                    return;
                }
                const std::string name = primvarName(attribute.name, taken);
                if constexpr (std::is_same_v<T, bool>) {
                    addPrimvar<T, bool>(primvars, name, attribute, pxr::SdfValueTypeNames->BoolArray, [](bool value) { return value; });
                } else if constexpr (std::is_same_v<T, std::int32_t>) {
                    addPrimvar<T, int>(primvars, name, attribute, pxr::SdfValueTypeNames->IntArray, [](std::int32_t value) { return value; });
                } else if constexpr (std::is_same_v<T, float>) {
                    addPrimvar<T, float>(primvars, name, attribute, pxr::SdfValueTypeNames->FloatArray, [](float value) { return value; });
                } else if constexpr (std::is_same_v<T, glm::vec2>) {
                    addPrimvar<T, pxr::GfVec2f>(primvars, name, attribute, pxr::SdfValueTypeNames->Float2Array, vector2);
                } else if constexpr (std::is_same_v<T, glm::vec3>) {
                    addPrimvar<T, pxr::GfVec3f>(primvars, name, attribute, pxr::SdfValueTypeNames->Float3Array, toUsd);
                } else {
                    addPrimvar<T, pxr::GfVec4f>(primvars, name, attribute, pxr::SdfValueTypeNames->Float4Array, vector4);
                }
            },
            other);
    }
}

template <typename T, typename Usd, typename Convert>
void Writer::addPrimvar(const pxr::UsdGeomPrimvarsAPI& primvars, const std::string& name, const mesh::Attribute<T>& attribute,
    const pxr::SdfValueTypeName& type, Convert convert) {
    const pxr::UsdGeomPrimvar primvar = primvars.CreatePrimvar(pxr::TfToken(name), type, interpolationOf(attribute.domain));
    pxr::VtArray<Usd> values;
    if (attribute.domain != mesh::Domain::Corner) {
        for (const T& value : attribute.values) {
            values.push_back(convert(value));
        }
        primvar.Set(values);
        return;
    }
    std::map<std::array<float, 4>, int> seen;
    pxr::VtIntArray indices;
    for (const T& value : attribute.values) {
        const auto [at, added] = seen.try_emplace(keyOf(value), static_cast<int>(values.size()));
        if (added) {
            values.push_back(convert(value));
        }
        indices.push_back(at->second);
    }
    primvar.Set(values);
    primvar.SetIndices(indices);
}

void Writer::addCreases(const pxr::UsdGeomMesh& prim, const Mesh& mesh) {
    if (!mesh.creases.empty()) {
        pxr::VtIntArray indices;
        pxr::VtIntArray lengths;
        pxr::VtFloatArray sharpnesses;
        for (const mesh::Crease& crease : mesh.creases) {
            indices.push_back(static_cast<int>(crease.from));
            indices.push_back(static_cast<int>(crease.to));
            lengths.push_back(2);
            sharpnesses.push_back(crease.sharpness);
        }
        prim.CreateCreaseIndicesAttr().Set(indices);
        prim.CreateCreaseLengthsAttr().Set(lengths);
        prim.CreateCreaseSharpnessesAttr().Set(sharpnesses);
    }
    if (!mesh.pointCreases.empty()) {
        pxr::VtIntArray corners;
        pxr::VtFloatArray sharpnesses;
        for (const mesh::PointCrease& crease : mesh.pointCreases) {
            corners.push_back(static_cast<int>(crease.point));
            sharpnesses.push_back(crease.sharpness);
        }
        prim.CreateCornerIndicesAttr().Set(corners);
        prim.CreateCornerSharpnessesAttr().Set(sharpnesses);
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void Writer::addCamera(const pxr::SdfPath& path, std::size_t camera, std::size_t node) {
    const Camera& source = scene_.cameras[camera];
    const pxr::UsdGeomCamera prim = pxr::UsdGeomCamera::Define(stage_, path);
    const bool flat = source.projection == Camera::Projection::Orthographic;
    // a camera with no far plane has one infinitely far away
    const auto clippingOf = [](const glm::vec2& clipping) {
        return pxr::GfVec2f(clipping.x, clipping.y > 0.0F ? clipping.y : std::numeric_limits<float>::infinity());
    };
    // an angle of view of nothing would need an infinite focal length, so the narrowest is kept
    static constexpr float NARROWEST = 1.0e-4F;
    const auto focalOf = [](float yfov) { return static_cast<float>(APERTURE / 2.0 / std::tan(std::max(yfov, NARROWEST) / 2.0F)); };
    const auto apertureOf = [](float half) { return static_cast<float>(half * 2.0 / APERTURE_UNIT); };

    prim.CreateProjectionAttr().Set(flat ? pxr::UsdGeomTokens->orthographic : pxr::UsdGeomTokens->perspective);
    prim.CreateClippingRangeAttr().Set(clippingOf(source.clipping));
    if (flat) {
        prim.CreateHorizontalApertureAttr().Set(apertureOf(source.magnification.x));
        prim.CreateVerticalApertureAttr().Set(apertureOf(source.magnification.y));
    } else {
        const double aspect = source.aspect > 0.0F ? source.aspect : FILM_ASPECT;
        prim.CreateHorizontalApertureAttr().Set(static_cast<float>(APERTURE * aspect));
        prim.CreateVerticalApertureAttr().Set(static_cast<float>(APERTURE));
        prim.CreateFocalLengthAttr().Set(focalOf(source.yfov));
    }

    const std::vector<double> codes = frames();
    for (const Channel& channel : scene_.channels) {
        if (channel.node != node || channel.times.empty() || channel.values.size() < channel.times.size()) {
            continue;
        }
        for (const double code : codes) {
            const glm::vec4 value = sample(channel, static_cast<float>(code / rate_));
            const pxr::UsdTimeCode time(code);
            if (channel.path == Channel::Path::Yfov && !flat) {
                prim.GetFocalLengthAttr().Set(focalOf(value.x), time);
            } else if (channel.path == Channel::Path::Magnification && flat) {
                prim.GetHorizontalApertureAttr().Set(apertureOf(value.x), time);
                prim.GetVerticalApertureAttr().Set(apertureOf(value.y), time);
            } else if (channel.path == Channel::Path::Clipping) {
                prim.GetClippingRangeAttr().Set(clippingOf(glm::vec2(value)), time);
            }
        }
        if ((channel.path == Channel::Path::Yfov && flat) || (channel.path == Channel::Path::Magnification && !flat)) {
            notes_.push_back("camera " + source.name + " is keyed on a lens it does not have, and the keys are left out");
        }
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void Writer::addLight(const pxr::SdfPath& path, std::size_t light, std::size_t node) {
    const Light& source = scene_.lights[light];
    pxr::UsdLuxLightAPI api;
    float factor = 1.0F;
    std::optional<pxr::UsdLuxShapingAPI> shaping;
    if (source.type == Light::Type::Distant) {
        // a distant light of no angle gives its intensity as the irradiance it lights a facing
        // plane with. At UsdLux's angle of half a degree, unnormalized, it would be a radiance
        // over the sun's disc, and light almost nothing
        const pxr::UsdLuxDistantLight distant = pxr::UsdLuxDistantLight::Define(stage_, path);
        distant.CreateAngleAttr().Set(0.0F);
        api = pxr::UsdLuxLightAPI(distant.GetPrim());
    } else {
        const pxr::UsdLuxSphereLight sphere = pxr::UsdLuxSphereLight::Define(stage_, path);
        sphere.CreateRadiusAttr().Set(0.0F);
        sphere.CreateTreatAsPointAttr().Set(true);
        api = pxr::UsdLuxLightAPI(sphere.GetPrim());
        factor = SPHERE_RADIANCE;
        if (source.type == Light::Type::Spot) {
            shaping = pxr::UsdLuxShapingAPI::Apply(sphere.GetPrim());
        }
    }
    const auto softnessOf = [](float outer, float inner) { return outer > 0.0F ? std::clamp(1.0F - (inner / outer), 0.0F, 1.0F) : 0.0F; };
    api.CreateColorAttr().Set(toUsd(source.colour));
    api.CreateIntensityAttr().Set(source.intensity * factor);
    if (shaping) {
        shaping->CreateShapingConeAngleAttr().Set(glm::degrees(source.outerCone));
        shaping->CreateShapingConeSoftnessAttr().Set(softnessOf(source.outerCone, source.innerCone));
    }

    const std::vector<double> codes = frames();
    for (const Channel& channel : scene_.channels) {
        if (channel.node != node || channel.times.empty() || channel.values.size() < channel.times.size()) {
            continue;
        }
        if (channel.path == Channel::Path::Cone && !shaping) {
            notes_.push_back("light " + source.name + " is keyed on a cone it does not have, and the keys are left out");
            continue;
        }
        for (const double code : codes) {
            const glm::vec4 value = sample(channel, static_cast<float>(code / rate_));
            const pxr::UsdTimeCode time(code);
            if (channel.path == Channel::Path::Colour) {
                api.GetColorAttr().Set(toUsd(glm::vec3(value)), time);
            } else if (channel.path == Channel::Path::Intensity) {
                api.GetIntensityAttr().Set(value.x * factor, time);
            } else if (channel.path == Channel::Path::Cone && shaping) {
                shaping->GetShapingConeAngleAttr().Set(glm::degrees(value.x), time);
                shaping->GetShapingConeSoftnessAttr().Set(softnessOf(value.x, value.y), time);
            }
        }
    }
}

std::vector<Writer::CurveGroup> Writer::groupsOf(const Curves& curves) {
    std::map<Form, std::vector<std::size_t>> basis;
    std::vector<std::size_t> nurbs;
    std::size_t dropped = 0;
    for (std::size_t index = 0; index < curves.curves.size(); index++) {
        const v3d::curve::Curve& curve = curves.curves[index];
        const pxr::TfToken wrap = curve.closed ? pxr::UsdGeomTokens->periodic : pxr::UsdGeomTokens->nonperiodic;
        if (std::holds_alternative<v3d::curve::Poly>(curve.shape)) {
            basis[{ pxr::UsdGeomTokens->linear, pxr::UsdGeomTokens->bezier, wrap }].push_back(index);
        } else if (std::holds_alternative<v3d::curve::Bezier>(curve.shape)) {
            basis[{ pxr::UsdGeomTokens->cubic, pxr::UsdGeomTokens->bezier, wrap }].push_back(index);
        } else if (std::holds_alternative<v3d::curve::CatmullRom>(curve.shape)) {
            // an open Catmull-Rom curve starts and ends on its end points, which USD calls pinned
            const pxr::TfToken ends = curve.closed ? pxr::UsdGeomTokens->periodic : pxr::UsdGeomTokens->pinned;
            basis[{ pxr::UsdGeomTokens->cubic, pxr::UsdGeomTokens->catmullRom, ends }].push_back(index);
        } else {
            const auto& spline = std::get<v3d::curve::Nurbs>(curve.shape);
            if (!curve.closed) {
                nurbs.push_back(index);
            } else if (spline.order == v3d::curve::Nurbs::CUBIC && spline.weights.empty()) {
                basis[{ pxr::UsdGeomTokens->cubic, pxr::UsdGeomTokens->bspline, wrap }].push_back(index);
            } else {
                dropped++;
            }
        }
    }
    if (dropped > 0) {
        notes_.push_back(std::to_string(dropped) + " of the curves of " + curves.name +
            " are closed NURBS curves that are not uniform cubic B-splines, which USD cannot hold, and are left out");
    }
    std::vector<CurveGroup> groups;
    groups.reserve(basis.size() + 1);
    for (auto& [form, members] : basis) {
        groups.push_back({ .form = form, .curves = std::move(members) });
    }
    if (!nurbs.empty()) {
        groups.push_back({ .form = std::nullopt, .curves = std::move(nurbs) });
    }
    return groups;
}

void Writer::addCurvesPrim(const pxr::SdfPath& path, const Curves& curves, const CurveGroup& group) {
    if (!group.form) {
        addNurbsPrim(path, curves, group);
        return;
    }
    pxr::VtVec3fArray points;
    pxr::VtIntArray counts;
    for (const std::size_t index : group.curves) {
        const std::vector<glm::vec3> run = basisPointsOf(curves.curves[index]);
        for (const glm::vec3& point : run) {
            points.push_back(toUsd(point));
        }
        counts.push_back(static_cast<int>(run.size()));
    }
    const pxr::UsdGeomBasisCurves prim = pxr::UsdGeomBasisCurves::Define(stage_, path);
    prim.CreateTypeAttr().Set(group.form->type);
    prim.CreateBasisAttr().Set(group.form->basis);
    prim.CreateWrapAttr().Set(group.form->wrap);
    finishCurves(prim, points, counts, curves.width);
}

std::vector<glm::vec3> Writer::basisPointsOf(const v3d::curve::Curve& curve) {
    if (const auto* poly = std::get_if<v3d::curve::Poly>(&curve.shape)) {
        return poly->points;
    }
    if (const auto* catmullRom = std::get_if<v3d::curve::CatmullRom>(&curve.shape)) {
        return catmullRom->points;
    }
    if (const auto* spline = std::get_if<v3d::curve::Nurbs>(&curve.shape)) {
        return spline->points;
    }
    // a point on the curve, its right handle and the next point's left handle, and on round; a
    // closed curve's last handles lead back to its first point
    const auto& bezier = std::get<v3d::curve::Bezier>(curve.shape);
    const std::size_t count = bezier.points.size();
    std::vector<glm::vec3> run;
    run.reserve(count * BEZIER_STEP);
    for (std::size_t at = 0; at < count; at++) {
        run.push_back(bezier.points[at].position);
        if (curve.closed || at + 1 < count) {
            run.push_back(bezier.points[at].right);
            run.push_back(bezier.points[(at + 1) % count].left);
        }
    }
    return run;
}

void Writer::addNurbsPrim(const pxr::SdfPath& path, const Curves& curves, const CurveGroup& group) {
    pxr::VtVec3fArray points;
    pxr::VtIntArray counts;
    pxr::VtIntArray orders;
    pxr::VtDoubleArray knots;
    pxr::VtDoubleArray weights;
    const bool weighted = std::ranges::any_of(group.curves, [&curves](std::size_t index) {
        return !std::get<v3d::curve::Nurbs>(curves.curves[index].shape).weights.empty();
    });
    for (const std::size_t index : group.curves) {
        const auto& spline = std::get<v3d::curve::Nurbs>(curves.curves[index].shape);
        for (const glm::vec3& point : spline.points) {
            points.push_back(toUsd(point));
        }
        counts.push_back(static_cast<int>(spline.points.size()));
        orders.push_back(static_cast<int>(spline.order));
        if (spline.knots.empty()) {
            const std::vector<double> clamped = clampedKnots(spline.points.size(), spline.order);
            knots.insert(knots.end(), clamped.begin(), clamped.end());
        } else {
            knots.insert(knots.end(), spline.knots.begin(), spline.knots.end());
        }
        for (std::size_t point = 0; weighted && point < spline.points.size(); point++) {
            weights.push_back(spline.weights.empty() ? 1.0 : spline.weights[point]);
        }
    }
    const pxr::UsdGeomNurbsCurves prim = pxr::UsdGeomNurbsCurves::Define(stage_, path);
    prim.CreateOrderAttr().Set(orders);
    prim.CreateKnotsAttr().Set(knots);
    if (weighted) {
        prim.CreatePointWeightsAttr().Set(weights);
    }
    finishCurves(prim, points, counts, curves.width);
}

void Writer::finishCurves(pxr::UsdGeomCurves prim, const pxr::VtVec3fArray& points, const pxr::VtIntArray& counts, float width) {
    prim.CreatePointsAttr().Set(points);
    prim.CreateCurveVertexCountsAttr().Set(counts);
    pxr::VtFloatArray widths;
    if (width > 0.0F) {
        widths.push_back(width);
        prim.CreateWidthsAttr().Set(widths);
        prim.SetWidthsInterpolation(pxr::UsdGeomTokens->constant);
    }
    pxr::VtVec3fArray extent;
    if (pxr::UsdGeomCurves::ComputeExtent(points, widths, &extent)) {
        prim.CreateExtentAttr().Set(extent);
    }
}

};  // namespace v3d::interchange::usd::internal
