/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/rib/Parameters.h>
#include <api/rib/requests/LightSource.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Objects.h"
#include "Sampled.h"
#include "Warnings.h"

namespace v3d::moya::ri::internal {

/**
 * The lights a world makes from RI's light shaders, and the instances each one lights.
 *
 * `pointlight`, `distantlight` and `spotlight` are the scene::build::Light of the same terms, so
 * that a point's radiant intensity is RI's intensity. Each points down its `to` from its
 * `from`. `ambientlight` is a dome of its colour that shadows nothing and that the camera does
 * not see. Another light shader is logged and makes no light. An area light makes a mesh light of
 * a geometry.
 *
 * RenderMan's `PxrRectLight`, `PxrDiskLight`, `PxrSphereLight`, `PxrCylinderLight`,
 * `PxrDistantLight` and `PxrDomeLight` become the UsdLux light of the same shape, with
 * RenderMan's parameters under UsdLux's names. A RenderMan light faces its +z, and a dome's pole
 * is its +z, so each light's transformation is turned onto UsdLux's axes. `PxrMeshLight` makes
 * a mesh light of a geometry, as an area light does.
 **/
class Lights final {
 public:
    /** The scene, the objects and the warnings outlive the lights. **/
    Lights(scene::Scene * scene, Objects * objects, Warnings * warnings, const boost::shared_ptr<v3d::log::Logger> & logger);

    /**
     * Forget the lights and the instances they lit, for a new world. Objects::clear() removes
     * the lights from the scene.
     **/
    void clear();

    /**
     * Make the light a LightSource request names, at a transformation.
     *
     * @param name what the light is called before it is made unique
     * @return whether a light was made, so that it is on
     **/
    bool source(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters,
        const std::string & name, const Sampled & transformation);

    /**
     * Whether Illuminate can turn a light on or off. A light whose shader made nothing is
     * ignored, and a handle no light holds is logged once.
     **/
    bool named(const std::string & handle);

    /** Record an instance that is lit, and the lights that are on for it. **/
    void lit(const scene::Handle & instance, const std::set<std::string> & on);

    /**
     * Make the light a RenderMan Light request names, at a transformation.
     *
     * @param name what the light is called before it is made unique
     * @return whether a light was made, so that it is on
     **/
    bool renderman(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters,
        const std::string & name, const Sampled & transformation);

    /**
     * Make a mesh light of a geometry, from the light shader that names it and its parameters:
     * `PxrMeshLight`'s, or an area light's.
     *
     * @param name what the light is called before it is made unique
     **/
    void glow(const scene::Handle & geometry, const std::string & shader, const std::string & name,
        const v3d::rib::ParameterList & parameters, const Sampled & transformation);

    /**
     * Give each light the instances it lit. A light that lit every instance keeps `includeRoot`.
     * Any other clears it and names the instances made while it was on, which may be none.
     **/
    void finish();

 private:
    /** A light the world made, and the instances made while it was on. **/
    struct Light {
        scene::Handle light{};
        std::vector<scene::Handle> lit{};
    };

    /** RenderMan's distant light's default intensity, where UsdLux's is one. **/
    static constexpr float kDistantIntensity = 50000.0F;

    /** A point a light's parameters give, or the fallback when they give none. **/
    static glm::vec3 pointOf(const v3d::rib::ParameterList & parameters, const std::string & name, const glm::vec3 & fallback);

    /** A light to make: its kind, where it is in its own space, and its parameters. **/
    struct Placed {
        std::string kind{};
        glm::mat4 placement { 1.0F };
        scene::build::Parameters parameters{};
    };

    /**
     * Make a light at a transformation, in the light group its request's parameters name.
     *
     * @param name what the light is called before it is made unique
     **/
    scene::Handle place(const Placed & light, const std::string & name, const v3d::rib::ParameterList & parameters,
        const Sampled & transformation);

    /** A number RenderMan names, its UsdLux name, and whether UsdLux's is an integer. **/
    struct Renamed {
        const char * from;
        const char * to;
        bool integer;
    };

    /**
     * Keep a light made under a handle. The handle then names it, whether or not an earlier
     * light failed under it.
     **/
    void keep(const std::string & handle, const scene::Handle & made);

    /** Give a light the light group its request's `"string lightGroup"` names, if any. **/
    void grouped(const scene::Handle & made, const v3d::rib::ParameterList & parameters);

    /** Give a light of a kind each RenderMan parameter a request holds, by its UsdLux name. **/
    void rename(const scene::Handle & made, const std::string & kind, const v3d::rib::ParameterList & parameters);

    scene::Scene * scene_;
    Objects * objects_;
    Warnings * warnings_;
    boost::shared_ptr<v3d::log::Logger> logger_;

    std::map<std::string, Light> lights_;
    /** The handles of lights a scene declared and nothing was made of. **/
    std::set<std::string> unmade_;
    /** How many lit instances the world holds. **/
    std::size_t instances_ { 0 };
};

};  // namespace v3d::moya::ri::internal
