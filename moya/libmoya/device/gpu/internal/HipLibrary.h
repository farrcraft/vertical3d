/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/hip/Gpu.h>

#include <expected>
#include <memory>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

/**
 * The HIP library, loaded with the GPU it started for as long as this object lives. Memory and
 * code on the GPU hold the library, so that it is unloaded only once they are given back.
 *
 * The library is named moya_hip, with the platform's extension for a shared library, and is
 * loaded from the directory of the running executable. A build without the HIP back end has none.
 **/
class HipLibrary final {
 public:
    /**
     * Loads the library from the directory of the running executable, and starts the GPU.
     *
     * @return the library, or why there is none: the platform cannot load it, it exports no
     *         table, its table is of another version, or it starts no GPU. The failure names the
     *         file, or gives the library's reason.
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipLibrary>, v3d::type::Failure> open();

    /** Loads the library from the given file, and fails as open() does. **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipLibrary>, v3d::type::Failure> open(const boost::filesystem::path & at);

    ~HipLibrary();
    HipLibrary(const HipLibrary &) = delete;
    HipLibrary & operator=(const HipLibrary &) = delete;
    HipLibrary(HipLibrary &&) = delete;
    HipLibrary & operator=(HipLibrary &&) = delete;

    hip::Gpu & gpu() const;

    /** The file the library is loaded from by open(), as UTF-8. **/
    static std::string path();

 private:
    explicit HipLibrary(void * handle);

    void * handle_ { nullptr };
    std::unique_ptr<hip::Gpu> gpu_;
};

};  // namespace v3d::moya::device::gpu::internal
