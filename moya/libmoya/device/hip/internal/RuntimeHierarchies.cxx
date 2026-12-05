/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/hip/internal/RuntimeHierarchies.h>

#include <hip/hip_runtime_api.h>
#include <hiprt/hiprt.h>
#include <hiprt/hiprt_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/internal/Runtime.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::hip::internal {

namespace {

/** Hierarchies built for tracing, not for building fast. **/
hiprtBuildOptions options() {
    hiprtBuildOptions out {};
    out.buildFlags = hiprtBuildFlagBitPreferHighQualityBuild;
    return out;
}

/** A frame as HIP RT holds it. **/
hiprtFrameSRT frameOf(const HierarchiesInput::Frame & frame) {
    hiprtFrameSRT out;
    out.rotation = hiprtFloat4 { frame.axis[0], frame.axis[1], frame.axis[2], frame.angle };
    out.scale = hiprtFloat3 { frame.scale[0], frame.scale[1], frame.scale[2] };
    out.shear = hiprtFloat3 { frame.shear[0], frame.shear[1], frame.shear[2] };
    out.translation = hiprtFloat3 { frame.translation[0], frame.translation[1], frame.translation[2] };
    out.time = frame.time;
    return out;
}

};  // namespace

std::expected<Hierarchies *, v3d::type::Failure> RuntimeHierarchies::build(const Runtime & runtime, hiprtContext context, const HierarchiesInput & input,
    const RuntimeHierarchies * earlier) {
    auto * out = new RuntimeHierarchies(runtime, context);  // NOLINT(cppcoreguidelines-owning-memory)
    std::expected<void, v3d::type::Failure> built {};
    if (const hiprtError error = hiprtCreateFuncTable(context, kTypes, 1, out->table_); error != hiprtSuccess) {
        built = failed("making the table of custom functions", error);
    }
    for (std::uint32_t type = 0; built && type < kTypes; ++type) {
        if (const hiprtError error = hiprtSetFuncTable(context, out->table_, type, 0, hiprtFuncDataSet {}); error != hiprtSuccess) {
            built = failed("filling the table of custom functions", error);
        }
    }
    // a kept index names a part of the earlier hierarchies, which has to exist
    const auto keeps = [&](std::uint32_t kept, const std::vector<boost::shared_ptr<const Part>> & parts) {
        return earlier != nullptr && kept < parts.size();
    };
    for (const HierarchiesInput::Geometry & geometry : input.geometries) {
        if (!built) {
            break;
        }
        if (geometry.kept == kNew) {
            built = out->geometry(geometry);
        } else if (keeps(geometry.kept, earlier->geometries_)) {
            out->geometries_.push_back(earlier->geometries_[geometry.kept]);
        } else {
            built = v3d::type::fail("a geometry kept from hierarchies that do not hold it");
        }
    }
    for (const HierarchiesInput::Scene & scene : input.scenes) {
        if (!built) {
            break;
        }
        if (scene.kept == kNew) {
            built = out->scene(scene, input.frames);
        } else if (keeps(scene.kept, earlier->scenes_)) {
            out->scenes_.push_back(earlier->scenes_[scene.kept]);
        } else {
            built = v3d::type::fail("a scene kept from hierarchies that do not hold it");
        }
    }
    if (built) {
        if (const hipError_t result = runtime.synchronize(); result != hipSuccess) {
            built = runtime.failed("building HIP RT's hierarchies", result);
        }
    }
    if (!built) {
        delete out;  // NOLINT(cppcoreguidelines-owning-memory)
        return std::unexpected(built.error());
    }
    out->releaseTemporary();
    return out;
}

RuntimeHierarchies::RuntimeHierarchies(const Runtime & runtime, hiprtContext context) : runtime_(runtime), context_(context) {
}

RuntimeHierarchies::~RuntimeHierarchies() {
    // nothing can be done about memory HIP RT or the runtime will not give back
    static_cast<void>(runtime_.synchronize());
    // a scene holds what it places, so each part outlives every scene that places it
    scenes_.clear();
    geometries_.clear();
    if (table_ != nullptr) {
        static_cast<void>(hiprtDestroyFuncTable(context_, table_));
    }
    releaseTemporary();
}

