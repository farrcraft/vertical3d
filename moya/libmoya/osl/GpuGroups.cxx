/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/GpuGroups.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/DeviceGroups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

GpuGroups::GpuGroups(device::Device & device, const Library & library, const boost::shared_ptr<ShadingSystem> & system, Link link)
    : device_(device), library_(library), system_(system), link_(std::move(link)) {
}

std::expected<void, v3d::type::Failure> GpuGroups::build(const std::vector<boost::shared_ptr<const Group>> & groups, const scene::Scene & scene,
    const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const texture::Textures * textures,
    const std::vector<texture::Request> & images) {
    placed_.reset();
    groups_.clear();
    if (groups.empty()) {
        callables_.reset();
        if (linked_) {
            linked_ = false;
            return link_(device::cuda::CallablesInput {});
        }
        return {};
    }
    std::expected<Callables, v3d::type::Failure> made = Callables::make(system_, groups, callables_ ? &*callables_ : nullptr);
    if (!made) {
        return std::unexpected(made.error());
    }
    callables_.emplace(std::move(*made));
    if (std::expected<void, v3d::type::Failure> linked = link_(callables_->input()); !linked) {
        return std::unexpected(linked.error());
    }
    linked_ = true;
    placed_.emplace(device_, library_, *callables_, scene, surfaces, primvarNames, textures, images);
    groups_ = groups;
    return {};
}

void GpuGroups::release() {
    placed_.reset();
}

void GpuGroups::label(const std::vector<std::string> & labels) {
    if (placed_) {
        placed_->label(labels);
    }
}

const kernel::osl::Groups * GpuGroups::groups() const {
    return placed_ ? placed_->groups() : nullptr;
}

std::vector<Callables::Unrun> GpuGroups::unrun() const {
    return callables_ ? callables_->unrun() : std::vector<Callables::Unrun> {};
}

std::vector<boost::shared_ptr<const Group>> GpuGroups::runs() const {
    if (!placed_ || !callables_) {
        return {};
    }
    std::vector<boost::shared_ptr<const Group>> out = groups_;
    const std::vector<kernel::osl::Group> & tables = callables_->groups();
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i >= tables.size() || tables[i].callable < kernel::osl::kFirstGroupCallable) {
            out[i].reset();
        }
    }
    return out;
}

};  // namespace v3d::moya::osl
