/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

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

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::hip::internal {

/**
 * HIP RT's hierarchies of a scene, built through a context: its geometries, its scenes and the
 * table of custom functions. Each geometry and scene is held with the memory it was built from,
 * and hierarchies built after these may hold some of them too. The last to hold one destroys it.
 **/
class RuntimeHierarchies final : public Hierarchies {
 public:
    /**
     * Builds every geometry, then every scene in order, as HierarchiesInput says, and holds what
     * the input keeps of the earlier hierarchies. A mesh is a triangle mesh and a list of boxes a
     * custom geometry. Each instance's frames are its keys.
     *
     * @param earlier the hierarchies the input's kept indices name, or null
     * @return the hierarchies, or why HIP RT did not build them
     **/
    static std::expected<Hierarchies *, v3d::type::Failure> build(const Runtime & runtime, hiprtContext context, const HierarchiesInput & input,
        const RuntimeHierarchies * earlier);

    RuntimeHierarchies(const Runtime & runtime, hiprtContext context);
    RuntimeHierarchies(const RuntimeHierarchies &) = delete;
    RuntimeHierarchies & operator=(const RuntimeHierarchies &) = delete;
    RuntimeHierarchies(RuntimeHierarchies &&) = delete;
    RuntimeHierarchies & operator=(RuntimeHierarchies &&) = delete;
    ~RuntimeHierarchies() override;

    void * scene() const override;
    void * functions() const override;
    std::uint32_t builtGeometries() const override;
    std::uint32_t builtScenes() const override;

 private:
    /**
     * A geometry or a scene of HIP RT's, the device memory it was built from, and what a scene
     * places, which lives as long as it does. Deleting it destroys it and gives back the memory.
     **/
    struct Part {
        Part(const Runtime & runtime, hiprtContext context) : runtime(&runtime), context(context) {
        }
        Part(const Part &) = delete;
        Part & operator=(const Part &) = delete;
        Part(Part &&) = delete;
        Part & operator=(Part &&) = delete;
        ~Part();

        const Runtime * runtime;
        hiprtContext context;
        hiprtGeometry geometry { nullptr };
        hiprtScene scene { nullptr };
        std::vector<void *> memory;
        std::vector<boost::shared_ptr<const Part>> placed;
    };

    /** Device memory holding a copy of bytes, kept as long as the part is. **/
    std::expected<void *, v3d::type::Failure> keep(Part & part, const void * from, std::size_t bytes);

    /** Device memory a build works in, given back once every build has ended. **/
    std::expected<void *, v3d::type::Failure> temporary(std::size_t bytes);

    /** Gives back the memory builds worked in. **/
    void releaseTemporary();

    /** Builds one geometry. **/
    std::expected<void, v3d::type::Failure> geometry(const HierarchiesInput::Geometry & input);

    /** Builds one scene over the geometries and the scenes before it. **/
    std::expected<void, v3d::type::Failure> scene(const HierarchiesInput::Scene & input, const std::vector<HierarchiesInput::Frame> & frames);

    /** A failure with what was being done and HIP RT's error. **/
    static std::unexpected<v3d::type::Failure> failed(const std::string & doing, hiprtError error);

    const Runtime & runtime_;
    hiprtContext context_;
    hiprtFuncTable table_ { nullptr };
    std::vector<boost::shared_ptr<const Part>> geometries_;
    std::vector<boost::shared_ptr<const Part>> scenes_;
    std::vector<void *> temporary_;
    std::uint32_t builtGeometries_ { 0 };
    std::uint32_t builtScenes_ { 0 };
};

};  // namespace v3d::moya::device::hip::internal
