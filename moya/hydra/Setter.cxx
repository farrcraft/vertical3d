/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Setter.h"

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

Setter::Setter(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger) : scene_(scene), logger_(logger) {
}

bool Setter::reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    scene::build::Parameters given = parameters;
    for (const auto & [name, value] : set) {
        const auto named = [&name](const auto & parameter) { return parameter.first == name; };
        if (std::ranges::none_of(parameters, named)) {
            given.emplace_back(name, scene_.schema().fallback(kind, name));
        }
    }
    return assign(object, set, given);
}

bool Setter::assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    bool edited = false;
    for (const auto & [name, value] : parameters) {
        const auto held = set.find(name);
        if (held != set.end() && held->second == value) {
            continue;
        }
        try {
            scene_.set(object, name, value);
        } catch (const std::invalid_argument & refused) {
            // a setting's value outside a parameter's choices is refused by the scene
            warn("hdMoya could not set " + name + " - " + refused.what());
            continue;
        }
        set.insert_or_assign(name, value);
        edited = true;
    }
    return edited;
}

void Setter::warn(const std::string & text) {
    if (warned_.insert(text).second) {
        logger_->get()->warn("{}", text);
    }
}

};  // namespace v3d::moya::hydra
