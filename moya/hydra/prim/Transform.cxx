/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transform.h"

#include <pxr/base/gf/matrix4d.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/xformSchema.h>

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

glm::mat4 transformOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix();
    return matrix ? matrixOf(matrix->GetTypedValue(0.0F)) : glm::mat4 { 1.0F };
}

glm::mat4 matrixOf(const PXR_NS::GfMatrix4d & matrix) {
    // a GfMatrix4d's rows are a glm::mat4's columns: each is where a basis vector goes
    glm::mat4 transform { 1.0F };
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            transform[column][row] = static_cast<float>(matrix[column][row]);
        }
    }
    return transform;
}

};  // namespace v3d::moya::hydra::prim
