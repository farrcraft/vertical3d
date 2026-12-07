/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <map>
#include <set>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

/**
 * Sets the parameters of the scene's objects from what a prim gives, only where a value changed,
 * and logs each warning once.
 *
 * **The caller keeps what was set on each object**, as a map of parameter names to values, and
 * gives it back on each call. A parameter set to the value it holds edits nothing.
 **/
class Setter final {
 public:
    Setter(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger);

    /**
     * Sets the parameters whose values changed, and sets each parameter set before and not given
     * now back to its fallback. Whether any changed.
     **/
    bool reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters);

    /**
     * Sets the parameters whose values changed. A value the scene refuses is logged and left
     * out. Whether any changed.
     **/
    bool assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters);

    /** Logs a warning once for each text. **/
    void warn(const std::string & text);

 private:
    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    std::set<std::string> warned_;
};

};  // namespace v3d::moya::hydra
