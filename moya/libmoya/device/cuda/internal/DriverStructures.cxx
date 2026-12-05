/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/DriverStructures.h>

#include <cuda.h>
#include <optix_stubs.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/cuda/internal/Current.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>
#include <moya/libmoya/device/cuda/internal/Programs.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::cuda::internal {

namespace {

static_assert(sizeof(StructuresInput::Box) == sizeof(OptixAabb), "a box is laid out as OptiX's");

/** The offset of an SRT motion transform's keys, which run on past it beyond two keys. **/
constexpr std::size_t kSrtKeys = offsetof(OptixSRTMotionTransform, srtData);

/** An offset rounded up to a multiple of an alignment. **/
constexpr std::size_t alignedTo(std::size_t offset, std::size_t alignment) {
    return (offset + alignment - 1U) / alignment * alignment;
}

/** An SRT key as OptiX's transform holds it, about no pivot. **/
OptixSRTData srtOf(const StructuresInput::Srt & key) {
    OptixSRTData out {};
    out.sx = key.scale[0];
    out.a = key.shear[0];
    out.b = key.shear[1];
    out.sy = key.scale[1];
    out.c = key.shear[2];
    out.sz = key.scale[2];
    out.qx = key.rotation[0];
    out.qy = key.rotation[1];
    out.qz = key.rotation[2];
    out.qw = key.rotation[3];
    out.tx = key.translation[0];
    out.ty = key.translation[1];
    out.tz = key.translation[2];
    return out;
}

/** The motion over keys spaced evenly across the shutter, or none for one key. **/
OptixMotionOptions motionOf(const StructuresInput & input, std::uint32_t keys) {
    OptixMotionOptions out {};
    if (keys > 1U) {
        out.numKeys = static_cast<std::uint16_t>(keys);
        out.flags = OPTIX_MOTION_FLAG_NONE;
        out.timeBegin = input.open;
        out.timeEnd = input.close;
    }
    return out;
}

};  // namespace

std::unexpected<v3d::type::Failure> DriverStructures::failed(const std::string & doing, OptixResult result) {
    return optixFailed(doing, result);
}

std::expected<Structures *, v3d::type::Failure> DriverStructures::build(const Driver & driver, CUcontext context, OptixDeviceContext optix,
    const StructuresInput & input, DriverStructures * earlier) {
    auto * out = new DriverStructures(driver, context, optix);  // NOLINT(cppcoreguidelines-owning-memory)
    std::expected<void, v3d::type::Failure> built = out->geometries(input, earlier);
    if (built) {
        built = out->scenes(input, earlier);
    }
    if (built) {
        if (const CUresult result = driver.synchronize(); result != CUDA_SUCCESS) {
            built = driver.failed("building OptiX's structures", result);
        }
    }
    if (!built) {
        delete out;  // NOLINT(cppcoreguidelines-owning-memory)
        return std::unexpected(built.error());
    }
    out->releaseTemporary();
    return out;
}

std::expected<void, v3d::type::Failure> DriverStructures::geometries(const StructuresInput & input, const DriverStructures * earlier) {
    std::vector<Compacting> compacting;
    for (const StructuresInput::Geometry & geometry : input.geometries) {
        // a kept or refit index names a part of the earlier structures, which has to exist
        const std::uint32_t from = geometry.kept != kNew ? geometry.kept : geometry.updated;
        if (from != kNew && (earlier == nullptr || from >= earlier->geometries_.size())) {
            return v3d::type::fail("a geometry kept or refit from structures that do not hold it");
        }
        std::expected<void, v3d::type::Failure> built {};
        if (geometry.kept != kNew) {
            geometries_.push_back(earlier->geometries_[from]);
        } else if (geometry.updated != kNew) {
            built = refit(input, geometry, *earlier->geometries_[from]);
            geometries_.push_back(earlier->geometries_[from]);
        } else {
            built = this->geometry(input, geometry, compacting);
        }
        if (!built) {
            return built;
        }
    }
    return compact(compacting);
}

std::expected<void, v3d::type::Failure> DriverStructures::scenes(const StructuresInput & input, const DriverStructures * earlier) {
    for (const StructuresInput::Scene & scene : input.scenes) {
        if (scene.kept == kNew) {
            if (std::expected<void, v3d::type::Failure> built = this->scene(input, scene); !built) {
                return built;
            }
        } else if (earlier != nullptr && scene.kept < earlier->scenes_.size()) {
            scenes_.push_back(earlier->scenes_[scene.kept]);
        } else {
            return v3d::type::fail("a scene kept from structures that do not hold it");
        }
    }
    return {};
}

