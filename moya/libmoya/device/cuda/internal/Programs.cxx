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
#include <moya/libmoya/device/cuda/internal/Callables.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>
#include <moya/libmoya/kernel/geometry/Hit.h>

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

/**
 * How deep a pipeline's traversable graphs are: a structure of instances at each depth of a chain,
 * each instance with a motion transform, and the geometry it places.
 **/
constexpr unsigned int kGraphDepth = (2U * kernel::geometry::kInstanceDepth) + 1U;

/**
 * The groups of a pipeline before its callables: the entry's program, the miss program and both
 * hit groups.
 **/
constexpr unsigned int kGroups = 4;

/** The groups every pipeline of a module shares: the miss program and both hit groups. **/
constexpr unsigned int kShared = kGroups - 1U;

};  // namespace

std::unexpected<v3d::type::Failure> optixFailed(const std::string & doing, OptixResult result) {
    return std::unexpected(v3d::type::Failure { .reason = doing + ": " + optixGetErrorName(result) + ", " + optixGetErrorString(result) });
}

std::unexpected<v3d::type::Failure> compileFailed(const std::string & doing, OptixResult result, const std::array<char, kLog> & log, std::size_t written) {
    std::unexpected<v3d::type::Failure> out = optixFailed(doing, result);
    const std::string said(log.data(), written == 0 ? 0 : std::min(written, kLog) - 1);
    if (!said.empty()) {
        out.error().reason += "\n" + said;
    }
    return out;
}

OptixModuleCompileOptions Programs::moduleOptions() {
    OptixModuleCompileOptions out {};
    out.maxRegisterCount = OPTIX_COMPILE_DEFAULT_MAX_REGISTER_COUNT;
    out.optLevel = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
    out.debugLevel = OPTIX_COMPILE_DEBUG_LEVEL_NONE;
    return out;
}

OptixPipelineCompileOptions Programs::pipelineOptions() {
    OptixPipelineCompileOptions out {};
    out.usesMotionBlur = 1;
    out.traversableGraphFlags = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_ANY;
    out.numPayloadValues = kPayload;
    // a triangle's hit gives its two barycentric coordinates as attributes, and a box's its uv
    out.numAttributeValues = 2;
    out.exceptionFlags = OPTIX_EXCEPTION_FLAG_NONE;
    out.pipelineLaunchParamsVariableName = kLaunch;
    out.pipelineLaunchParamsSizeInBytes = sizeof(Launch);
    // OptiX's flag for triangles is the sign bit of its enumeration
    out.usesPrimitiveTypeFlags = static_cast<unsigned int>(OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE) | static_cast<unsigned int>(OPTIX_PRIMITIVE_TYPE_FLAGS_CUSTOM);
    return out;
}

