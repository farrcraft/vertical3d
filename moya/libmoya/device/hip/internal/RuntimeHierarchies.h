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
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::device::hip::internal {

/**
 * HIP RT's hierarchies of a scene, built through a context: its geometries, its scenes, the
 * table of custom functions, and the memory they were built from, which is kept for as long as
 * they are.
 **/
class RuntimeHierarchies final : public Hierarchies {
 public:
    /**
     * Builds every geometry, then every scene in order, as HierarchiesInput says. A mesh is a
     * triangle mesh and a list of boxes a custom geometry. Each instance's frames are its keys.
     *
     * @return the hierarchies, or why HIP RT did not build them
     **/
    static std::expected<Hierarchies *, v3d::type::Failure> build(const Runtime & runtime, hiprtContext context, const HierarchiesInput & input);

    RuntimeHierarchies(const Runtime & runtime, hiprtContext context);
    RuntimeHierarchies(const RuntimeHierarchies &) = delete;
    RuntimeHierarchies & operator=(const RuntimeHierarchies &) = delete;
    RuntimeHierarchies(RuntimeHierarchies &&) = delete;
    RuntimeHierarchies & operator=(RuntimeHierarchies &&) = delete;
    ~RuntimeHierarchies() override;

    void * scene() const override;
    void * functions() const override;

 private:
    /** Device memory holding a copy of bytes, which these hierarchies keep. **/
    std::expected<void *, v3d::type::Failure> keep(const void * from, std::size_t bytes);

    /** Builds one geometry. **/
    std::expected<void, v3d::type::Failure> geometry(const HierarchiesInput::Geometry & input);

    /** Builds one scene over the geometries and the scenes built before it. **/
    std::expected<void, v3d::type::Failure> scene(const HierarchiesInput::Scene & input, const std::vector<HierarchiesInput::Frame> & frames);

    /** A failure with what was being done and HIP RT's error. **/
    static std::unexpected<v3d::type::Failure> failed(const std::string & doing, hiprtError error);

    const Runtime & runtime_;
    hiprtContext context_;
    hiprtFuncTable table_ { nullptr };
    std::vector<hiprtGeometry> geometries_;
    std::vector<hiprtScene> scenes_;
    std::vector<void *> memory_;
};

};  // namespace v3d::moya::device::hip::internal