RuntimeHierarchies::Part::~Part() {
    // nothing can be done about memory HIP RT or the runtime will not give back
    if (scene != nullptr) {
        static_cast<void>(hiprtDestroyScene(context, scene));
    }
    if (geometry != nullptr) {
        static_cast<void>(hiprtDestroyGeometry(context, geometry));
    }
    for (void * address : memory) {
        static_cast<void>(runtime->free(address));
    }
}

void * RuntimeHierarchies::scene() const {
    return scenes_.empty() ? nullptr : scenes_.back()->scene;
}

void * RuntimeHierarchies::functions() const {
    return table_;
}

std::uint32_t RuntimeHierarchies::builtGeometries() const {
    return builtGeometries_;
}

std::uint32_t RuntimeHierarchies::builtScenes() const {
    return builtScenes_;
}

std::expected<void *, v3d::type::Failure> RuntimeHierarchies::keep(Part & part, const void * from, std::size_t bytes) {
    void * address = nullptr;
    if (bytes == 0) {
        return address;
    }
    if (const hipError_t result = runtime_.allocate(&address, bytes); result != hipSuccess) {
        return runtime_.failed("allocating " + std::to_string(bytes) + " bytes for HIP RT", result);
    }
    part.memory.push_back(address);
    // the runtime's copy takes its source as writable, though it only reads it
    if (const hipError_t result = runtime_.toDevice(address, const_cast<void *>(from), bytes); result != hipSuccess) {  // NOLINT(cppcoreguidelines-pro-type-const-cast)
        return runtime_.failed("copying " + std::to_string(bytes) + " bytes for HIP RT", result);
    }
    return address;
}

std::expected<void *, v3d::type::Failure> RuntimeHierarchies::temporary(std::size_t bytes) {
    void * address = nullptr;
    if (bytes == 0) {
        return address;
    }
    if (const hipError_t result = runtime_.allocate(&address, bytes); result != hipSuccess) {
        return runtime_.failed("allocating " + std::to_string(bytes) + " bytes for HIP RT's build", result);
    }
    temporary_.push_back(address);
    return address;
}

void RuntimeHierarchies::releaseTemporary() {
    for (void * address : temporary_) {
        static_cast<void>(runtime_.free(address));
    }
    temporary_.clear();
}

std::expected<void, v3d::type::Failure> RuntimeHierarchies::geometry(const HierarchiesInput::Geometry & input) {
    const boost::shared_ptr<Part> part = boost::make_shared<Part>(runtime_, context_);
    hiprtGeometryBuildInput build {};
    build.geomType = input.type == kSolid ? hiprtInvalidValue : input.type;
    if (input.points != nullptr) {
        build.type = hiprtPrimitiveTypeTriangleMesh;
        build.primitive.triangleMesh.vertices = const_cast<void *>(input.points);  // NOLINT(cppcoreguidelines-pro-type-const-cast) - HIP RT only reads them
        build.primitive.triangleMesh.vertexCount = input.triangles * 3U;
        build.primitive.triangleMesh.vertexStride = 3U * sizeof(float);
        build.primitive.triangleMesh.triangleCount = input.triangles;
    } else {
        const std::expected<void *, v3d::type::Failure> boxes = keep(*part, input.boxes.data(), input.boxes.size() * sizeof(HierarchiesInput::Box));
        if (!boxes) {
            return std::unexpected(boxes.error());
        }
        build.type = hiprtPrimitiveTypeAABBList;
        build.primitive.aabbList.aabbs = *boxes;
        build.primitive.aabbList.aabbCount = static_cast<std::uint32_t>(input.boxes.size());
        build.primitive.aabbList.aabbStride = sizeof(HierarchiesInput::Box);
    }
    std::size_t bytes = 0;
    if (const hiprtError error = hiprtGetGeometryBuildTemporaryBufferSize(context_, build, options(), bytes); error != hiprtSuccess) {
        return failed("sizing a geometry's build", error);
    }
    const std::expected<void *, v3d::type::Failure> working = temporary(bytes);
    if (!working) {
        return std::unexpected(working.error());
    }
    if (const hiprtError error = hiprtCreateGeometry(context_, build, options(), part->geometry); error != hiprtSuccess) {
        return failed("making a geometry", error);
    }
    // a part is held once made, so a build that fails waits for the GPU before destroying it
    geometries_.push_back(part);
    ++builtGeometries_;
    if (const hiprtError error = hiprtBuildGeometry(context_, hiprtBuildOperationBuild, build, options(), *working, nullptr, part->geometry); error != hiprtSuccess) {
        return failed("building a geometry", error);
    }
    return {};
}

