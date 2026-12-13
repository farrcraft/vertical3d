/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Group.h>

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Origin.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <numeric>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

Group::Group(const library::Module * module, library::internal::Shading * shading, library::internal::Group * group,
    const std::vector<std::uint32_t> & floats, std::uint32_t inputs) : module_(module), shading_(shading), group_(group), floats_(floats), inputs_(inputs) {
}

Group::~Group() {
    close();
}

Group::Group(Group && other) noexcept
    : module_(std::exchange(other.module_, nullptr)), shading_(std::exchange(other.shading_, nullptr)), group_(std::exchange(other.group_, nullptr)),
      floats_(std::move(other.floats_)), inputs_(other.inputs_), attributes_(std::move(other.attributes_)), unknown_(other.unknown_),
      textures_(std::move(other.textures_)), unknownTextures_(other.unknownTextures_), text_(std::move(other.text_)), emits_(other.emits_),
      encloses_(other.encloses_), subsurfaces_(other.subsurfaces_), integers_(std::move(other.integers_)), integerInputs_(std::move(other.integerInputs_)),
      origin_(std::move(other.origin_)), held_(std::move(other.held_)) {
}

Group & Group::operator=(Group && other) noexcept {
    if (this != &other) {
        close();
        module_ = std::exchange(other.module_, nullptr);
        shading_ = std::exchange(other.shading_, nullptr);
        group_ = std::exchange(other.group_, nullptr);
        floats_ = std::move(other.floats_);
        inputs_ = other.inputs_;
        attributes_ = std::move(other.attributes_);
        unknown_ = other.unknown_;
        textures_ = std::move(other.textures_);
        unknownTextures_ = other.unknownTextures_;
        text_ = std::move(other.text_);
        emits_ = other.emits_;
        encloses_ = other.encloses_;
        subsurfaces_ = other.subsurfaces_;
        integers_ = std::move(other.integers_);
        integerInputs_ = std::move(other.integerInputs_);
        origin_ = std::move(other.origin_);
        held_ = std::move(other.held_);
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

std::expected<std::vector<float>, v3d::type::Failure> Group::run(const library::Point & point, const library::Services & services,
    std::span<const float> inputs) const {
    std::vector<float> out(size(), 0.0F);
    if (!run(point, services, inputs, out)) {
        return v3d::type::fail("OSL did not run the group");
    }
    return out;
}

bool Group::run(const library::Point & point, const library::Services & services, std::span<const float> inputs, std::span<float> out) const noexcept {
    if (group_ == nullptr || inputs.size() != inputs_) {
        return false;
    }
    return module_->execute(shading_, group_, &point, &services, inputs.data(), inputs.size(), out.data(), out.size()) != 0U;
}

std::expected<Program, v3d::type::Failure> Group::program() const {
    Program out;
    const library::Text ptx = [](void * context, const char * text, std::size_t size) noexcept {
        static_cast<Program *>(context)->ptx.assign(text, size);
    };
    const library::Text entry = [](void * context, const char * text, std::size_t size) noexcept {
        static_cast<Program *>(context)->entry.assign(text, size);
    };
    if (group_ == nullptr || module_->program(shading_, group_, &out, ptx, entry, &out.groupdata) == 0U) {
        return v3d::type::fail("the group was not compiled for OptiX");
    }
    return out;
}

void Group::keep(boost::shared_ptr<const void> held) {
    held_ = std::move(held);
}

void Group::describe(std::string text) {
    text_ = std::move(text);
}

void Group::mayEmit(bool emits) {
    emits_ = emits;
}

void Group::mayEnclose(bool encloses) {
    encloses_ = encloses;
}

void Group::maySubsurface(bool subsurfaces) {
    subsurfaces_ = subsurfaces;
}

void Group::holdsIntegers(std::vector<std::uint32_t> integers, std::vector<std::uint32_t> inputs) {
    integers_ = std::move(integers);
    integerInputs_ = std::move(inputs);
}

void Group::madeOf(boost::shared_ptr<const Origin> origin) {
    origin_ = std::move(origin);
}

void Group::reads(std::vector<std::string> attributes, bool unknown) {
    attributes_ = std::move(attributes);
    unknown_ = unknown;
}

void Group::readsTextures(std::vector<std::string> textures, bool unknown) {
    textures_ = std::move(textures);
    unknownTextures_ = unknown;
}

};  // namespace v3d::moya::osl
