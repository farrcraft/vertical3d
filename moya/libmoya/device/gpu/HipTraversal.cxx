/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/HipTraversal.h>

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Slot.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/internal/HipLayout.h>
#include <moya/libmoya/device/gpu/internal/HipLayouts.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <cstdint>
#include <memory>
#include <span>

namespace v3d::moya::device::gpu {

HipTraversal::HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes) : HipTraversal(device, prototypes, nullptr, {}) {
}

HipTraversal::HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes, const HipTraversal * earlier, std::span<const std::uint32_t> rebuilt) {
    // an earlier traversal holds its layout and hierarchies only when it was HIP RT's
    if (earlier != nullptr && !earlier->hierarchies_) {
        earlier = nullptr;
    }
    primitives_.emplace(device, prototypes);
    layout_ = std::make_unique<internal::HipLayout>(
        internal::HipLayouts::layout(prototypes, primitives_->view().points.data, earlier != nullptr ? earlier->layout_.get() : nullptr, rebuilt));
    const internal::HipLayout & layout = *layout_;
    scenes_ = uploaded(device, layout.scenes);
    slots_ = uploaded(device, layout.slots);
    hip::Traversal traversal { .scenes = view<std::uint32_t>(*scenes_),
        .slots = view<hip::Slot>(*slots_),
        .primitives = primitives_->view(),
        .open = prototypes.open,
        .close = prototypes.close };
    if (layout.placed) {
        hierarchies_ = device.build(layout.input, earlier != nullptr ? earlier->hierarchies_.get() : nullptr);
        traversal.scene = hierarchies_->scene();
        traversal.functions = hierarchies_->functions();
        traversal.root = static_cast<std::uint32_t>(layout.scenes.size() - 1U);
    }
    hierarchy_ = traversal;
    for (hip::HierarchiesInput::Geometry & geometry : layout_->input.geometries) {
        geometry.boxes = {};
    }
}

HipTraversal::HipTraversal(const kernel::geometry::BruteForce & bruteForce) : bruteForce_(bruteForce) {
}

HipTraversal::~HipTraversal() = default;

std::uint32_t HipTraversal::builtGeometries() const {
    return hierarchies_ ? hierarchies_->builtGeometries() : 0U;
}

std::uint32_t HipTraversal::builtScenes() const {
    return hierarchies_ ? hierarchies_->builtScenes() : 0U;
}

};  // namespace v3d::moya::device::gpu