std::expected<void, v3d::type::Failure> RuntimeHierarchies::scene(const HierarchiesInput::Scene & input, const std::vector<HierarchiesInput::Frame> & frames) {
    const boost::shared_ptr<Part> part = boost::make_shared<Part>(runtime_, context_);
    std::vector<hiprtInstance> instances;
    std::vector<hiprtTransformHeader> headers;
    std::vector<std::uint32_t> masks;
    std::vector<hiprtFrameSRT> placed;
    for (const HierarchiesInput::Instance & instance : input.instances) {
        hiprtInstance held {};
        if (instance.scene) {
            held.type = hiprtInstanceTypeScene;
            part->placed.push_back(scenes_.at(instance.prototype));
            held.scene = part->placed.back()->scene;
        } else {
            held.type = hiprtInstanceTypeGeometry;
            part->placed.push_back(geometries_.at(instance.prototype));
            held.geometry = part->placed.back()->geometry;
        }
        instances.push_back(held);
        headers.push_back(hiprtTransformHeader { .frameIndex = static_cast<std::uint32_t>(placed.size()), .frameCount = instance.frames });
        masks.push_back(instance.mask);
        for (std::uint32_t frame = 0; frame < instance.frames; ++frame) {
            placed.push_back(frameOf(frames.at(instance.frame + frame)));
        }
    }
    const auto instanceMemory = keep(*part, instances.data(), instances.size() * sizeof(hiprtInstance));
    const auto headerMemory = keep(*part, headers.data(), headers.size() * sizeof(hiprtTransformHeader));
    const auto maskMemory = keep(*part, masks.data(), masks.size() * sizeof(std::uint32_t));
    const auto frameMemory = keep(*part, placed.data(), placed.size() * sizeof(hiprtFrameSRT));
    for (const auto * kept : { &instanceMemory, &headerMemory, &maskMemory, &frameMemory }) {
        if (!*kept) {
            return std::unexpected(kept->error());
        }
    }
    hiprtSceneBuildInput build {};
    build.instances = *instanceMemory;
    build.instanceTransformHeaders = *headerMemory;
    build.instanceFrames = *frameMemory;
    build.instanceMasks = *maskMemory;
    build.instanceCount = static_cast<std::uint32_t>(instances.size());
    build.frameCount = static_cast<std::uint32_t>(placed.size());
    build.frameType = hiprtFrameTypeSRT;
    std::size_t bytes = 0;
    if (const hiprtError error = hiprtGetSceneBuildTemporaryBufferSize(context_, build, options(), bytes); error != hiprtSuccess) {
        return failed("sizing a scene's build", error);
    }
    const std::expected<void *, v3d::type::Failure> working = temporary(bytes);
    if (!working) {
        return std::unexpected(working.error());
    }
    if (const hiprtError error = hiprtCreateScene(context_, build, options(), part->scene); error != hiprtSuccess) {
        return failed("making a scene", error);
    }
    // a part is held once made, so a build that fails waits for the GPU before destroying it
    scenes_.push_back(part);
    ++builtScenes_;
    if (const hiprtError error = hiprtBuildScene(context_, hiprtBuildOperationBuild, build, options(), *working, nullptr, part->scene); error != hiprtSuccess) {
        return failed("building a scene", error);
    }
    return {};
}

std::unexpected<v3d::type::Failure> RuntimeHierarchies::failed(const std::string & doing, hiprtError error) {
    return v3d::type::fail(doing + " failed with HIP RT's error " + std::to_string(static_cast<int>(error)));
}

};  // namespace v3d::moya::device::hip::internal