DriverStructures::DriverStructures(const Driver & driver, CUcontext context, OptixDeviceContext optix) :
    driver_(driver), context_(context), optix_(optix) {
}

DriverStructures::~DriverStructures() {
    const Current current(driver_, context_);
    // nothing can be done about memory the driver will not give back
    static_cast<void>(driver_.synchronize());
    // a scene holds what it places, so each part outlives every scene that places it
    scenes_.clear();
    geometries_.clear();
    releaseTemporary();
}

DriverStructures::Part::~Part() {
    const Current current(*driver, context);
    // nothing can be done about memory the driver will not give back
    if (output != 0) {
        static_cast<void>(driver->free(output));
    }
    for (const CUdeviceptr address : memory) {
        static_cast<void>(driver->free(address));
    }
}

std::uint64_t DriverStructures::handle() const {
    return scenes_.empty() ? 0U : scenes_.back()->handle;
}

std::uint32_t DriverStructures::builtGeometries() const {
    return builtGeometries_;
}

std::uint32_t DriverStructures::updatedGeometries() const {
    return updatedGeometries_;
}

std::uint32_t DriverStructures::builtScenes() const {
    return builtScenes_;
}

OptixAccelBuildOptions DriverStructures::optionsOf(const StructuresInput & input, std::uint32_t keys) {
    OptixAccelBuildOptions out {};
    out.buildFlags = input.building == Building::Tracing ? OPTIX_BUILD_FLAG_PREFER_FAST_TRACE | OPTIX_BUILD_FLAG_ALLOW_COMPACTION :
                                                           OPTIX_BUILD_FLAG_PREFER_FAST_BUILD | OPTIX_BUILD_FLAG_ALLOW_UPDATE;
    out.operation = OPTIX_BUILD_OPERATION_BUILD;
    out.motionOptions = motionOf(input, keys);
    return out;
}

OptixBuildInput DriverStructures::geometryInput(const StructuresInput::Geometry & input, CUdeviceptr boxes, std::vector<CUdeviceptr> & buffers,
    unsigned int & flags) {
    // a triangle a cut-out chain reaches asks the filter once, and nothing else runs any-hit
    flags = input.anyHit ? OPTIX_GEOMETRY_FLAG_REQUIRE_SINGLE_ANYHIT_CALL : OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT;
    buffers.clear();
    OptixBuildInput out {};
    if (input.boxes) {
        for (std::uint32_t key = 0; key < input.keys; ++key) {
            buffers.push_back(boxes + (static_cast<CUdeviceptr>(key) * input.primitives * sizeof(OptixAabb)));
        }
        out.type = OPTIX_BUILD_INPUT_TYPE_CUSTOM_PRIMITIVES;
        out.customPrimitiveArray.aabbBuffers = buffers.data();
        out.customPrimitiveArray.numPrimitives = input.primitives;
        out.customPrimitiveArray.strideInBytes = sizeof(OptixAabb);
        out.customPrimitiveArray.flags = &flags;
        out.customPrimitiveArray.numSbtRecords = 1;
        return out;
    }
    for (const void * points : input.points) {
        buffers.push_back(std::bit_cast<CUdeviceptr>(points));
    }
    out.type = OPTIX_BUILD_INPUT_TYPE_TRIANGLES;
    out.triangleArray.vertexBuffers = buffers.data();
    out.triangleArray.numVertices = input.triangles * 3U;
    out.triangleArray.vertexFormat = OPTIX_VERTEX_FORMAT_FLOAT3;
    out.triangleArray.vertexStrideInBytes = 3U * sizeof(float);
    out.triangleArray.indexFormat = OPTIX_INDICES_FORMAT_NONE;
    out.triangleArray.flags = &flags;
    out.triangleArray.numSbtRecords = 1;
    return out;
}

