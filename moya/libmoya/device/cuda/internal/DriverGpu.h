/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cuda.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/Gpu.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/cuda/internal/Callables.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>
#include <moya/libmoya/device/cuda/internal/Programs.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::cuda::internal {

/**
 * A GPU, through a driver that loaded and found it, with OptiX's context on the GPU's primary
 * context.
 *
 * Code is a module of OptiX programs, which gpu::Code holds as a Programs. A launch runs the
 * entry's ray generation program over the region, as one OptiX launch of the region's size, and
 * waits for it to end. Launches take a lock, since each copies its region to the one launch
 * variable on the GPU, and makes the entry's pipeline the first time.
 *
 * OptiX's acceleration structures are built as DriverStructures says.
 **/
class DriverGpu final : public cuda::Gpu {
 public:
    /** The longest name of a GPU read from the driver. **/
    static constexpr int kName = 256;

    /**
     * Starts CUDA and OptiX on the GPU of an index among the driver's, and loads the device's
     * programs from beside this library, as gpu::Module::start says.
     **/
    static std::expected<gpu::Gpu *, v3d::type::Failure> start(std::uint32_t index);

    DriverGpu(const DriverGpu &) = delete;
    DriverGpu & operator=(const DriverGpu &) = delete;
    DriverGpu(DriverGpu &&) = delete;
    DriverGpu & operator=(DriverGpu &&) = delete;
    ~DriverGpu() override;

    std::string name() const override;
    [[nodiscard]] std::expected<void *, v3d::type::Failure> allocate(std::size_t bytes) override;
    [[nodiscard]] std::expected<std::size_t, v3d::type::Failure> available() override;
    void release(void * address) noexcept override;
    [[nodiscard]] std::expected<void, v3d::type::Failure> upload(void * to, const void * from, std::size_t bytes) override;
    [[nodiscard]] std::expected<void, v3d::type::Failure> download(void * to, const void * from, std::size_t bytes) override;
    [[nodiscard]] std::expected<gpu::Code *, v3d::type::Failure> load(const std::vector<std::string> & paths) override;
    void unload(gpu::Code * code) noexcept override;
    const gpu::Code & kernels() const override;
    [[nodiscard]] std::expected<void, v3d::type::Failure> launch(const gpu::Code & code, const char * kernel, const void * params, gpu::Region region) override;
    [[nodiscard]] std::expected<Structures *, v3d::type::Failure> build(const StructuresInput & input, Structures * earlier) override;
    [[nodiscard]] std::expected<void, v3d::type::Failure> callables(const CallablesInput & input) override;

 private:
    /** The GPU of a driver, with its primary context taken. **/
    DriverGpu(const Driver & driver, CUdevice device, CUcontext context);

    /** Makes OptiX's context, the launch variable and the device's programs. **/
    std::expected<void, v3d::type::Failure> open();

    /**
     * Loads the first module of a list that OptiX loads, with the GPU's context current and its
     * launch lock held.
     **/
    std::expected<gpu::Code *, v3d::type::Failure> loadFirst(const std::vector<std::string> & paths);

    /** This library's file. **/
    static boost::filesystem::path self();

    const Driver & driver_;
    CUdevice device_;
    CUcontext context_;
    std::string name_;
    OptixDeviceContext optix_ { nullptr };
    /** The GPU's copy of the launch each program reads. **/
    CUdeviceptr launched_ { 0 };
    gpu::Code * kernels_ { nullptr };
    /** The callables every module's pipelines link. **/
    std::unique_ptr<Callables> callables_;
    /** Every module loaded, whose pipelines are made again when the callables change. **/
    std::set<Programs *> programs_;
    /** Held while a launch runs, a build refits, or the modules or callables change. **/
    std::mutex launching_;
};

};  // namespace v3d::moya::device::cuda::internal
