/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuTraversal.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/cpu/Geometry.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::device {

CpuTraversal::CpuTraversal(Device & device, const geometry::Prototypes & prototypes, const accel::Assembly & assembly) {
    std::vector<cpu::Geometry> geometries;
    geometries.reserve(prototypes.geometries.size());
    for (const geometry::Geometry & geometry : prototypes.geometries) {
        geometries.push_back(cpu::Geometry { .form = geometry.form,
            .points = geometry.points,
            .widths = geometry.widths,
            .quadric = geometry.quadric,
            .controls = geometry.controls,
            .ends = geometry.ends });
    }
    nodes_ = uploaded(device, assembly.nodes);
    motionNodes_ = uploaded(device, assembly.motionNodes);
    references_ = uploaded(device, assembly.references);
    points_ = uploaded(device, prototypes.points);
    times_ = uploaded(device, prototypes.times);
    widths_ = uploaded(device, prototypes.widths);
    quadrics_ = uploaded(device, prototypes.quadrics);
    controls_ = uploaded(device, prototypes.controls);
    ends_ = uploaded(device, prototypes.ends);
    geometries_ = uploaded(device, geometries);
    keys_ = uploaded(device, assembly.keys);
    instances_ = uploaded(device, assembly.instances);
    hierarchy_ = cpu::Traversal { .nodes = view<cpu::Node>(*nodes_),
        .motionNodes = view<cpu::MotionNode>(*motionNodes_),
        .references = view<std::uint32_t>(*references_),
        .points = view<glm::vec3>(*points_),
        .widths = view<float>(*widths_),
        .quadrics = view<kernel::geometry::primitive::Quadric>(*quadrics_),
        .controls = view<glm::vec4>(*controls_),
        .ends = view<std::uint32_t>(*ends_),
        .times = view<float>(*times_),
        .geometries = view<cpu::Geometry>(*geometries_),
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