std::expected<void, v3d::type::Failure> DriverStructures::geometry(const StructuresInput & input, const StructuresInput::Geometry & geometry,
    std::vector<Compacting> & compacting) {
    const boost::shared_ptr<Part> part = boost::make_shared<Part>(driver_, context_);
    if (geometry.points.size() != (geometry.boxes ? 0U : geometry.keys) || geometry.boxed.size() != std::size_t { geometry.primitives } * geometry.keys) {
        return v3d::type::fail("a geometry whose points or boxes are not one set for each key");
    }
    CUdeviceptr boxes = 0;
    if (geometry.boxes) {
        const std::expected<CUdeviceptr, v3d::type::Failure> staging = staged(geometry.boxed.data(), geometry.boxed.size() * sizeof(OptixAabb));
        if (!staging) {
            return std::unexpected(staging.error());
        }
        boxes = *staging;
    }
    std::vector<CUdeviceptr> buffers;
    unsigned int flags = 0;
    const OptixBuildInput build = geometryInput(geometry, boxes, buffers, flags);
    const OptixAccelBuildOptions options = optionsOf(input, geometry.keys);
    OptixAccelBufferSizes sizes {};
    if (const OptixResult result = optixAccelComputeMemoryUsage(optix_, &options, &build, 1, &sizes); result != OPTIX_SUCCESS) {
        return failed("sizing a geometry's build", result);
    }
    const std::expected<CUdeviceptr, v3d::type::Failure> working = temporary(sizes.tempSizeInBytes);
    if (!working) {
        return std::unexpected(working.error());
    }
    if (const CUresult result = driver_.allocate(&part->output, sizes.outputSizeInBytes); result != CUDA_SUCCESS) {
        return driver_.failed("allocating a geometry's structure", result);
    }
    part->bytes = sizes.outputSizeInBytes;
    // a part is held once its memory is, so a build that fails gives it back
    geometries_.push_back(part);
    ++builtGeometries_;
    OptixAccelEmitDesc emitted {};
    const bool compacts = input.building == Building::Tracing;
    if (compacts) {
        const std::expected<CUdeviceptr, v3d::type::Failure> size = temporary(sizeof(std::uint64_t));
        if (!size) {
            return std::unexpected(size.error());
        }
        emitted.result = *size;
        emitted.type = OPTIX_PROPERTY_TYPE_COMPACTED_SIZE;
        compacting.push_back(Compacting { .part = part, .size = *size });
    }
    if (const OptixResult result = optixAccelBuild(optix_, nullptr, &options, &build, 1, *working, sizes.tempSizeInBytes, part->output, part->bytes,
            &part->handle, compacts ? &emitted : nullptr, compacts ? 1U : 0U);
        result != OPTIX_SUCCESS) {
        return failed("building a geometry", result);
    }
    return {};
}

std::expected<void, v3d::type::Failure> DriverStructures::refit(const StructuresInput & input, const StructuresInput::Geometry & geometry, Part & part) {
    if (geometry.boxes || geometry.points.size() != geometry.keys) {
        return v3d::type::fail("a refit of a geometry that is not a mesh with points for each key");
    }
    std::vector<CUdeviceptr> buffers;
    unsigned int flags = 0;
    const OptixBuildInput build = geometryInput(geometry, 0, buffers, flags);
    OptixAccelBuildOptions options = optionsOf(input, geometry.keys);
    options.operation = OPTIX_BUILD_OPERATION_UPDATE;
    OptixAccelBufferSizes sizes {};
    if (const OptixResult result = optixAccelComputeMemoryUsage(optix_, &options, &build, 1, &sizes); result != OPTIX_SUCCESS) {
        return failed("sizing a mesh's refit", result);
    }
    const std::expected<CUdeviceptr, v3d::type::Failure> working = temporary(sizes.tempUpdateSizeInBytes);
    if (!working) {
        return std::unexpected(working.error());
    }
    ++updatedGeometries_;
    if (const OptixResult result = optixAccelBuild(optix_, nullptr, &options, &build, 1, *working, sizes.tempUpdateSizeInBytes, part.output, part.bytes,
            &part.handle, nullptr, 0);
        result != OPTIX_SUCCESS) {
        return failed("refitting a mesh", result);
    }
    return {};
}

