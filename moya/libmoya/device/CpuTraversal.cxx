/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuTraversal.h>

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <functional>

namespace v3d::moya::device {

CpuTraversal::CpuTraversal(Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) {
    primitives_.emplace(device, prototypes);
    nodes_ = uploaded(device, assembly.nodes);
    motionNodes_ = uploaded(device, assembly.motionNodes);
    references_ = uploaded(device, assembly.references);
    keys_ = uploaded(device, assembly.keys);
    instances_ = uploaded(device, assembly.instances);
    const bool figures = std::ranges::any_of(assembly.instances, [](const cpu::Instance & instance) {
        return instance.figure != kernel::geometry::figure::kNoFigure;
    });
    hierarchy_ = cpu::Traversal { .nodes = view<cpu::Node>(*nodes_),
        .motionNodes = view<cpu::MotionNode>(*motionNodes_),
        .references = view<std::uint32_t>(*references_),
        .primitives = primitives_->view(),
        .keys = view<kernel::geometry::Key>(*keys_),
        .instances = view<cpu::Instance>(*instances_),
        .world = assembly.world.node,
        .worldMoving = assembly.world.moving ? 1U : 0U,
        .figures = figures ? 1U : 0U,
        .open = prototypes.open,
        .close = prototypes.close };
}

CpuTraversal::CpuTraversal(const geometry::World & world) : bruteForce_(kernel::geometry::BruteForce { .placed = world.view() }) {
}

std::function<kernel::geometry::Hit(const kernel::geometry::Ray &)> CpuTraversal::nearest(CpuDevice & device) const {
    if (bruteForce_) {
        return [this](const kernel::geometry::Ray & ray) {
            const kernel::geometry::EveryHit every;
            return bruteForce_->nearest(ray, every);
        };
    }
    const std::expected<cpu::Module, v3d::type::Failure> module = device.module();
    if (!hierarchy_ || !module) {
        return {};
    }
    return [this, nearest = module->nearest](const kernel::geometry::Ray & ray) {
        return nearest(*hierarchy_, ray);
    };
}

};  // namespace v3d::moya::device
