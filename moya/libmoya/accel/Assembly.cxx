/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/accel/Assembly.h>

#include <moya/libmoya/accel/internal/Assemble.h>
#include <moya/libmoya/accel/internal/Hierarchies.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>

namespace v3d::moya::accel {

Assembly assemble(device::CpuDevice & device, const geometry::Prototypes & prototypes) {
    internal::Hierarchies next;
    internal::Rebuilt rebuilt;
    return internal::assembleKeeping(device, prototypes, internal::Hierarchies {}, {}, {}, next, rebuilt);
}

};  // namespace v3d::moya::accel
