/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/CudaTraversal.h>

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/device/gpu/CudaLayout.h>
#include <moya/libmoya/device/gpu/CudaLayouts.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::device::gpu {

CudaTraversal::CudaTraversal(CudaDevice & device, const geometry::Prototypes & prototypes, const CudaTraversal * earlier,
    std::span<const std::uint32_t> rebuilt) {
    // an earlier traversal holds its layout and structures only when it was OptiX's
    if (earlier != nullptr && !earlier->built_) {
        earlier = nullptr;
    }
    primitives_.emplace(device, prototypes);
    layout_ = std::make_unique<CudaLayout>(CudaLayouts::layout(prototypes, primitives_->view().points.data, device.building(),
        earlier != nullptr ? earlier->layout_.get() : nullptr, rebuilt));
    CudaLayout & layout = *layout_;
    placings_ = uploaded(device, layout.placings);
    moving_ = uploaded(device, layout.moving);
    CudaLayouts::place(layout, view<glm::vec3>(*moving_).data);
    cuda::DeviceTraversal traversal { .placings = view<cuda::Placing>(*placings_),
        .primitives = primitives_->view(),
        .open = prototypes.open,
        .close = prototypes.close };
    if (layout.placed) {
        built_ = device.build(layout.input, earlier != nullptr ? earlier->built_.get() : nullptr);
        traversal.handle = built_->handle();
    }
    structures_ = traversal;
    // a later layout reads what was built, not the boxes or points it was built from
    layout.moving = std::vector<glm::vec3>();
    for (cuda::StructuresInput::Geometry & geometry : layout.input.geometries) {
        geometry.boxed = {};
        geometry.points = {};
    }
}

CudaTraversal::CudaTraversal(const kernel::geometry::BruteForce & bruteForce) : bruteForce_(bruteForce) {
}

CudaTraversal::~CudaTraversal() = default;

std::uint32_t CudaTraversal::builtGeometries() const {
    return built_ ? built_->builtGeometries() : 0U;
}

std::uint32_t CudaTraversal::updatedGeometries() const {
    return built_ ? built_->updatedGeometries() : 0U;
}

std::uint32_t CudaTraversal::builtScenes() const {
    return built_ ? built_->builtScenes() : 0U;
}

};  // namespace v3d::moya::device::gpu
