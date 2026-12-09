/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Group.h>

#include <api/type/Failure.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <numeric>
#include <utility>
#include <vector>

namespace v3d::moya::osl {

Group::Group(const library::Module * module, library::internal::Shading * shading, library::internal::Group * group,
    const std::vector<std::uint32_t> & floats) : module_(module), shading_(shading), group_(group), floats_(floats) {
}

Group::~Group() {
    close();
}

Group::Group(Group && other) noexcept
    : module_(std::exchange(other.module_, nullptr)), shading_(std::exchange(other.shading_, nullptr)), group_(std::exchange(other.group_, nullptr)),
      floats_(std::move(other.floats_)) {
}

Group & Group::operator=(Group && other) noexcept {
    if (this != &other) {
        close();
        module_ = std::exchange(other.module_, nullptr);
        shading_ = std::exchange(other.shading_, nullptr);
        group_ = std::exchange(other.group_, nullptr);
        floats_ = std::move(other.floats_);
    }
    return *this;
}

void Group::close() noexcept {
    if (group_ == nullptr) {
        return;
    }
    module_->endGroup(shading_, group_);
    group_ = nullptr;
}

const std::vector<std::uint32_t> & Group::floats() const {
    return floats_;
}

std::size_t Group::size() const {
    return std::accumulate(floats_.begin(), floats_.end(), std::size_t { 0 });
}

std::expected<std::vector<float>, v3d::type::Failure> Group::run(const library::Point & point, const library::Services & services) const {
    std::vector<float> out(size(), 0.0F);
    if (module_->execute(shading_, group_, &point, &services, out.data(), out.size()) == 0U) {
        return v3d::type::fail("OSL did not run the group");
    }
    return out;
}

};  // namespace v3d::moya::osl
