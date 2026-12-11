/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/Gpu.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>

#include <cstdint>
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
 * is modules of OptiX programs, and which traces through OptiX's acceleration structures.
 *
 * Its structures are built for fast tracing and compacted, unless it is told to build them for
 * updating, as a render that takes edits does.
 **/
class CudaDevice final : public GpuDevice {
 public:
    /**
     * The device on the first GPU, through the CUDA library in moya's run-time directory.
     *
     * @param host the CPU that runs host work, which outlives the device
     * @return the device, or why there is none, as internal::GpuLibrary::open() says
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> open(CpuDevice & host);

    /**
     * The device on the GPU of an index among the back end's, through the CUDA library at the
     * given file, failing as open() does.
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> open(CpuDevice & host, const boost::filesystem::path & library,
        std::uint32_t index = 0);

    /** The CUDA library in moya's run-time directory, which open() loads. **/
    static boost::filesystem::path inRuntimeDirectory();

    std::string name() const override;

    /** OIDN's CUDA device, on the GPU the CUDA library opened. **/
    Denoising denoising() const override;

    /**
     * OptiX's acceleration structures of the prototypes, built on the GPU. The assembly is the
     * CPU's, which OptiX has no use for.
     *
     * @throws std::runtime_error when OptiX does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) override;

    /**
     * OptiX's acceleration structures of the prototypes, keeping each geometry and scene of an
     * earlier CUDA traversal that nothing rebuilt touched, and refitting a mesh whose points alone
     * moved, as CudaTraversal says. A refit changes the earlier traversal's structures, so it is
     * not traced again.
     *
     * @throws std::runtime_error when OptiX does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) override;

    /** The brute-force traversal of triangles placed in the GPU's memory. **/
    boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) override;

    boost::shared_ptr<Work> work() override;

    /**
     * Sets what traversals built from now on are built for: tracing fast, which compacts each
     * structure, or updating fast, which lets a mesh whose points alone moved be refit.
     **/
    void building(Building building) override;

    /** How the traversals it builds are built. **/
    cuda::Building building() const;

    /**
     * OptiX's acceleration structures built on the GPU, for as long as they live, keeping or
     * refitting what the input says of the earlier structures, which may be null when it keeps
     * nothing.
     *
     * @throws std::runtime_error when OptiX does not build them
     **/
    boost::shared_ptr<cuda::Structures> build(const cuda::StructuresInput & input, cuda::Structures * earlier);

    /**
     * Gives every pipeline of the device's programs the callables of an input, in place of those
     * it held, as cuda::Gpu::callables() says.
     *
     * @return nothing, or why the callables were not made, which leaves them as they were
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> callables(const cuda::CallablesInput & input);

 private:
    CudaDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library);

    /** The CUDA library's GPU, which its table starts as a cuda::Gpu. **/
    cuda::Gpu & cuda_;

    cuda::Building building_ { cuda::Building::Tracing };
};

};  // namespace v3d::moya::device::gpu
