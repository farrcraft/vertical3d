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

std::expected<Hierarchies *, v3d::type::Failure> RuntimeHierarchies::build(const Runtime & runtime, hiprtContext context, const HierarchiesInput & input) {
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
    for (const HierarchiesInput::Geometry & geometry : input.geometries) {
        if (!built) {
            break;
        }
        built = out->geometry(geometry);
    }
    for (const HierarchiesInput::Scene & scene : input.scenes) {
        if (!built) {
            break;
        }
        built = out->scene(scene, input.frames);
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
    return out;
}

RuntimeHierarchies::RuntimeHierarchies(const Runtime & runtime, hiprtContext context) : runtime_(runtime), context_(context) {
}

RuntimeHierarchies::~RuntimeHierarchies() {
    // nothing can be done about memory HIP RT or the runtime will not give back
    static_cast<void>(runtime_.synchronize());
    for (auto scene = scenes_.rbegin(); scene != scenes_.rend(); ++scene) {
        static_cast<void>(hiprtDestroyScene(context_, *scene));
    }
    for (hiprtGeometry geometry : geometries_) {
        static_cast<void>(hiprtDestroyGeometry(context_, geometry));
    }
    if (table_ != nullptr) {
        static_cast<void>(hiprtDestroyFuncTable(context_, table_));
    }
    for (void * address : memory_) {
        static_cast<void>(runtime_.free(address));
    }
}

void * RuntimeHierarchies::scene() const {
    return scenes_.empty() ? nullptr : scenes_.back();
}

void * RuntimeHierarchies::functions() const {
    return table_;
}

std::expected<void *, v3d::type::Failure> RuntimeHierarchies::keep(const void * from, std::size_t bytes) {
    void * address = nullptr;
    if (bytes == 0) {
        return address;
    }
    if (const hipError_t result = runtime_.allocate(&address, bytes); result != hipSuccess) {
        return runtime_.failed("allocating " + std::to_string(bytes) + " bytes for HIP RT", result);
    }
    memory_.push_back(address);
    if (from != nullptr) {
        // the runtime's copy takes its source as writable, though it only reads it
        if (const hipError_t result = runtime_.toDevice(address, const_cast<void *>(from), bytes); result != hipSuccess) {  // NOLINT(cppcoreguidelines-pro-type-const-cast)
            return runtime_.failed("copying " + std::to_string(bytes) + " bytes for HIP RT", result);
        }
    }
    return address;
}

std::expected<void, v3d::type::Failure> RuntimeHierarchies::geometry(const HierarchiesInput::Geometry & input) {
    hiprtGeometryBuildInput build {};
    build.geomType = input.type == kSolid ? hiprtInvalidValue : input.type;
    if (input.points != nullptr) {
        build.type = hiprtPrimitiveTypeTriangleMesh;
        build.primitive.triangleMesh.vertices = const_cast<void *>(input.points);  // NOLINT(cppcoreguidelines-pro-type-const-cast) - HIP RT only reads them
        build.primitive.triangleMesh.vertexCount = input.triangles * 3U;
        build.primitive.triangleMesh.vertexStride = 3U * sizeof(float);
        build.primitive.triangleMesh.triangleCount = input.triangles;
    } else {
        const std::expected<void *, v3d::type::Failure> boxes = keep(input.boxes.data(), input.boxes.size() * sizeof(HierarchiesInput::Box));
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
    const std::expected<void *, v3d::type::Failure> temporary = keep(nullptr, bytes);
    if (!temporary) {
        return std::unexpected(temporary.error());
    }
    hiprtGeometry out = nullptr;
    if (const hiprtError error = hiprtCreateGeometry(context_, build, options(), out); error != hiprtSuccess) {
        return failed("making a geometry", error);
    }
    geometries_.push_back(out);
    if (const hiprtError error = hiprtBuildGeometry(context_, hiprtBuildOperationBuild, build, options(), *temporary, nullptr, out); error != hiprtSuccess) {
        return failed("building a geometry", error);
    }
    return {};
}

std::expected<void, v3d::type::Failure> RuntimeHierarchies::scene(const HierarchiesInput::Scene & input, const std::vector<HierarchiesInput::Frame> & frames) {
    std::vector<hiprtInstance> instances;
    std::vector<hiprtTransformHeader> headers;
    std::vector<std::uint32_t> masks;
    std::vector<hiprtFrameSRT> placed;
    for (const HierarchiesInput::Instance & instance : input.instances) {
        hiprtInstance held {};
        if (instance.scene) {
            held.type = hiprtInstanceTypeScene;
            held.scene = scenes_.at(instance.prototype);
        } else {
            held.type = hiprtInstanceTypeGeometry;
            held.geometry = geometries_.at(instance.prototype);
        }
        instances.push_back(held);
        headers.push_back(hiprtTransformHeader { .frameIndex = static_cast<std::uint32_t>(placed.size()), .frameCount = instance.frames });
        masks.push_back(instance.mask);
        for (std::uint32_t frame = 0; frame < instance.frames; ++frame) {
            placed.push_back(frameOf(frames.at(instance.frame + frame)));
        }
    }
    const auto instanceMemory = keep(instances.data(), instances.size() * sizeof(hiprtInstance));
    const auto headerMemory = keep(headers.data(), headers.size() * sizeof(hiprtTransformHeader));
    const auto maskMemory = keep(masks.data(), masks.size() * sizeof(std::uint32_t));
    const auto frameMemory = keep(placed.data(), placed.size() * sizeof(hiprtFrameSRT));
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
    const std::expected<void *, v3d::type::Failure> temporary = keep(nullptr, bytes);
    if (!temporary) {
        return std::unexpected(temporary.error());
    }
    hiprtScene out = nullptr;
    if (const hiprtError error = hiprtCreateScene(context_, build, options(), out); error != hiprtSuccess) {
        return failed("making a scene", error);
    }
    scenes_.push_back(out);
    if (const hiprtError error = hiprtBuildScene(context_, hiprtBuildOperationBuild, build, options(), *temporary, nullptr, out); error != hiprtSuccess) {
        return failed("building a scene", error);
    }
    return {};
}

std::unexpected<v3d::type::Failure> RuntimeHierarchies::failed(const std::string & doing, hiprtError error) {
    return v3d::type::fail(doing + " failed with HIP RT's error " + std::to_string(static_cast<int>(error)));
}

};  // namespace v3d::moya::device::hip::internal
