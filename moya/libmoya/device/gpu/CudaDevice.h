/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device {
class CpuDevice;
};  // namespace v3d::moya::device

namespace v3d::moya::device::gpu {

/**
 * An NVIDIA GPU as a device, through CUDA's driver and OptiX: the GPU layer's device, whose code
 * is modules of OptiX programs. It traces by brute force, and builds no traversal of OptiX's.
 **/
class CudaDevice final : public GpuDevice {
 public:
    /**
     * The device on the first GPU, through the CUDA library beside the running executable.
     *
     * @param host the CPU that runs host work, which outlives the device
     * @return the device, or why there is none, as internal::GpuLibrary::open() says
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> open(CpuDevice & host);

    /** The device through the CUDA library at the given file, failing as open() does. **/
    [[nodiscard]] static std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> open(CpuDevice & host, const boost::filesystem::path & library);

    std::string name() const override;

    /** OIDN's CUDA device, on the first GPU, which the CUDA library opens. **/
    Denoising denoising() const override;

    /** @throws std::logic_error always, since the device builds no traversal of OptiX's **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) override;

    /** @throws std::logic_error always, since the device builds no traversal of OptiX's **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) override;

    /** The brute-force traversal of triangles placed in the GPU's memory. **/
    boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) override;

    boost::shared_ptr<Work> work() override;

 private:
    CudaDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library);
};

};  // namespace v3d::moya::device::gpu