std::expected<void, v3d::type::Failure> DriverStructures::placedBy(const StructuresInput & input, const StructuresInput::Scene & scene, Part & part,
    std::vector<OptixTraversableHandle> & placed) {
    // every motion transform the scene places, one after another at OptiX's alignment
    std::vector<std::size_t> offsets;
    std::size_t transforms = 0;
    for (const StructuresInput::Instance & instance : scene.instances) {
        offsets.push_back(transforms);
        if (instance.srts > 1U) {
            transforms = alignedTo(transforms + kSrtKeys + (std::size_t { instance.srts } * sizeof(OptixSRTData)), OPTIX_TRANSFORM_BYTE_ALIGNMENT);
        }
    }
    std::vector<std::byte> motion(transforms);
    placed.clear();
    for (std::size_t i = 0; i < scene.instances.size(); ++i) {
        const StructuresInput::Instance & instance = scene.instances[i];
        const std::vector<boost::shared_ptr<Part>> & from = instance.scene ? scenes_ : geometries_;
        if (instance.prototype >= from.size()) {
            return v3d::type::fail("a scene that places what is not built before it");
        }
        part.placed.push_back(from[instance.prototype]);
        placed.push_back(from[instance.prototype]->handle);
        if (instance.srts > 1U) {
            OptixSRTMotionTransform header {};
            header.child = placed.back();
            header.motionOptions = motionOf(input, instance.srts);
            std::memcpy(&motion[offsets[i]], &header, kSrtKeys);
            for (std::uint32_t key = 0; key < instance.srts; ++key) {
                const OptixSRTData data = srtOf(input.srts.at(instance.srt + key));
                std::memcpy(&motion[offsets[i] + kSrtKeys + (key * sizeof(OptixSRTData))], &data, sizeof(data));
            }
        }
    }
    if (transforms == 0U) {
        return {};
    }
    CUdeviceptr address = 0;
    if (const CUresult result = driver_.allocate(&address, transforms); result != CUDA_SUCCESS) {
        return driver_.failed("allocating a scene's motion transforms", result);
    }
    part.memory.push_back(address);
    if (const CUresult result = driver_.toDevice(address, motion.data(), transforms); result != CUDA_SUCCESS) {
        return driver_.failed("copying a scene's motion transforms to the GPU", result);
    }
    for (std::size_t i = 0; i < scene.instances.size(); ++i) {
        if (scene.instances[i].srts <= 1U) {
            continue;
        }
        if (const OptixResult result = optixConvertPointerToTraversableHandle(optix_, address + offsets[i], OPTIX_TRAVERSABLE_TYPE_SRT_MOTION_TRANSFORM, &placed[i]);
            result != OPTIX_SUCCESS) {
            return failed("making a motion transform's handle", result);
        }
    }
    return {};
}

std::vector<OptixInstance> DriverStructures::instancesOf(const StructuresInput & input, const StructuresInput::Scene & scene,
    const std::vector<OptixTraversableHandle> & placed) {
    // a moving instance's transform is its motion transform's, so its own holds still
    const StructuresInput::Instance still {};
    std::vector<OptixInstance> instances;
    for (std::size_t i = 0; i < scene.instances.size(); ++i) {
        const StructuresInput::Instance & instance = scene.instances[i];
        OptixInstance held {};
        const auto & matrix = instance.srts > 1U ? still.matrix : instance.matrix;
        std::copy(std::begin(matrix), std::end(matrix), std::begin(held.transform));
        held.instanceId = instance.id;
        // a mesh's hits run the first hit group, and boxes the second
        held.sbtOffset = !instance.scene && input.geometries.at(instance.prototype).boxes ? 1U : 0U;
        held.visibilityMask = instance.mask & 0xffU;
        held.flags = instance.solid ? OPTIX_INSTANCE_FLAG_DISABLE_ANYHIT : OPTIX_INSTANCE_FLAG_NONE;
        held.traversableHandle = placed[i];
        instances.push_back(held);
    }
    return instances;
}

