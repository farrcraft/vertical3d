/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/Programs.h>

#include <cuda.h>
#include <optix_stack_size.h>
#include <optix_stubs.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/Launch.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <ios>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::cuda::internal {

namespace {

/** The most of OptiX's compiler's log a failure gives. **/
constexpr std::size_t kLog = 4096;

/** How deep a pipeline's traversable graphs are: a geometry alone, which no instance holds. **/
constexpr unsigned int kGraphDepth = 1;

/** The groups of a pipeline: the entry's program, the miss program and the hit group. **/
constexpr unsigned int kGroups = 3;

/** A failure from an OptiX call that compiles, with what its log holds. **/
std::unexpected<v3d::type::Failure> compileFailed(const std::string & doing, OptixResult result, const std::array<char, kLog> & log, std::size_t written) {
    std::unexpected<v3d::type::Failure> out = optixFailed(doing, result);
    const std::string said(log.data(), written == 0 ? 0 : std::min(written, kLog) - 1);
    if (!said.empty()) {
        out.error().reason += "\n" + said;
    }
    return out;
}

};  // namespace

std::unexpected<v3d::type::Failure> optixFailed(const std::string & doing, OptixResult result) {
    return std::unexpected(v3d::type::Failure { .reason = doing + ": " + optixGetErrorName(result) + ", " + optixGetErrorString(result) });
}

OptixPipelineCompileOptions Programs::pipelineOptions() {
    OptixPipelineCompileOptions out {};
    out.usesMotionBlur = 0;
    out.traversableGraphFlags = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_ANY;
    out.numPayloadValues = 0;
    // a triangle's hit gives its two barycentric coordinates as attributes
    out.numAttributeValues = 2;
    out.exceptionFlags = OPTIX_EXCEPTION_FLAG_NONE;
    out.pipelineLaunchParamsVariableName = kLaunch;
    out.pipelineLaunchParamsSizeInBytes = sizeof(Launch);
    return out;
}

