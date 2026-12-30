/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/rib/Parameters.h>
#include <api/rib/Sampling.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/CropWindow.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/ReadArchive.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

#include "Sampled.h"
#include "Warnings.h"

namespace v3d::moya::ri::internal {

/**
 * The scene's options and camera, from RI's options and camera requests. Both objects are made
 * with this, named `options` and `camera`, so a scene that names neither has RI's defaults. It
 * keeps the size a caller sets, which a Format does not change, and the three search paths, which
 * a new one's `&` stands for.
 **/
class Frame final {
 public:
    /** @param scene made with scene::kinds(), which outlives this, as the warnings do **/
    Frame(scene::Scene * scene, Warnings * warnings, const boost::shared_ptr<v3d::log::Logger> & logger);

    /**
     * Set the size of the picture whatever a Format says. A Format still sets the pixel aspect
     * ratio.
     *
     * @return false, changing nothing, when a side is below 1 or above largestResolution
     **/
    bool resolution(int width, int height);

    /** A side of zero is RI's default, 320 by 240. **/
    void format(const v3d::rib::requests::Format & request);
    void frameAspectRatio(float aspect);
    void screenWindow(const v3d::rib::requests::ScreenWindow & request);
    void cropWindow(const v3d::rib::requests::CropWindow & request);

    /**
     * `"perspective"` or `"orthographic"`, with a perspective one's `"fov"`. Another projection
     * is logged once and changes nothing.
     **/
    void projection(const std::string & name, const v3d::rib::ParameterList & parameters);
    void clipping(const v3d::rib::requests::Clipping & request);
    void depthOfField(const v3d::rib::requests::DepthOfField & request);
    void shutter(const v3d::rib::requests::Shutter & request);

    /** The samples per pixel are the two counts multiplied. **/
    void pixelSamples(const glm::uvec2 & samples);
    void pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth);
    void pixelVariance(float variation);

    /**
     * `"searchpath"`'s `"texture"`, `"shader"` and `"archive"` set the three search paths, each `&`
     * standing for the path before. `"limits"`'s `"texturememory"` sets the texture memory in
     * kilobytes, and `"trace"`'s `"maxdepth"` the paths' depth. A value out of range is
     * logged, and changes nothing. `"moya"`'s `"denoise"` and `"deepTolerance"` set the options of
     * those names, and its `"device"` sets the device, `cpu` or `gpu`, logging any other once. Its
     * `"guiding"` and `"mnee"` are 1 for any number but 0, and its `"guidingLimit"`,
     * `"mneeInterfaces"` and `"mneeIterations"` are counts from 0, an out of range count logged.
     * `"limits"`' `"bucketsize"` and `"gridsize"` are passed over, and any other parameter is
     * logged once.
     **/
    void option(const std::string & name, const v3d::rib::ParameterList & parameters);

    /**
     * `"raytrace"` and `"hidden"` are passed over, since both name the renderer's default and moya
     * renders by path tracing alone. Another hider is logged once, and so is each parameter.
     **/
    void hider(const std::string & name, const v3d::rib::ParameterList & parameters);

    /**
     * `PxrBackgroundDisplayFilter` sets the background to its `"color backgroundColor"`, black by
     * default. Another display filter is logged once.
     **/
    void displayFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters);

    /**
     * RI's `background` imager sets the background to its `"color background"`, black by default.
     * Another imager is logged once.
     **/
    void imager(const std::string & name, const v3d::rib::ParameterList & parameters);

    void frameBegin(int frame);

    /** Place the camera at WorldBegin's transformation, from world space to camera space. **/
    void worldBegin(const Sampled & camera);

    /**
     * The shader search path the requests have set, which the options hold once the scene applies
     * its edits.
     **/
    const std::string & shaderSearchPath() const;

    /**
     * Where the archive a request names is: in the first directory of the archive search path that
     * holds it, or else in the directory of the file that names it. A stream of no name stands in
     * the folder moya runs from. Nothing when no such file exists.
     **/
    std::optional<std::string> archive(const v3d::rib::requests::ReadArchive & request) const;

 private:
    /** RI's default picture, which a side of zero in a Format asks for. **/
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 240;

    /** Set each parameter a builder gives an object. **/
    void set(const scene::Handle & object, const scene::build::Parameters & parameters);

    /** The parameters of `Option "moya"`, moya's own options. **/
    void moyaOption(const v3d::rib::ParameterList & parameters);

    /** Set the background to a colour parameter, black when it is not given. **/
    void background(const v3d::rib::ParameterList & parameters, const std::string & colour);

    /** A search path as RI gives it, with each `&` replaced by the path it replaces. **/
    static std::string searchPath(const std::string & given, const std::string & previous);

    scene::Scene * scene_;
    Warnings * warnings_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    scene::Handle options_;
    scene::Handle camera_;

    /** The size resolution() set, which a Format does not change. **/
    std::optional<glm::ivec2> resolution_;

    /** The texture search path the options hold, which a new one's `&` stands for. **/
    std::string textureSearchPath_;

    /** The shader search path the options hold, which a new one's `&` stands for. **/
    std::string shaderSearchPath_;

    /** The archive search path. The scene does not hold it, since only a read uses it. **/
    std::string archiveSearchPath_;
};

};  // namespace v3d::moya::ri::internal
