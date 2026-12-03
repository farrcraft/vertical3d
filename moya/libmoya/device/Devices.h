/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device {

/**
 * The kind of device a render asks for: the CPU, or whichever GPU back end the build and the
 * machine have. A scene names it in its options' `device`, as `cpu` or `gpu`.
 **/
enum class Kind : std::uint8_t { Cpu, Gpu };

/** The kind a name gives, `cpu` or `gpu`, or nothing for any other name. **/
std::optional<Kind> kindNamed(std::string_view name);

/** The name of a kind, as kindNamed() reads it. **/
std::string_view nameOf(Kind kind);

/**
 * The devices a process renders on. The CPU is always present, and runs host work whatever
 * device renders. The GPU is opened the first time a render asks for it, and kept.
 *
 * **A GPU that cannot be opened is tried once.** Each later request for it gives the CPU, and
 * unopened() says why. The GPU is HIP's, through the HIP library beside the running executable.
 *
 * A Devices is used from one thread at a time.
 **/
class Devices final {
 public:
    Devices();

    /** The devices with the HIP library at the given file, for a test. **/
    explicit Devices(const boost::filesystem::path & library);

    Devices(const Devices &) = delete;
    Devices & operator=(const Devices &) = delete;

    /**
     * The device that renders what asks for a kind: the CPU for the CPU, and for the GPU the GPU
     * when it opens and the CPU when it does not.
     **/
    Device & chosen(Kind kind);

    /** The CPU, which runs host work. **/
    CpuDevice & cpu();

    /** Why the GPU could not be opened, once a render has asked for it and it did not open. **/
    std::optional<v3d::type::Failure> unopened() const;

 private:
    // the CPU outlives the GPU, which runs its host work through it
    CpuDevice cpu_;
    std::optional<boost::filesystem::path> library_;
    std::optional<std::expected<boost::shared_ptr<gpu::HipDevice>, v3d::type::Failure>> gpu_;
};

};  // namespace v3d::moya::device
