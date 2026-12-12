/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/DeviceGroups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

/**
 * Gives a GPU's pipelines their callables, in place of those they held, as
 * device::gpu::CudaDevice::callables() does. It fails, and leaves the callables as they were, when
 * a module does not compile or a callable is not found.
 **/
using Link = std::function<std::expected<void, v3d::type::Failure>(const device::cuda::CallablesInput & input)>;

/**
 * A render's groups of OSL shaders as a CUDA GPU runs them, from one build of the render to the
 * next. Each build makes the groups again for OptiX, links them into the GPU's pipelines and
 * places their tables and the scene in the GPU's memory. A group the build before made again is
 * kept as it was made.
 **/
class GpuGroups final {
 public:
    /**
     * @param device the device whose memory holds the groups, which outlives this
     * @param library the library moya_osl, which outlives this
     * @param system a shading system ShadingSystem::makeOptix() made
     * @param link what gives the GPU's pipelines their callables
     **/
    GpuGroups(device::Device & device, const Library & library, const boost::shared_ptr<ShadingSystem> & system, Link link);

    ~GpuGroups() = default;
    GpuGroups(const GpuGroups &) = delete;
    GpuGroups & operator=(const GpuGroups &) = delete;
    GpuGroups(GpuGroups &&) = delete;
    GpuGroups & operator=(GpuGroups &&) = delete;

    /**
     * Makes the groups of a build again, links them and places them, in place of those placed
     * before. Given no groups, it takes the pipelines' callables away.
     *
     * @param groups each group, by its number, made for the CPU
     * @param scene the scene the services read, as DeviceGroups reads it
     * @param surfaces the surfaces in the device's memory, which outlive the groups placed
     * @param primvarNames the name of each primvar the surfaces hold, by its number
     * @param textures the textures a lookup reads, or null for none
     * @param images every image the textures hold, by its number in their catalog
     * @return nothing, or why the GPU runs none of the groups: OSL holds no operations or
     *         services compiled to PTX, or the callables were not linked. groups() is then null.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> build(const std::vector<boost::shared_ptr<const Group>> & groups, const scene::Scene & scene,
        const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const texture::Textures * textures = nullptr,
        const std::vector<texture::Request> & images = {});

    /** Lets the groups placed go, before the surfaces they read are. groups() is then null. **/
    void release();

    /** Gives the render's labels to the groups placed, as DeviceGroups::label() does. **/
    void label(const std::vector<std::string> & labels);

    /** The groups placed in the device's memory, or null when none are. **/
    const kernel::osl::Groups * groups() const;

    /** Each group the GPU does not run, but for a displacement's, as the last build made them. **/
    std::vector<Callables::Unrun> unrun() const;

    /**
     * Each group of the last build as the CPU made it, by its number, with null in place of each
     * the GPU does not run, a displacement's among them, or none while groups() is null. The host
     * shades a light through these, so that what it finds a light emits is what the GPU shades.
     **/
    std::vector<boost::shared_ptr<const Group>> runs() const;

 private:
    device::Device & device_;
    const Library & library_;
    boost::shared_ptr<ShadingSystem> system_;
    Link link_;
    std::vector<boost::shared_ptr<const Group>> groups_;
    std::optional<Callables> callables_;
    bool linked_ { false };
    std::optional<DeviceGroups> placed_;
};

};  // namespace v3d::moya::osl
