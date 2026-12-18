/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Setter.h"

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "prim/Motion.h"

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

Setter::Setter(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger) : scene_(scene), logger_(logger) {
}

bool Setter::reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    return reassignAll(object, kind, set, parameters);
}

bool Setter::assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    return assignAll(object, set, parameters);
}

bool Setter::reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Samples> & set, const prim::Sampled & parameters) {
    return reassignAll(object, kind, set, parameters);
}

bool Setter::assign(const scene::Handle & object, std::map<std::string, scene::Samples> & set, const prim::Sampled & parameters) {
    return assignAll(object, set, parameters);
}

void Setter::put(const scene::Handle & object, const std::string & name, const scene::Value & value) {
    scene_.set(object, name, value);
}

void Setter::put(const scene::Handle & object, const std::string & name, const scene::Samples & samples) {
    if (samples.times.empty()) {
        scene_.set(object, name, samples.values.front());
    } else {
        scene_.set(object, name, samples.times, samples.values);
    }
}

template <typename Held>
bool Setter::reassignAll(const scene::Handle & object, const std::string & kind, std::map<std::string, Held> & set, const std::vector<std::pair<std::string, Held>> & parameters) {
    std::vector<std::pair<std::string, Held>> given = parameters;
    for (const auto & [name, value] : set) {
        const auto named = [&name](const auto & parameter) { return parameter.first == name; };
        if (std::ranges::none_of(parameters, named)) {
            const scene::Value fallback = scene_.schema().fallback(kind, name);
            if constexpr (std::is_same_v<Held, scene::Samples>) {
                given.emplace_back(name, scene::Samples { .times = {}, .values = { fallback } });
            } else {
                given.emplace_back(name, fallback);
            }
        }
    }
    return assignAll(object, set, given);
}

template <typename Held>
bool Setter::assignAll(const scene::Handle & object, std::map<std::string, Held> & set, const std::vector<std::pair<std::string, Held>> & parameters) {
    bool edited = false;
    for (const auto & [name, value] : parameters) {
        const auto held = set.find(name);
        if (held != set.end() && held->second == value) {
            continue;
        }
        try {
            put(object, name, value);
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
