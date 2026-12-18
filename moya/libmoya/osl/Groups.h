/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

/**
 * A scene's groups of OSL shaders as the CPU runs them, by the number a program's Osl instruction
 * names each with, and the services they reach while they run.
 *
 * run() is the host function the CPU's texture access calls by its address. It makes OSL's
 * globals of the shading point, as globalsOf() makes them for a point alone, and runs the group
 * there on the calling thread. Many threads may run groups at once.
 **/
class Groups final {
 public:
    /**
     * @param groups each group, by its number
     * @param scene the scene the services read, as Services says
     * @param surfaces the surfaces the services read primvars from and shade traced hits by,
     *        whose memory outlives this
     * @param primvarNames the name of each primvar the surfaces hold, by its number
     * @param tracer what a shader's trace() traces through
     * @param textures the textures a shader's texture() reads, which outlive this, or null for none
     * @param images every image the textures hold, by its number in their catalog
     **/
    Groups(std::vector<boost::shared_ptr<const Group>> groups, const scene::Scene & scene, const kernel::surface::Surfaces & surfaces,
        const std::vector<std::string> & primvarNames, const Tracer & tracer, const texture::Textures * textures = nullptr,
        const std::vector<texture::Request> & images = {});

    ~Groups() = default;
    Groups(const Groups &) = delete;
    Groups & operator=(const Groups &) = delete;
    Groups(Groups &&) = delete;
    Groups & operator=(Groups &&) = delete;

    /**
     * Gives the render's labels, which a closure's label is numbered among, as Services::label()
     * does. No group runs while they change.
     **/
    void label(const std::vector<std::string> & labels);

    /**
     * Runs the group of a number at a shading point of the surfaces, from count floats of its
     * inputs, and writes size floats of its outputs to out.
     *
     * @param groups the Groups that runs it
     * @return 1 when the group ran, and 0, writing nothing, for a number no group has or a group
     *         that did not run
     **/
    static std::uint32_t run(const void * groups, std::uint32_t group, const kernel::surface::Surfaces * surfaces, const kernel::surface::ShadingPoint * point,
        const float * inputs, std::uint32_t count, float * out, std::uint32_t size) noexcept;

 private:
    std::vector<boost::shared_ptr<const Group>> groups_;
    Services services_;
};

};  // namespace v3d::moya::osl
