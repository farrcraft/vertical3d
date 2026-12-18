/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Volume.h"

#include <moya/libmoya/scene/Value.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/volumeFieldBindingSchema.h>
#include <pxr/imaging/hd/volumeFieldSchema.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/path.h>

#include <string>
#include <utility>

#include "Placing.h"
#include "Primvar.h"
#include "Shape.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

Shape volumeOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Shape shape;
    shape.placing = Placing::read(prim, shape.notes);
    Shape::Part part { .suffix = {}, .kind = "volume", .parameters = {}, .primvars = Primvar::readAll(prim, 0.0F, shape.notes) };
    const PXR_NS::HdVolumeFieldBindingSchema bindings = PXR_NS::HdVolumeFieldBindingSchema::GetFromParent(prim);
    if (bindings) {
        for (const PXR_NS::TfToken & name : bindings.GetVolumeFieldBindingNames()) {
            const PXR_NS::HdPathDataSourceHandle path = bindings.GetVolumeFieldBinding(name);
            const PXR_NS::SdfPath field = path ? path->GetTypedValue(0.0F) : PXR_NS::SdfPath();
            if (field.IsEmpty()) {
                shape.notes.push_back("binds the field " + name.GetString() + " to no prim, so it is left out");
                continue;
            }
            part.fields.emplace_back(name.GetString(), field);
        }
    }
    shape.parts.push_back(std::move(part));
    return shape;
}

Field Field::read(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Field field;
    const PXR_NS::HdVolumeFieldSchema schema = PXR_NS::HdVolumeFieldSchema::GetFromParent(prim);
    const PXR_NS::SdfAssetPath file = valueOf(schema.GetFilePath(), PXR_NS::SdfAssetPath());
    const PXR_NS::TfToken grid = valueOf(schema.GetFieldName(), PXR_NS::TfToken());
    field.parameters.emplace_back("filePath", scene::Value::string(fileOf(file)));
    field.parameters.emplace_back("fieldName", scene::Value::string(grid.GetString()));
    if (const int index = valueOf(schema.GetFieldIndex(), 0); index > 0) {
        field.notes.push_back("chooses the grid " + std::to_string(index) + " of those named " + grid.GetString() + ", where moya reads the first");
    }
    return field;
}

};  // namespace v3d::moya::hydra::prim
