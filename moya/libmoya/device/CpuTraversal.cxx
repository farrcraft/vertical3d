/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuTraversal.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Key.h>

#include <cstdint>

namespace v3d::moya::device {

CpuTraversal::CpuTraversal(Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) {
    primitives_.emplace(device, prototypes);
    nodes_ = uploaded(device, assembly.nodes);
    motionNodes_ = uploaded(device, assembly.motionNodes);
    references_ = uploaded(device, assembly.references);
    keys_ = uploaded(device, assembly.keys);
    instances_ = uploaded(device, assembly.instances);
    hierarchy_ = cpu::Traversal { .nodes = view<cpu::Node>(*nodes_),
        .motionNodes = view<cpu::MotionNode>(*motionNodes_),
        .references = view<std::uint32_t>(*references_),
        .primitives = primitives_->view(),
        .keys = view<kernel::geometry::Key>(*keys_),
        .instances = view<cpu::Instance>(*instances_),
        .world = assembly.world.node,
        .worldMoving = assembly.world.moving ? 1U : 0U,
        .open = prototypes.open,
        .close = prototypes.close };
}

CpuTraversal::CpuTraversal(const geometry::World & world) : bruteForce_(kernel::geometry::BruteForce { .placed = world.view() }) {
}

};  // namespace v3d::moya::device
