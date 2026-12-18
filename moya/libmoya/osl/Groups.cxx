/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Groups.h>

#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Globals.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

Groups::Groups(std::vector<boost::shared_ptr<const Group>> groups, const scene::Scene & scene, const kernel::surface::Surfaces & surfaces,
    const std::vector<std::string> & primvarNames, const Tracer & tracer, const texture::Textures * textures, const std::vector<texture::Request> & images)
    : groups_(std::move(groups)), services_(scene, surfaces, primvarNames, tracer, textures, images) {
}

void Groups::label(const std::vector<std::string> & labels) {
    services_.label(labels);
}

std::uint32_t Groups::run(const void * groups, std::uint32_t group, const kernel::surface::Surfaces * surfaces, const kernel::surface::ShadingPoint * point,
    const float * inputs, std::uint32_t count, float * out, std::uint32_t size) noexcept {
    try {
        const auto & self = *static_cast<const Groups *>(groups);
        if (group >= self.groups_.size() || !self.groups_[group]) {
            return 0U;
        }
        const library::Point at = globalsOf(*surfaces, *point);
        return self.groups_[group]->run(at, self.services_.table(), std::span<const float>(inputs, count), std::span<float>(out, size)) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

};  // namespace v3d::moya::osl
