/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Devices.h"

#include <api/type/Failure.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/GpuChoice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device {

namespace {

/** The name of a back end in a sentence. **/
std::string_view titleOf(Backend backend) {
    return backend == Backend::Hip ? "HIP" : "CUDA";
}

/** A GPU device as the layer's, or why it did not open. **/
template <typename T>
std::expected<boost::shared_ptr<gpu::GpuDevice>, v3d::type::Failure> layered(std::expected<boost::shared_ptr<T>, v3d::type::Failure> opened) {
    if (!opened) {
        return std::unexpected(std::move(opened.error()));
    }
    return boost::shared_ptr<gpu::GpuDevice>(*opened);
}

};  // namespace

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

Devices::Devices() : Devices(Choosing::machine()) {
}

Devices::Devices(Choosing choosing) : choosing_(std::move(choosing)) {
}

Device & Devices::chosen(Kind kind) {
    if (kind == Kind::Cpu) {
        return cpu_;
    }
    if (!gpu_) {
        gpu_ = open();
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

Devices::Opened Devices::open() {
    if (!choosing_.gpu.empty()) {
        const std::optional<GpuChoice> named = gpuNamed(choosing_.gpu);
        if (!named) {
            return v3d::type::fail("\"" + choosing_.gpu + "\" names no GPU: a GPU is cuda or hip, with an optional index after a colon, such as cuda:1");
        }
        return open(*named);
    }
    if (!choosing_.cuda && !choosing_.hip) {
        return v3d::type::fail("this build has no GPU back end");
    }
    std::string reasons;
    for (const Backend backend : { Backend::Cuda, Backend::Hip }) {
        if ((backend == Backend::Cuda ? choosing_.cuda : choosing_.hip).has_value()) {
            Opened opened = open(GpuChoice { .backend = backend, .index = 0 });
            if (opened) {
                return opened;
            }
            reasons += (reasons.empty() ? "" : "; ") + opened.error().reason;
        }
    }
    return v3d::type::fail(reasons);
}

Devices::Opened Devices::open(GpuChoice choice) {
    const std::optional<boost::filesystem::path> & library = choice.backend == Backend::Cuda ? choosing_.cuda : choosing_.hip;
    if (!library) {
        return v3d::type::fail(nameOf(choice) + " is chosen, and this build has no " + std::string(titleOf(choice.backend)) + " back end");
    }
    if (choice.backend == Backend::Cuda) {
        return layered(gpu::CudaDevice::open(cpu_, *library, choice.index));
    }
    return layered(gpu::HipDevice::open(cpu_, *library, choice.index));
}

};  // namespace v3d::moya::device
