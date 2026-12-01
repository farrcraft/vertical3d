/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/HipTraversal.h>

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/hip/Slot.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/HipDevice.h>
#include <moya/libmoya/device/internal/HipLayout.h>
#include <moya/libmoya/device/internal/HipLayouts.h>
#include <moya/libmoya/geometry/Prototypes.h>

#include <cstdint>

namespace v3d::moya::device {

HipTraversal::HipTraversal(HipDevice & device, const geometry::Prototypes & prototypes) {
    primitives_.emplace(device, prototypes);
    const internal::HipLayout layout = internal::HipLayouts::layout(prototypes, primitives_->view().points.data);
    scenes_ = uploaded(device, layout.scenes);
    slots_ = uploaded(device, layout.slots);
    hip::Traversal traversal { .scenes = view<std::uint32_t>(*scenes_),
        .slots = view<hip::Slot>(*slots_),
        .primitives = primitives_->view(),
        .open = prototypes.open,
        .close = prototypes.close };
    if (layout.placed) {
        hierarchies_ = device.build(layout.input);
        traversal.scene = hierarchies_->scene();
        traversal.functions = hierarchies_->functions();
        traversal.root = static_cast<std::uint32_t>(layout.scenes.size() - 1U);
    }
    hierarchy_ = traversal;
}

};  // namespace v3d::moya::device
