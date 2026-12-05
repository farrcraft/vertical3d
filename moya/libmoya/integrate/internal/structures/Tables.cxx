/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/structures/Tables.h>

#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>  // IWYU pragma: keep
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/material/Albedos.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate::internal::structures {

Tables::Tables(device::Device & device) : table_(colour::acescgTable()), albedos_(material::ggxAlbedos()) {
    if (static_cast<device::Device *>(&device.host()) == &device) {
        return;
    }
    const auto copied = [&](kernel::Array<const float> & array) {
        const boost::shared_ptr<device::Buffer> copy = device.allocate(array.size * sizeof(float));
        device.upload(*copy, array.data, array.size * sizeof(float));
        array.data = static_cast<const float *>(copy->address());
        copies_.push_back(copy);
    };
    copied(table_.nodes);
    copied(table_.coefficients);
    for (kernel::Array<const float> * array : { &albedos_.directional, &albedos_.average, &albedos_.entering, &albedos_.leaving, &albedos_.enteringAverage,
             &albedos_.leavingAverage, &albedos_.transmitted, &albedos_.slab, &albedos_.reflected }) {
        copied(*array);
    }
}

};  // namespace v3d::moya::integrate::internal::structures
