/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Devices.h"

#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <expected>
#include <optional>
#include <string_view>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device {

std::optional<Kind> kindNamed(std::string_view name) {
    if (name == "cpu") {
        return Kind::Cpu;
    }
    if (name == "gpu") {
        return Kind::Gpu;
    }
    return std::nullopt;
}

std::string_view nameOf(Kind kind) {
    return kind == Kind::Gpu ? "gpu" : "cpu";
}

Devices::Devices() = default;

Devices::Devices(const boost::filesystem::path & library) :
    library_(library) {
}

Device & Devices::chosen(Kind kind) {
    if (kind == Kind::Cpu) {
        return cpu_;
    }
    if (!gpu_) {
        gpu_ = library_ ? gpu::HipDevice::open(cpu_, *library_) : gpu::HipDevice::open(cpu_);
    }
    if (*gpu_) {
        return ***gpu_;
    }
    return cpu_;
}

CpuDevice & Devices::cpu() {
    return cpu_;
}

std::optional<v3d::type::Failure> Devices::unopened() const {
    if (gpu_ && !*gpu_) {
        return gpu_->error();
    }
    return std::nullopt;
}

};  // namespace v3d::moya::device