std::expected<std::unique_ptr<Programs>, v3d::type::Failure> Programs::load(const Driver & driver, OptixDeviceContext context,
    const Callables & callables, const boost::filesystem::path & file) {
    boost::filesystem::ifstream stream(file, std::ios::binary);
    const std::vector<char> image { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    if (image.empty()) {
        return v3d::type::fail(file.string() + " is not read");
    }
    const OptixModuleCompileOptions options = moduleOptions();
    const OptixPipelineCompileOptions pipeline = pipelineOptions();
    std::array<char, kLog> log {};
    std::size_t written = log.size();
    OptixModule module = nullptr;
    if (const OptixResult result = optixModuleCreate(context, &options, &pipeline, image.data(), image.size(), log.data(), &written, &module);
        result != OPTIX_SUCCESS) {
        return compileFailed(file.string() + " is not loaded", result, log, written);
    }
    std::unique_ptr<Programs> out(new Programs(driver, context, callables, module, file));
    if (const std::expected<void, v3d::type::Failure> made = out->shared(); !made) {
        return std::unexpected(made.error());
    }
    return out;
}

Programs::Programs(const Driver & driver, OptixDeviceContext context, const Callables & callables, OptixModule module, boost::filesystem::path file) :
    driver_(driver), context_(context), callables_(callables), module_(module), file_(std::move(file)) {
}

Programs::~Programs() {
    forget();
    // nothing can be done about groups or a module OptiX will not destroy
    for (OptixProgramGroup group : shared_) {
        if (group != nullptr) {
            static_cast<void>(optixProgramGroupDestroy(group));
        }
    }
    static_cast<void>(optixModuleDestroy(module_));
}

std::expected<void, v3d::type::Failure> Programs::shared() {
    const OptixProgramGroupOptions options {};
    std::array<char, kLog> log {};
    // a group of one description, which fails when the module lacks the program it names
    const auto group = [&](const OptixProgramGroupDesc & description, OptixProgramGroup & out) {
        std::size_t written = log.size();
        return optixProgramGroupCreate(context_, &description, 1, &options, log.data(), &written, &out);
    };
    OptixProgramGroupDesc miss {};
    miss.kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
    if (const OptixResult result = group(miss, shared_[0]); result != OPTIX_SUCCESS) {
        return optixFailed("making the miss program of " + file_.filename().string(), result);
    }
    OptixProgramGroupDesc mesh {};
    mesh.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
    mesh.hitgroup.moduleAH = module_;
    mesh.hitgroup.entryFunctionNameAH = kAnyHit;
    OptixProgramGroupDesc boxes {};
    boxes.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
    boxes.hitgroup.moduleIS = module_;
    boxes.hitgroup.entryFunctionNameIS = kIntersection;
    const bool anyHit = group(mesh, shared_[1]) == OPTIX_SUCCESS;
    const bool intersection = group(boxes, shared_[2]) == OPTIX_SUCCESS;
    if (anyHit != intersection) {
        return v3d::type::fail(file_.filename().string() + " defines " + (anyHit ? kAnyHit : kIntersection) + " without " +
            (anyHit ? kIntersection : kAnyHit) + ", and traces with both or neither");
    }
    if (anyHit) {
        return {};
    }
    // a module that traces nothing runs no hit program
    OptixProgramGroupDesc none {};
    none.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
    for (std::size_t i = 1; i < kShared; ++i) {
        if (const OptixResult result = group(none, shared_.at(i)); result != OPTIX_SUCCESS) {
            return optixFailed("making the hit groups of " + file_.filename().string(), result);
        }
    }
    return {};
}

void Programs::forget() noexcept {
    for (auto & [name, entry] : entries_) {
        release(entry);
    }
    entries_.clear();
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
    OptixProgramGroupDesc description {};
    description.kind = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
    description.raygen.module = module_;
    description.raygen.entryFunctionName = function.c_str();
    const OptixProgramGroupOptions options {};
    std::array<char, kLog> log {};
    std::size_t written = log.size();
    Entry out;
    if (const OptixResult result = optixProgramGroupCreate(context_, &description, 1, &options, log.data(), &written, &out.program); result != OPTIX_SUCCESS) {
        return compileFailed("finding the program " + function + " in " + file_.filename().string(), result, log, written);
    }
    std::vector<OptixProgramGroup> groups { out.program, shared_[0], shared_[1], shared_[2] };
    groups.insert(groups.end(), callables_.groups().begin(), callables_.groups().end());
    const auto callables = static_cast<unsigned int>(callables_.groups().size());

    const OptixPipelineCompileOptions compile = pipelineOptions();
    // a program traces through optixTraverse, which calls no other program, so the depth is one
    OptixPipelineLinkOptions link {};
    link.maxTraceDepth = 1;
    link.maxTraversableGraphDepth = kGraphDepth;
    written = log.size();
    if (const OptixResult result =
            optixPipelineCreate(context_, &compile, &link, groups.data(), static_cast<unsigned int>(groups.size()), log.data(), &written, &out.pipeline);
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
    // an entry calls a callable, which calls no other
    const unsigned int callableDepth = callables == 0U ? 0U : 1U;
    if (const OptixResult result = optixUtilComputeStackSizes(&sizes, link.maxTraceDepth, 0, callableDepth, &fromTraversal, &fromState, &continuation);
        result != OPTIX_SUCCESS) {
        release(out);
        return optixFailed("sizing the stack of " + function, result);
    }
    if (const OptixResult result = optixPipelineSetStackSize(out.pipeline, fromTraversal, fromState, continuation, kGraphDepth); result != OPTIX_SUCCESS) {
        release(out);
        return optixFailed("setting the stack of " + function, result);
    }

    std::vector<std::byte> records(groups.size() * OPTIX_SBT_RECORD_HEADER_SIZE);
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (const OptixResult result = optixSbtRecordPackHeader(groups[i], &records[i * OPTIX_SBT_RECORD_HEADER_SIZE]); result != OPTIX_SUCCESS) {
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
    out.table.hitgroupRecordCount = 2;
    if (callables != 0U) {
        out.table.callablesRecordBase = out.records + (kGroups * OPTIX_SBT_RECORD_HEADER_SIZE);
        out.table.callablesRecordStrideInBytes = OPTIX_SBT_RECORD_HEADER_SIZE;
        out.table.callablesRecordCount = callables;
    }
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
    if (entry.program != nullptr) {
        static_cast<void>(optixProgramGroupDestroy(entry.program));
    }
    entry = Entry {};
}

};  // namespace v3d::moya::device::cuda::internal