std::expected<std::unique_ptr<Programs>, v3d::type::Failure> Programs::load(const Driver & driver, OptixDeviceContext context,
    const boost::filesystem::path & file) {
    boost::filesystem::ifstream stream(file, std::ios::binary);
    const std::vector<char> image { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    if (image.empty()) {
        return v3d::type::fail(file.string() + " is not read");
    }
    OptixModuleCompileOptions options {};
    options.maxRegisterCount = OPTIX_COMPILE_DEFAULT_MAX_REGISTER_COUNT;
    options.optLevel = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
    options.debugLevel = OPTIX_COMPILE_DEBUG_LEVEL_NONE;
    const OptixPipelineCompileOptions pipeline = pipelineOptions();
    std::array<char, kLog> log {};
    std::size_t written = log.size();
    OptixModule module = nullptr;
    if (const OptixResult result = optixModuleCreate(context, &options, &pipeline, image.data(), image.size(), log.data(), &written, &module);
        result != OPTIX_SUCCESS) {
        return compileFailed(file.string() + " is not loaded", result, log, written);
    }
    return std::unique_ptr<Programs>(new Programs(driver, context, module, file));
}

Programs::Programs(const Driver & driver, OptixDeviceContext context, OptixModule module, boost::filesystem::path file) :
    driver_(driver), context_(context), module_(module), file_(std::move(file)) {
}

Programs::~Programs() {
    for (auto & [name, entry] : entries_) {
        release(entry);
    }
    // nothing can be done about a module OptiX will not destroy
    static_cast<void>(optixModuleDestroy(module_));
}

const boost::filesystem::path & Programs::file() const {
    return file_;
}

std::expected<const Programs::Entry *, v3d::type::Failure> Programs::entry(const std::string & name) {
    if (const auto found = entries_.find(name); found != entries_.end()) {
        return &found->second;
    }
    std::expected<Entry, v3d::type::Failure> entry = made(name);
    if (!entry) {
        return std::unexpected(entry.error());
    }
    return &entries_.emplace(name, *entry).first->second;
}

std::expected<Programs::Entry, v3d::type::Failure> Programs::made(const std::string & name) {
    const std::string function = "__raygen__" + name;
    std::array<OptixProgramGroupDesc, kGroups> descriptions {};
    descriptions[0].kind = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
    descriptions[0].raygen.module = module_;
    descriptions[0].raygen.entryFunctionName = function.c_str();
    // a miss program and a hit group of no programs, which a launch's table holds a record of each
    descriptions[1].kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
    descriptions[2].kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
    const OptixProgramGroupOptions options {};
    std::array<OptixProgramGroup, kGroups> groups {};
    std::array<char, kLog> log {};
    std::size_t written = log.size();
    if (const OptixResult result = optixProgramGroupCreate(context_, descriptions.data(), kGroups, &options, log.data(), &written, groups.data());
        result != OPTIX_SUCCESS) {
        return compileFailed("finding the program " + function + " in " + file_.filename().string(), result, log, written);
    }
    Entry out { .program = groups[0], .miss = groups[1], .hits = groups[2] };

    const OptixPipelineCompileOptions compile = pipelineOptions();
    // a program traces through optixTraverse, which calls no other program, so the depth is one
    OptixPipelineLinkOptions link {};
    link.maxTraceDepth = 1;
    link.maxTraversableGraphDepth = kGraphDepth;
    written = log.size();
    if (const OptixResult result = optixPipelineCreate(context_, &compile, &link, groups.data(), kGroups, log.data(), &written, &out.pipeline);
        result != OPTIX_SUCCESS) {
        release(out);
        return compileFailed("linking the pipeline of " + function, result, log, written);
    }
    OptixStackSizes sizes {};
    for (OptixProgramGroup group : groups) {
        if (const OptixResult result = optixUtilAccumulateStackSizes(group, &sizes, out.pipeline); result != OPTIX_SUCCESS) {
            release(out);
            return optixFailed("sizing the stack of " + function, result);
        }
    }
    unsigned int fromTraversal = 0;
    unsigned int fromState = 0;
    unsigned int continuation = 0;
    if (const OptixResult result = optixUtilComputeStackSizes(&sizes, link.maxTraceDepth, 0, 0, &fromTraversal, &fromState, &continuation);
        result != OPTIX_SUCCESS) {
        release(out);
        return optixFailed("sizing the stack of " + function, result);
    }
    if (const OptixResult result = optixPipelineSetStackSize(out.pipeline, fromTraversal, fromState, continuation, kGraphDepth); result != OPTIX_SUCCESS) {
        release(out);
        return optixFailed("setting the stack of " + function, result);
    }

    std::array<std::byte, kGroups * OPTIX_SBT_RECORD_HEADER_SIZE> records {};
    for (unsigned int i = 0; i < kGroups; ++i) {
        if (const OptixResult result = optixSbtRecordPackHeader(groups.at(i), &records.at(i * OPTIX_SBT_RECORD_HEADER_SIZE)); result != OPTIX_SUCCESS) {
            release(out);
            return optixFailed("packing the records of " + function, result);
        }
    }
    if (const CUresult result = driver_.allocate(&out.records, records.size()); result != CUDA_SUCCESS) {
        release(out);
        return driver_.failed("allocating the records of " + function, result);
    }
    if (const CUresult result = driver_.toDevice(out.records, records.data(), records.size()); result != CUDA_SUCCESS) {
        release(out);
        return driver_.failed("copying the records of " + function + " to the GPU", result);
    }
    out.table.raygenRecord = out.records;
    out.table.missRecordBase = out.records + OPTIX_SBT_RECORD_HEADER_SIZE;
    out.table.missRecordStrideInBytes = OPTIX_SBT_RECORD_HEADER_SIZE;
    out.table.missRecordCount = 1;
    out.table.hitgroupRecordBase = out.records + (2 * OPTIX_SBT_RECORD_HEADER_SIZE);
    out.table.hitgroupRecordStrideInBytes = OPTIX_SBT_RECORD_HEADER_SIZE;
    out.table.hitgroupRecordCount = 1;
    return out;
}

void Programs::release(Entry & entry) noexcept {
    // nothing can be done about memory or objects the driver or OptiX will not give back
    if (entry.records != 0) {
        static_cast<void>(driver_.free(entry.records));
    }
    if (entry.pipeline != nullptr) {
        static_cast<void>(optixPipelineDestroy(entry.pipeline));
    }
    for (OptixProgramGroup group : { entry.program, entry.miss, entry.hits }) {
        if (group != nullptr) {
            static_cast<void>(optixProgramGroupDestroy(group));
        }
    }
    entry = Entry {};
}

};  // namespace v3d::moya::device::cuda::internal
