/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "prim/Motion.h"

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

/**
 * Sets the parameters of the scene's objects from what a prim gives, only where a value changed,
 * and logs each warning once.
 *
 * **The caller keeps what was set on each object**, as a map of parameter names to values or to
 * samples over the shutter, and gives it back on each call. A parameter set to the value it holds
 * edits nothing.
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

    /** reassign() for parameters that may move over the shutter, kept as samples. **/
    bool reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Samples> & set, const prim::Sampled & parameters);

    /**
     * assign() for parameters that may move over the shutter. Samples with no times set the
     * parameter's one value, and any others set it at each time.
     **/
    bool assign(const scene::Handle & object, std::map<std::string, scene::Samples> & set, const prim::Sampled & parameters);

    /** Logs a warning once for each text. **/
    void warn(const std::string & text);

 private:
    /** Sets a parameter, as one value or as samples. **/
    void put(const scene::Handle & object, const std::string & name, const scene::Value & value);
    void put(const scene::Handle & object, const std::string & name, const scene::Samples & samples);

    /** What both kinds of reassign() and assign() do, over values or samples. **/
    template <typename Held>
    bool reassignAll(const scene::Handle & object, const std::string & kind, std::map<std::string, Held> & set, const std::vector<std::pair<std::string, Held>> & parameters);
    template <typename Held>
    bool assignAll(const scene::Handle & object, std::map<std::string, Held> & set, const std::vector<std::pair<std::string, Held>> & parameters);

    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    std::set<std::string> warned_;
};

};  // namespace v3d::moya::hydra