std::expected<void, v3d::type::Failure> DriverStructures::scene(const StructuresInput & input, const StructuresInput::Scene & scene) {
    const boost::shared_ptr<Part> part = boost::make_shared<Part>(driver_, context_);
    std::vector<OptixTraversableHandle> placed;
    if (std::expected<void, v3d::type::Failure> placing = placedBy(input, scene, *part, placed); !placing) {
        return placing;
    }
    const std::vector<OptixInstance> instances = instancesOf(input, scene, placed);
    const std::expected<CUdeviceptr, v3d::type::Failure> staging = staged(instances.data(), instances.size() * sizeof(OptixInstance));
    if (!staging) {
        return std::unexpected(staging.error());
    }
    OptixBuildInput build {};
    build.type = OPTIX_BUILD_INPUT_TYPE_INSTANCES;
    build.instanceArray.instances = *staging;
    build.instanceArray.numInstances = static_cast<unsigned int>(instances.size());
    const OptixAccelBuildOptions options = optionsOf(input, 1);
    OptixAccelBufferSizes sizes {};
    if (const OptixResult result = optixAccelComputeMemoryUsage(optix_, &options, &build, 1, &sizes); result != OPTIX_SUCCESS) {
        return failed("sizing a scene's build", result);
    }
    const std::expected<CUdeviceptr, v3d::type::Failure> working = temporary(sizes.tempSizeInBytes);
    if (!working) {
        return std::unexpected(working.error());
    }
    if (const CUresult result = driver_.allocate(&part->output, sizes.outputSizeInBytes); result != CUDA_SUCCESS) {
        return driver_.failed("allocating a scene's structure", result);
    }
    part->bytes = sizes.outputSizeInBytes;
    // a part is held once its memory is, so a build that fails gives it back
    scenes_.push_back(part);
    ++builtScenes_;
    std::vector<Compacting> compacting;
    OptixAccelEmitDesc emitted {};
    const bool compacts = input.building == Building::Tracing;
    if (compacts) {
        const std::expected<CUdeviceptr, v3d::type::Failure> size = temporary(sizeof(std::uint64_t));
        if (!size) {
            return std::unexpected(size.error());
        }
        emitted.result = *size;
        emitted.type = OPTIX_PROPERTY_TYPE_COMPACTED_SIZE;
        compacting.push_back(Compacting { .part = part, .size = *size });
    }
    if (const OptixResult result = optixAccelBuild(optix_, nullptr, &options, &build, 1, *working, sizes.tempSizeInBytes, part->output, part->bytes,
            &part->handle, compacts ? &emitted : nullptr, compacts ? 1U : 0U);
        result != OPTIX_SUCCESS) {
        return failed("building a scene", result);
    }
    // a scene that places this one names its handle, which compacting changes
    return compact(compacting);
}

std::expected<void, v3d::type::Failure> DriverStructures::compact(const std::vector<Compacting> & compacting) {
    if (compacting.empty()) {
        return {};
    }
    if (const CUresult result = driver_.synchronize(); result != CUDA_SUCCESS) {
        return driver_.failed("building OptiX's structures", result);
    }
    std::vector<CUdeviceptr> replaced;
    std::expected<void, v3d::type::Failure> out {};
    for (const Compacting & each : compacting) {
        std::uint64_t size = 0;
        if (const CUresult result = driver_.toHost(&size, each.size, sizeof(size)); result != CUDA_SUCCESS) {
            out = driver_.failed("reading a structure's compacted size", result);
            break;
        }
        if (size >= each.part->bytes) {
            continue;
        }
        CUdeviceptr smaller = 0;
        if (const CUresult result = driver_.allocate(&smaller, size); result != CUDA_SUCCESS) {
            out = driver_.failed("allocating a compacted structure", result);
            break;
        }
        OptixTraversableHandle handle = 0;
        if (const OptixResult result = optixAccelCompact(optix_, nullptr, each.part->handle, smaller, size, &handle); result != OPTIX_SUCCESS) {
            static_cast<void>(driver_.free(smaller));
            out = failed("compacting a structure", result);
            break;
        }
        replaced.push_back(std::exchange(each.part->output, smaller));
        each.part->bytes = size;
        each.part->handle = handle;
    }
    // the structures compacted from are read until the compacts end
    if (const CUresult result = driver_.synchronize(); result != CUDA_SUCCESS && out) {
        out = driver_.failed("compacting OptiX's structures", result);
    }
    for (const CUdeviceptr address : replaced) {
        static_cast<void>(driver_.free(address));
    }
    return out;
}

std::expected<CUdeviceptr, v3d::type::Failure> DriverStructures::staged(const void * from, std::size_t bytes) {
    const std::expected<CUdeviceptr, v3d::type::Failure> out = temporary(bytes);
    if (!out || bytes == 0U) {
        return out;
    }
    if (const CUresult result = driver_.toDevice(*out, from, bytes); result != CUDA_SUCCESS) {
        return driver_.failed("copying " + std::to_string(bytes) + " bytes for OptiX's build", result);
    }
    return out;
}

std::expected<CUdeviceptr, v3d::type::Failure> DriverStructures::temporary(std::size_t bytes) {
    CUdeviceptr address = 0;
    if (bytes == 0U) {
        return address;
    }
    if (const CUresult result = driver_.allocate(&address, bytes); result != CUDA_SUCCESS) {
        return driver_.failed("allocating " + std::to_string(bytes) + " bytes for OptiX's build", result);
    }
    temporary_.push_back(address);
    return address;
}

void DriverStructures::releaseTemporary() noexcept {
    for (const CUdeviceptr address : temporary_) {
        static_cast<void>(driver_.free(address));
    }
    temporary_.clear();
}

};  // namespace v3d::moya::device::cuda::internal
