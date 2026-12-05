/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/internal/Hierarchies.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>

#include <cstdint>
#include <set>
#include <vector>

namespace v3d::moya::accel::internal {

/** What an assembly built anew, by the scene's index of each geometry and each group. **/
struct Rebuilt {
    std::vector<std::uint32_t> geometries;
    std::vector<std::uint32_t> groups;
};

/**
 * The assembly of the prototypes, which keeps each hierarchy that held still holds. A geometry's
 * hierarchy is built again when held has none for it, the geometry is among made, or whether it
 * is cut out changed. A group's hierarchy, and the world's, is built again when held has none
 * for it, or when the group or one of its instances is among changed. It is also built again when
 * its instances are not the ones it held, whether it moves changed, or one of its prototypes was
 * built again. A group comes after every group it holds, so each member's hierarchy is settled
 * before the group's.
 *
 * Next is given every hierarchy the assembly holds, and rebuilt each one it built. An assembly
 * kept from nothing builds every hierarchy, as assemble() does.
 *
 * @param changed the scene's index of every object that changed
 * @param made the scene's index of every geometry made again
 **/
Assembly assembleKeeping(device::CpuDevice & device, const geometry::Prototypes & prototypes, const Hierarchies & held, const std::set<std::uint32_t> & changed,
    const std::set<std::uint32_t> & made, Hierarchies & next, Rebuilt & rebuilt);

};  // namespace v3d::moya::accel::internal
