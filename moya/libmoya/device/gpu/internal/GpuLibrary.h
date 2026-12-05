/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/gpu/Gpu.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

/**
 * A GPU back end's library, loaded with the GPU it started for as long as this object lives.
 * Memory and code on the GPU hold the library, so that it is unloaded only once they are given
 * back. A build without the back end has no library.
 **/
class GpuLibrary final {
 public:
    /** Which library to load, and the table it is to give. **/
    struct Named {
        /** What the library is, as a failure names it, such as "the HIP library". **/
        std::string what;

        /** The name of the function the library exports, which gives its gpu::Module. **/
        const char * entry { nullptr };

        /** The version of the table this build reads. **/
        std::uint32_t version { 0 };

        /** The index of the GPU to start, among the back end's GPUs. **/
        std::uint32_t index { 0 };
    };

    /**
     * Loads the library from a file, and starts the GPU of the index named.
     *
     * @return the library, or why there is none: the platform cannot load it, it exports no
     *         table, its table is of another version, or it starts no GPU. The failure names the
     *         file, or gives the library's reason.
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<GpuLibrary>, v3d::type::Failure> open(const boost::filesystem::path & at, const Named & named);

    ~GpuLibrary();
    GpuLibrary(const GpuLibrary &) = delete;
    GpuLibrary & operator=(const GpuLibrary &) = delete;
    GpuLibrary(GpuLibrary &&) = delete;
    GpuLibrary & operator=(GpuLibrary &&) = delete;

    Gpu & gpu() const;

    /** The index of its GPU among the back end's GPUs. **/
    std::uint32_t index() const;

 private:
    GpuLibrary(void * handle, std::uint32_t index);

    void * handle_ { nullptr };
    std::uint32_t index_ { 0 };
    std::unique_ptr<Gpu> gpu_;
};

};  // namespace v3d::moya::device::gpu::internal
