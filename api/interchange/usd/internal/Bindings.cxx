/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bindings.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Scene.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/references.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/scope.h>
#include <pxr/usd/usdGeom/subset.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "Looks.h"
#include "Marks.h"

namespace v3d::interchange::usd::internal {

namespace {

/** A scope of materials beneath a prototype, whose name no other prim there has. **/
pxr::SdfPath scopeIn(const pxr::UsdStagePtr& stage, const pxr::SdfPath& prototype) {
    pxr::SdfPath path = prototype.AppendChild(pxr::TfToken(MATERIALS));
    for (int suffix = 1; stage->GetPrimAtPath(path); suffix++) {
        path = prototype.AppendChild(pxr::TfToken(std::string(MATERIALS) + "_" + std::to_string(suffix)));
    }
    pxr::UsdGeomScope::Define(stage, path);
    return path;
}

};  // namespace

Bindings::Bindings(const Scene& scene, const Looks& looks) : scene_(scene), looks_(looks) {
}

std::optional<std::size_t> Bindings::wornBy(const Mesh& mesh, std::size_t face) const {
    const std::int32_t slot = face < mesh.faceSlots.size() ? mesh.faceSlots[face] : Mesh::NO_SLOT;
    if (slot < 0 || static_cast<std::size_t>(slot) >= mesh.slots.size()) {
        return std::nullopt;
    }
    const std::optional<std::size_t>& material = mesh.slots[static_cast<std::size_t>(slot)].material;
    return material && *material < scene_.materials.size() ? material : std::nullopt;
}

std::optional<std::size_t> Bindings::wholeOf(const Mesh& mesh) const {
    const std::optional<std::size_t> first = mesh.counts.empty() ? std::nullopt : wornBy(mesh, 0);
    for (std::size_t face = 1; first && face < mesh.counts.size(); face++) {
        if (wornBy(mesh, face) != first) {
            return std::nullopt;
        }
    }
    return first;
}

void Bindings::bindTo(const pxr::UsdPrim& prim, const pxr::SdfPath& material) {
    pxr::UsdShadeMaterialBindingAPI::Apply(prim).Bind(pxr::UsdShadeMaterial(prim.GetStage()->GetPrimAtPath(material)));
}

void Bindings::bindInstance(const pxr::UsdPrim& instance, const Mesh& mesh) const {
    if (const std::optional<std::size_t> whole = wholeOf(mesh)) {
        bindTo(instance, looks_.pathOf(*whole));
    }
}

void Bindings::bind(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const pxr::SdfPath& prototype) const {
    if (const std::optional<std::size_t> whole = wholeOf(mesh)) {
        if (prototype.IsEmpty()) {
            bindTo(prim.GetPrim(), looks_.pathOf(*whole));
        }
        return;
    }
    Faces faces;
    for (std::size_t face = 0; face < mesh.counts.size(); face++) {
        if (const std::optional<std::size_t> material = wornBy(mesh, face)) {
            faces[*material].push_back(static_cast<int>(face));
        }
    }
    if (!faces.empty()) {
        bindFaces(prim, mesh, prototype, std::move(faces));
    }
}

void Bindings::bindFaces(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const pxr::SdfPath& prototype, Faces faces) const {
    const pxr::UsdStagePtr stage = prim.GetPrim().GetStage();
    const pxr::SdfPath scope = prototype.IsEmpty() ? pxr::SdfPath() : scopeIn(stage, prototype);
    pxr::UsdShadeMaterialBindingAPI binding = pxr::UsdShadeMaterialBindingAPI::Apply(prim.GetPrim());
    std::size_t worn = 0;
    for (const mesh::Slot& slot : mesh.slots) {
        const auto found = slot.material ? faces.find(*slot.material) : faces.end();
        if (found == faces.end()) {
            continue;
        }
        pxr::SdfPath path = looks_.pathOf(found->first);
        const pxr::TfToken name = path.GetNameToken();
        if (!scope.IsEmpty()) {
            const pxr::SdfPath within = scope.AppendChild(name);
            pxr::UsdShadeMaterial::Define(stage, within).GetPrim().GetReferences().AddInternalReference(path);
            path = within;
        }
        bindTo(binding.CreateMaterialBindSubset(name, found->second).GetPrim(), path);
        worn += found->second.size();
        faces.erase(found);
    }
    binding.SetMaterialBindSubsetsFamilyType(worn == mesh.counts.size() ? pxr::UsdGeomTokens->partition : pxr::UsdGeomTokens->nonOverlapping);
}

};  // namespace v3d::interchange::usd::internal
