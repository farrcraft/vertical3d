/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>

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
 * An AMD GPU as a device, through HIP: the GPU layer's device, which traces through HIP RT and
 * denoises with OIDN's HIP device.
 **/
class HipDevice final : public GpuDevice {
 public:
    /**
     * The device on the first GPU, through the HIP library in moya's run-time directory.
     *
     * @param host the CPU that runs host work, which outlives the device
     * @return the device, or why there is none, as internal::GpuLibrary::open() says
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> open(CpuDevice & host);

    /**
     * The device on the GPU of an index among the back end's, through the HIP library at the
     * given file, failing as open() does.
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> open(CpuDevice & host, const boost::filesystem::path & library,
        std::uint32_t index = 0);

    /** The HIP library in moya's run-time directory, which open() loads. **/
    static boost::filesystem::path inRuntimeDirectory();

    std::string name() const override;

    /**
     * OIDN's HIP device, on the GPU the HIP library opened. It is refused when the GPU renders on a
     * runtime OIDN does not load.
     **/
    Denoising denoising() const override;

    /**
     * HIP RT's hierarchies of the prototypes, built on the GPU. The assembly is the CPU's, which
     * HIP RT has no use for.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) override;

    /**
     * HIP RT's hierarchies of the prototypes, keeping each geometry and scene of an earlier HIP
     * traversal that nothing rebuilt touched, as HipTraversal says.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) override;

    /** Ignored, since HIP RT's hierarchies are built one way for every render. **/
    void building(Building building) override;

    /** The brute-force traversal of triangles placed in the GPU's memory. **/
    boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) override;

    boost::shared_ptr<Work> work() override;

    /**
     * HIP RT's hierarchies built on the GPU, for as long as they live, keeping what the input says
     * of the earlier hierarchies, which may be null when it keeps nothing.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<const hip::Hierarchies> build(const hip::HierarchiesInput & input, const hip::Hierarchies * earlier);

 private:
    HipDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library);

    /** The HIP library's GPU, which its table starts as a hip::Gpu. **/
    hip::Gpu & hip_;
};

};  // namespace v3d::moya::device::gpu
