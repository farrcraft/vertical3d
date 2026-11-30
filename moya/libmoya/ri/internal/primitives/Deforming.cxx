/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deforming.h"

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Shape.h"

namespace v3d::moya::ri::internal::primitives {

Deforming::Deforming(scene::Scene * scene, Warnings * warnings, const boost::shared_ptr<v3d::log::Logger> & logger, const std::string & basis) :
    scene_(scene), warnings_(warnings), logger_(logger), basis_(basis) {
}

void Deforming::clear() {
    prototype_ = scene::Handle {};
    samples_.clear();
}

void Deforming::begin(const scene::Handle & prototype, const Shape & shape) {
    prototype_ = prototype;
    samples_.clear();
    const scene::Kind & kind = scene_->schema().kind(prototype.kind);
    for (const auto & [name, value] : shape.parameters) {
        const auto declared = std::find_if(kind.parameters.begin(), kind.parameters.end(),
            [&name](const scene::Declaration & each) { return each.name == name; });
        if (declared != kind.parameters.end() && declared->motion) {
            samples_[name].push_back(value);
        }
    }
}

void Deforming::end(const std::vector<float> & times) {
    if (!prototype_.valid()) {
        return;
    }
    for (const auto & [name, values] : samples_) {
        const std::size_t count = std::min(values.size(), times.size());
        if (count < 2) {
            continue;
        }
        const std::vector<float> at(times.begin(), times.begin() + static_cast<std::ptrdiff_t>(count));
        const std::vector<scene::Value> poses(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(count));
        if (const std::expected<void, v3d::type::Failure> taken = scene_->admits(prototype_, name, at, poses); !taken) {
            logger_->get()->warn("a deforming primitive's poses differ in their points or its times are not in order, so it keeps its first pose - {}",
                taken.error().reason);
            continue;
        }
        scene_->set(prototype_, name, at, poses);
    }
    clear();
}

v3d::rib::Accepted Deforming::shaped(const Shape & shape) {
    if (!prototype_.valid() || shape.kind != scene_->schema().kind(prototype_.kind).name) {
        warnings_->once("deform " + shape.kind, "a pose of a different primitive inside a motion block is left out");
        return {};
    }
    if (samples_.empty()) {
        warnings_->once("deform still " + shape.kind, "a " + shape.request + " holds nothing that moves, so a later pose of it inside a motion block is left out");
        return {};
    }
    for (const auto & [name, value] : shape.parameters) {
        const auto found = samples_.find(name);
        if (found != samples_.end()) {
            found->second.push_back(value);
        }
    }
    return {};
}

const std::string & Deforming::cubicBasis() const {
    return basis_;
}

Warnings * Deforming::warnings() {
    return warnings_;
}

};  // namespace v3d::moya::ri::internal::primitives
