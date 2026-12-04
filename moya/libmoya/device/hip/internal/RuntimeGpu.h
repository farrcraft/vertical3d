/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <hip/hip_runtime_api.h>
#include <hiprt/hiprt.h>
#include <hiprt/hiprt_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/internal/Runtime.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip::internal {

/**
 * A GPU, through a runtime that loaded and found it, with HIP RT's context on the GPU's primary
 * context. The runtime acts on a thread's own GPU, so each call makes this GPU the calling
 * thread's before it calls the runtime.
 **/
class RuntimeGpu final : public Gpu {
 public:
    /** The side of a block of threads a launch runs, which makes a block of 64 threads. **/
    static constexpr unsigned int kSide = 8;

    /** The bytes of stack each of the GPU's threads has. **/
    static constexpr std::size_t kStack = 16384;

    /** The longest name of a GPU read from the runtime. **/
    static constexpr int kName = 256;

    /**
     * Starts HIP on the GPU of an index among the runtime's, and loads the device's kernels from
     * the code objects beside this library, as gpu::Module::start says.
     **/
    static std::expected<gpu::Gpu *, v3d::type::Failure> start(std::uint32_t index);

    RuntimeGpu(const Runtime & runtime, std::string name, hipDevice_t device, hiprtContext tracing, gpu::Code * kernels);
    RuntimeGpu(const RuntimeGpu &) = delete;
    RuntimeGpu & operator=(const RuntimeGpu &) = delete;
    RuntimeGpu(RuntimeGpu &&) = delete;
    RuntimeGpu & operator=(RuntimeGpu &&) = delete;
    ~RuntimeGpu() override;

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
    [[nodiscard]] std::expected<Hierarchies *, v3d::type::Failure> build(const HierarchiesInput & input, const Hierarchies * earlier) override;

 private:
    /** Makes the GPU the calling thread's, which the runtime's calls act on. **/
    std::expected<void, v3d::type::Failure> current() const;

    /**
     * HIP RT's context on a GPU's primary context, which it keeps until destroyed. HIP RT loads
     * HIP's runtime by its name, and finds the one already loaded.
     **/
    static std::expected<hiprtContext, v3d::type::Failure> trace(const Runtime & runtime, hipDevice_t device);

    /** Loads the first code object of a list that the GPU runs. **/
    static std::expected<gpu::Code *, v3d::type::Failure> loadFirst(const Runtime & runtime, const std::vector<std::string> & paths);

    /** This library's file. **/
    static boost::filesystem::path self();

    /** The entries of a list joined by bars. **/
    static std::vector<std::string> split(const std::string & joined);

    const Runtime & runtime_;
    std::string name_;
    hipDevice_t device_;
    hiprtContext tracing_;
    gpu::Code * kernels_;
};

};  // namespace v3d::moya::device::hip::internal
