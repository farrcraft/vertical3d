/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placing.h"

#include <moya/libmoya/scene/Value.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/imaging/hd/categoriesSchema.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/instancedBySchema.h>
#include <pxr/imaging/hd/materialBindingSchema.h>
#include <pxr/imaging/hd/materialBindingsSchema.h>
#include <pxr/imaging/hd/purposeSchema.h>
#include <pxr/imaging/hd/visibilitySchema.h>
#include <pxr/usd/sdf/path.h>

#include <string>
#include <vector>

#include "Motion.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

Placing Placing::read(const PXR_NS::HdContainerDataSourceHandle & prim, std::vector<std::string> & notes) {
    Placing placing;
    placing.transform = still(scene::Value::matrix(transformOf(prim)));
    placing.visible = valueOf(PXR_NS::HdVisibilitySchema::GetFromParent(prim).GetVisibility(), true);
    placing.purpose = valueOf(PXR_NS::HdPurposeSchema::GetFromParent(prim).GetPurpose(), PXR_NS::TfToken("default"));
    const PXR_NS::HdInstancedBySchema instancedBy = PXR_NS::HdInstancedBySchema::GetFromParent(prim);
    const PXR_NS::VtArray<PXR_NS::SdfPath> instancers = valueOf(instancedBy.GetPaths(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    const PXR_NS::VtArray<PXR_NS::SdfPath> roots = valueOf(instancedBy.GetPrototypeRoots(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    if (!instancers.empty()) {
        placing.instancer = instancers.front();
        placing.prototype = roots.empty() ? PXR_NS::SdfPath() : roots.front();
    }
    placing.bindings = bindingsOf(prim);
    if (PXR_NS::HdCategoriesSchema categories = PXR_NS::HdCategoriesSchema::GetFromParent(prim)) {
        for (const PXR_NS::TfToken & category : categories.GetIncludedCategoryNames()) {
            placing.categories.push_back(category);
        }
    }
    if (instancers.size() > 1) {
        notes.push_back("is placed by " + std::to_string(instancers.size()) + " instancers, so only by " + placing.instancer.GetString());
    }
    return placing;
}

Placing::Bindings Placing::bindingsOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Bindings found;
    const PXR_NS::HdMaterialBindingsSchema bindings = PXR_NS::HdMaterialBindingsSchema::GetFromParent(prim);
    if (bindings) {
        for (const PXR_NS::TfToken & purpose : bindings.GetContainer()->GetNames()) {
            const PXR_NS::SdfPath bound = valueOf(bindings.GetMaterialBinding(purpose).GetPath(), PXR_NS::SdfPath());
            if (!bound.IsEmpty()) {
                found.emplace(purpose.GetString(), bound);
            }
        }
    }
    return found;
}

};  // namespace v3d::moya::hydra::prim
