/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/accel/internal/Assemble.h>

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/internal/Hierarchies.h>
#include <moya/libmoya/accel/internal/Part.h>
#include <moya/libmoya/accel/internal/Parts.h>
#include <moya/libmoya/accel/Root.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/CutOuts.h>

#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

namespace v3d::moya::accel::internal {

Assembly assembleKeeping(device::CpuDevice & device, const geometry::Prototypes & prototypes, const Hierarchies & held, const std::set<std::uint32_t> & changed,
    const std::set<std::uint32_t> & made, Hierarchies & next, Rebuilt & rebuilt) {
    Assembly out;
    out.instances.resize(prototypes.instances.size());
    std::vector<bool> geometryBuilt;
    std::vector<LinearBox> geometryBounds;
    const std::vector<bool> cutOut = geometry::slot::CutOuts(prototypes).geometries();
    for (std::size_t index = 0; index < prototypes.geometries.size(); ++index) {
        const geometry::Geometry & geometry = prototypes.geometries[index];
        const auto kept = held.geometries.find(geometry.id);
        // a still mesh is built again when whether it is cut out changed, which decides its splits
        const bool build = kept == held.geometries.end() || made.contains(geometry.id) || kept->second.cutOut != cutOut[index];
        const Part part = build ? geometryPart(device, prototypes, geometry, cutOut[index]) : kept->second;
        if (build) {
            rebuilt.geometries.push_back(geometry.id);
        }
        geometryBuilt.push_back(build);
        geometryBounds.push_back(part.bounds);
        out.geometries.push_back(appendPart(out, part, nullptr));
        next.geometries.insert_or_assign(geometry.id, part);
    }

    std::vector<bool> groupBuilt;
    std::vector<LinearBox> groupBounds;
    const auto assembleGroup = [&](const geometry::Group & group) {
        std::vector<std::uint32_t> members;
        bool stale = changed.contains(group.id);
        for (const std::uint32_t index : group.instances) {
            const geometry::Instance & instance = prototypes.instances[index];
            members.push_back(instance.id);
            const bool built = instance.kind == geometry::Prototype::Geometry ? geometryBuilt[instance.prototype] : groupBuilt[instance.prototype];
            stale = stale || changed.contains(instance.id) || built;
        }
        const bool moving = placeMembers(prototypes, group, out);
        const auto kept = held.groups.find(group.id);
        stale = stale || kept == held.groups.end() || kept->second.members != members || kept->second.part.moving != moving;
        Hierarchies::Group holding { .part = stale ? groupPart(device, prototypes, group, moving, geometryBounds, groupBounds) : kept->second.part,
            .members = members };
        if (stale) {
            rebuilt.groups.push_back(group.id);
        }
        const Root root = appendPart(out, holding.part, &group);
        const LinearBox bounds = holding.part.bounds;
        next.groups.insert_or_assign(group.id, std::move(holding));
        return std::pair { root, std::pair { bounds, stale } };
    };
    for (const geometry::Group & group : prototypes.groups) {
        const auto [root, built] = assembleGroup(group);
        out.groups.push_back(root);
        groupBounds.push_back(built.first);
        groupBuilt.push_back(built.second);
    }
    const auto [root, built] = assembleGroup(prototypes.world);
    out.world = root;
    out.bounds = built.first;
    return out;
}

};  // namespace v3d::moya::accel::internal
