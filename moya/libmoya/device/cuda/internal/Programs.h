/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cuda.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <array>
#include <cstddef>
#include <expected>
#include <map>
#include <memory>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::cuda::internal {

class Callables;

/** The most of OptiX's compiler's log a failure gives. **/
inline constexpr std::size_t kLog = 4096;

/**
 * A module of OptiX programs loaded onto a GPU, from a file of OptiX-IR, with the pipeline that
 * runs each of its ray generation programs.
 *
 * A program is run by its entry's name, as a HIP kernel is: the entry moya_resolve runs the
 * program __raygen__moya_resolve. Each entry has a pipeline of its own, made the first time it
 * runs and kept with the module. A pipeline holds the entry's program, a miss program that does
 * nothing, two hit groups, and its table of records on the GPU.
 *
 * A mesh's hits run the first hit group, whose any-hit program is the module's kAnyHit, and boxes
 * the second, whose intersection program is its kIntersection. A module that traces defines both,
 * and one that defines neither traces nothing, so its hit groups run nothing.
 *
 * Each pipeline links the GPU's callables as they are when it is made, each with a record of the
 * table in their order. A program calls none deeper than one call from its entry. forget() lets
 * every pipeline go, before the callables change.
 *
 * The driver compiles the module for the GPU present when it is loaded. Every call is made with
 * the GPU's context current, and the module is deleted with it current too.
 **/
class Programs final {
 public:
    /** The name of the variable every program reads its launch from. **/
    static constexpr const char * kLaunch = "moya_launch";

    /** The any-hit program a mesh's hits run in a module that traces. **/
    static constexpr const char * kAnyHit = "__anyhit__moya";

    /** The intersection program a box runs in a module that traces. **/
    static constexpr const char * kIntersection = "__intersection__moya";

    /** How many values a ray's payload holds: the address of what a traced ray asks. **/
    static constexpr int kPayload = 2;

    /** A pipeline of one entry, and the table of records it launches with. **/
    struct Entry {
        OptixProgramGroup program { nullptr };
        OptixPipeline pipeline { nullptr };
        /**
         * The entry's, the miss program's, both hit groups' and each callable's records, one after
         * another.
         **/
        CUdeviceptr records { 0 };
        OptixShaderBindingTable table {};
    };

    /**
     * Loads a module of OptiX-IR from a file onto the GPU of an OptiX context.
     *
     * @param callables the GPU's callables, which outlive the module
     * @return the module, or why OptiX does not load it, with what OptiX's compiler said
     **/
    [[nodiscard]] static std::expected<std::unique_ptr<Programs>, v3d::type::Failure> load(const Driver & driver, OptixDeviceContext context,
        const Callables & callables, const boost::filesystem::path & file);

    ~Programs();
    Programs(const Programs &) = delete;
    Programs & operator=(const Programs &) = delete;
    Programs(Programs &&) = delete;
    Programs & operator=(Programs &&) = delete;

    /**
     * The pipeline of an entry, made the first time it is asked for. The caller holds the GPU's
     * launch lock, so no two threads make one at once.
     *
     * @return the entry, or why OptiX makes no pipeline of it, such as a module with no program of
     *         that name
     **/
    [[nodiscard]] std::expected<const Entry *, v3d::type::Failure> entry(const std::string & name);

    /**
     * Lets every entry's pipeline go, so that each is made again the next time it is asked for.
     * The caller holds the GPU's launch lock.
     **/
    void forget() noexcept;

    /** The file the module was loaded from. **/
    const boost::filesystem::path & file() const;

    /** The options every module of the CUDA device is compiled with. **/
    static OptixModuleCompileOptions moduleOptions();

    /** The options every module and pipeline of the CUDA device is compiled with. **/
    static OptixPipelineCompileOptions pipelineOptions();

 private:
    Programs(const Driver & driver, OptixDeviceContext context, const Callables & callables, OptixModule module, boost::filesystem::path file);

    /**
     * Makes the miss program and the hit groups every pipeline of the module shares: with the
     * module's any-hit and intersection programs when it defines them, and of no programs when it
     * defines neither.
     **/
    std::expected<void, v3d::type::Failure> shared();

    /** Makes the pipeline of an entry. **/
    std::expected<Entry, v3d::type::Failure> made(const std::string & name);

    /** Gives back what an entry holds, of whatever was made. **/
    void release(Entry & entry) noexcept;

    const Driver & driver_;
    OptixDeviceContext context_;
    const Callables & callables_;
    OptixModule module_;
    boost::filesystem::path file_;

    /** The miss program, then a mesh's hit group, then the boxes' hit group. **/
    std::array<OptixProgramGroup, 3> shared_ {};
    std::map<std::string, Entry> entries_;
};

/** A failure with what an OptiX call was doing and OptiX's reason for its result. **/
std::unexpected<v3d::type::Failure> optixFailed(const std::string & doing, OptixResult result);

/** A failure from an OptiX call that compiles, with what its log holds of the bytes written. **/
std::unexpected<v3d::type::Failure> compileFailed(const std::string & doing, OptixResult result, const std::array<char, kLog> & log, std::size_t written);

};  // namespace v3d::moya::device::cuda::internal
