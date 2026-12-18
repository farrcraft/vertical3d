/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/cpu/Module.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device {

/**
 * The newest instruction set this processor and its operating system run. On x86-64 it is
 * AVX-512 with its foundation, double and quad word, byte and word, and vector length extensions,
 * or AVX2 with FMA, BMI1 and BMI2, or SSE4.2. On arm64 it is always Advanced SIMD.
 **/
cpu::Isa newestIsa();

/**
 * The instruction set's name, as its library is named after it: sse42, avx2 or avx512 on x86-64,
 * and neon on arm64. A value past the last is named as the oldest is.
 **/
std::string isaName(cpu::Isa isa);

/**
 * One of the CPU's libraries, loaded for as long as this object lives. Moving one moves the
 * library with it.
 *
 * A library is named moya_cpu_ and its instruction set's name, with the platform's extension for
 * a shared library, and is loaded from moya's run-time directory, as runtimeDirectory() gives it.
 **/
class CpuLibrary final {
 public:
    /**
     * Loads the library of an instruction set from moya's run-time directory.
     *
     * @return the library, or why it cannot be used: the platform cannot load it, it exports no
     *         table, or its table is of another version or names another instruction set. The
     *         failure names the file.
     **/
    [[nodiscard]] static std::expected<CpuLibrary, v3d::type::Failure> open(cpu::Isa isa);

    /** Loads the library of an instruction set from the given file, and fails as open() does. **/
    [[nodiscard]] static std::expected<CpuLibrary, v3d::type::Failure> open(cpu::Isa isa, const boost::filesystem::path & at);

    ~CpuLibrary();
    CpuLibrary(const CpuLibrary &) = delete;
    CpuLibrary & operator=(const CpuLibrary &) = delete;
    CpuLibrary(CpuLibrary && other) noexcept;
    CpuLibrary & operator=(CpuLibrary && other) noexcept;

    const cpu::Module & module() const;

    /** The file a library of an instruction set is loaded from, as UTF-8. **/
    static std::string path(cpu::Isa isa);

 private:
    CpuLibrary(void * handle, const cpu::Module * module);

    /** Unloads the library, if this object still holds it. **/
    void close() noexcept;

    void * handle_ { nullptr };
    const cpu::Module * module_ { nullptr };
};

};  // namespace v3d::moya::device
