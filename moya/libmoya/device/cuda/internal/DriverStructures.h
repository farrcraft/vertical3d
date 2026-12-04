/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cuda.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::cuda::internal {

/**
 * OptiX's acceleration structures of a scene, built through a context on a GPU's primary context:
 * its geometries and its scenes. Each geometry and scene is held with the memory it was built
 * into, and structures built after these may hold some of them too, or refit a mesh in place. The
 * last to hold one gives back its memory.
 *
 * Structures built for tracing are compacted once built. Those built for updating are not, and a
 * mesh among them can be refit.
 **/
class DriverStructures final : public Structures {
 public:
    /**
     * Builds every geometry, then every scene in order, as StructuresInput says, and holds or
     * refits what the input names of the earlier structures. The caller makes the context current.
     *
     * @param earlier the structures the input's kept and updated indices name, or null
     * @return the structures, or why OptiX did not build them
     **/
    static std::expected<Structures *, v3d::type::Failure> build(const Driver & driver, CUcontext context, OptixDeviceContext optix,
        const StructuresInput & input, DriverStructures * earlier);

    DriverStructures(const Driver & driver, CUcontext context, OptixDeviceContext optix);
    DriverStructures(const DriverStructures &) = delete;
    DriverStructures & operator=(const DriverStructures &) = delete;
    DriverStructures(DriverStructures &&) = delete;
    DriverStructures & operator=(DriverStructures &&) = delete;
    ~DriverStructures() override;

    std::uint64_t handle() const override;
    std::uint32_t builtGeometries() const override;
    std::uint32_t updatedGeometries() const override;
    std::uint32_t builtScenes() const override;

 private:
    /**
     * A geometry or a scene of OptiX's, the memory it was built into and the motion transforms it
     * places, and what a scene places, which lives as long as it does. Deleting it gives back the
     * memory, with the GPU's context current.
     **/
    struct Part {
        Part(const Driver & driver, CUcontext context) : driver(&driver), context(context) {
        }
        Part(const Part &) = delete;
        Part & operator=(const Part &) = delete;
        Part(Part &&) = delete;
        Part & operator=(Part &&) = delete;
        ~Part();

        const Driver * driver;
        CUcontext context;
        OptixTraversableHandle handle { 0 };

        /** The structure, and how many bytes it holds. **/
        CUdeviceptr output { 0 };
        std::size_t bytes { 0 };

        /** The memory of its motion transforms. **/
        std::vector<CUdeviceptr> memory;
        std::vector<boost::shared_ptr<const Part>> placed;
    };

    /** A structure built for tracing, and where OptiX wrote the size it compacts to. **/
    struct Compacting {
        boost::shared_ptr<Part> part;
        CUdeviceptr size { 0 };
    };

    /** The options a structure of the input is built with, and whether it moves over keys. **/
    static OptixAccelBuildOptions optionsOf(const StructuresInput & input, std::uint32_t keys);

    /**
     * A geometry's build input, over buffers of each key's points or boxes that outlive it.
     *
     * @param boxes the GPU's address of the input's boxes, one key after another
     * @param buffers filled with each key's buffer, which the build input names
     * @param flags the geometry's flags, which the build input names
     **/
    static OptixBuildInput geometryInput(const StructuresInput::Geometry & input, CUdeviceptr boxes, std::vector<CUdeviceptr> & buffers, unsigned int & flags);

    /** Builds a geometry anew, for compacting when built for tracing. **/
    std::expected<void, v3d::type::Failure> geometry(const StructuresInput & input, const StructuresInput::Geometry & geometry,
        std::vector<Compacting> & compacting);

    /** Refits an earlier mesh in place to the geometry's points. **/
    std::expected<void, v3d::type::Failure> refit(const StructuresInput & input, const StructuresInput::Geometry & geometry, Part & part);

    /** Keeps, refits or builds each geometry, and compacts those built for tracing. **/
    std::expected<void, v3d::type::Failure> geometries(const StructuresInput & input, const DriverStructures * earlier);

    /** Keeps or builds each scene of the input, after every geometry. **/
    std::expected<void, v3d::type::Failure> scenes(const StructuresInput & input, const DriverStructures * earlier);

    /**
     * The handle of what each instance of a scene places, which is its motion transform when it
     * moves. The motion transforms are built in memory the scene's part holds.
     **/
    std::expected<void, v3d::type::Failure> placedBy(const StructuresInput & input, const StructuresInput::Scene & scene, Part & part,
        std::vector<OptixTraversableHandle> & placed);

    /** OptiX's instances of a scene, each placing the handle given for it. **/
    static std::vector<OptixInstance> instancesOf(const StructuresInput & input, const StructuresInput::Scene & scene,
        const std::vector<OptixTraversableHandle> & placed);

    /** Builds a scene anew, after all it places, compacted when built for tracing. **/
    std::expected<void, v3d::type::Failure> scene(const StructuresInput & input, const StructuresInput::Scene & scene);

    /** Compacts structures built for tracing, once their builds have ended. **/
    std::expected<void, v3d::type::Failure> compact(const std::vector<Compacting> & compacting);

    /** GPU memory holding a copy of bytes, given back once the structures are built. **/
    std::expected<CUdeviceptr, v3d::type::Failure> staged(const void * from, std::size_t bytes);

    /** GPU memory given back once the structures are built. **/
    std::expected<CUdeviceptr, v3d::type::Failure> temporary(std::size_t bytes);

    /** Gives back every temporary allocation. **/
    void releaseTemporary() noexcept;

    /** A failure with what an OptiX build was doing and OptiX's reason. **/
    static std::unexpected<v3d::type::Failure> failed(const std::string & doing, OptixResult result);

    const Driver & driver_;
    CUcontext context_;
    OptixDeviceContext optix_;
    std::vector<boost::shared_ptr<Part>> geometries_;
    std::vector<boost::shared_ptr<Part>> scenes_;
    std::vector<CUdeviceptr> temporary_;
    std::uint32_t builtGeometries_ { 0 };
    std::uint32_t updatedGeometries_ { 0 };
    std::uint32_t builtScenes_ { 0 };
};

};  // namespace v3d::moya::device::cuda::internal
