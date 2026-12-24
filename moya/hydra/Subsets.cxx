/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Subsets.h"

#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/geomSubsetSchema.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "prim/Mesh.h"
#include "prim/Placing.h"
#include "prim/Value.h"
#include "Setter.h"

namespace v3d::moya::hydra {

Subsets::Subsets(Setter & setter) : setter_(setter) {
}

void Subsets::read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim) {
    subsets_.erase(path);
    Subset subset { .faces = {}, .bindings = prim::Placing::bindingsOf(prim) };
    const PXR_NS::HdGeomSubsetSchema schema = PXR_NS::HdGeomSubsetSchema::GetFromParent(prim);
    const PXR_NS::TfToken type = prim::valueOf(schema.GetType(), PXR_NS::HdGeomSubsetSchemaTokens->typeFaceSet);
    if (type != PXR_NS::HdGeomSubsetSchemaTokens->typeFaceSet) {
        if (!subset.bindings.empty()) {
            setter_.warn("hdMoya: the geometry subset " + path.GetString() + " is no set of faces, so its material is left out");
        }
        return;
    }
    const PXR_NS::VtIntArray faces = prim::valueOf(schema.GetIndices(), PXR_NS::VtIntArray());
    subset.faces.assign(faces.begin(), faces.end());
    subsets_.emplace(path, std::move(subset));
}

bool Subsets::holds(const PXR_NS::SdfPath & path) const {
    return subsets_.contains(path);
}

bool Subsets::remove(const PXR_NS::SdfPath & path) {
    return subsets_.erase(path) != 0;
}

bool Subsets::removeUnder(const PXR_NS::SdfPath & path) {
    return std::erase_if(subsets_, [&path](const auto & subset) { return subset.first.HasPrefix(path); }) != 0;
}

Subsets::Slotted Subsets::of(const PXR_NS::SdfPath & mesh, const prim::Placing::Bindings & bindings) const {
    Slotted found;
    // the prims under a path follow it in the order of paths
    for (auto subset = subsets_.upper_bound(mesh); subset != subsets_.end() && subset->first.HasPrefix(mesh); ++subset) {
        const bool own = !subset->second.bindings.empty() && subset->second.bindings != bindings;
        if (own && subset->first.GetParentPath() == mesh) {
            found.emplace_back(subset->first, &subset->second);
        }
    }
    return found;
}

std::vector<std::int32_t> Subsets::slots(const PXR_NS::SdfPath & mesh, const prim::Placing::Bindings & bindings, const prim::Mesh::Faces & faces) const {
    const Slotted slotted = of(mesh, bindings);
    if (slotted.empty()) {
        return {};
    }
    std::vector<std::int32_t> given(faces.count, 0);
    std::int32_t slot = 0;
    for (const auto & [path, subset] : slotted) {
        ++slot;
        for (const std::int32_t face : subset->faces) {
            if (face < 0 || static_cast<std::size_t>(face) >= given.size()) {
                setter_.warn("hdMoya: the geometry subset " + path.GetString() + " names a face its mesh has not, which is left out");
                continue;
            }
            std::int32_t & held = given[static_cast<std::size_t>(face)];
            if (held != 0 && held != slot) {
                setter_.warn("hdMoya: the geometry subset " + path.GetString() + " names a face another subset has, which keeps the other's material");
                continue;
            }
            held = slot;
        }
    }
    if (!faces.kept) {
        return given;
    }
    std::vector<std::int32_t> kept;
    kept.reserve(faces.kept->size());
    std::ranges::transform(*faces.kept, std::back_inserter(kept), [&given](std::size_t face) { return given[face]; });
    return kept;
}

};  // namespace v3d::moya::hydra
