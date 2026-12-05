/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate::internal::structures {

/**
 * The tables kernel code reads beside the scene: the RGB-to-spectrum table and the albedo table
 * that energy compensation reads, where a device's kernels can read them. The tables are compiled
 * into the library, so a device that is its own host reads them where they lie, and any other
 * device reads a copy in its own memory. The device outlives them.
 **/
class Tables final {
 public:
    explicit Tables(device::Device & device);

    kernel::spectrum::RgbTable table() const {
        return table_;
    }

    kernel::bsdf::Albedos albedos() const {
        return albedos_;
    }

 private:
    kernel::spectrum::RgbTable table_;
    kernel::bsdf::Albedos albedos_;
    std::vector<boost::shared_ptr<device::Buffer>> copies_;
};

};  // namespace v3d::moya::integrate::internal::structures
