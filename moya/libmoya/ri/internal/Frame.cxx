/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Frame.h"

#include <api/log/Logger.h>
#include <api/rib/Parameters.h>
#include <api/rib/Sampling.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/CropWindow.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Sampled.h"
#include "Warnings.h"

namespace v3d::moya::ri::internal {

Frame::Frame(scene::Scene * scene, Warnings * warnings, const boost::shared_ptr<v3d::log::Logger> & logger) :
    scene_(scene), warnings_(warnings), logger_(logger) {
    options_ = scene_->create("options", "options");
    camera_ = scene_->create("camera", "camera");
    scene_->set(options_, "camera", scene::Value::handle(camera_));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the path given, then the path it replaces
std::string Frame::searchPath(const std::string & given, const std::string & previous) {
    std::string path;
    for (const char letter : given) {
        if (letter == '&') {
            path += previous;
        } else {
            path += letter;
        }
    }
    return path;
}

bool Frame::inIntegers(float value, float least) {
    return value >= least && value <= static_cast<float>(std::numeric_limits<std::int32_t>::max());
}

bool Frame::resolution(int width, int height) {
    if (!v3d::rib::resolution(static_cast<float>(width)) || !v3d::rib::resolution(static_cast<float>(height))) {
        return false;
    }
    resolution_ = glm::ivec2(width, height);
    scene_->set(options_, "resolution", scene::Value::integers({ width, height }));
    return true;
}

void Frame::format(const v3d::rib::requests::Format & request) {
    if (!resolution_) {
        const int width = request.width == 0 ? kWidth : static_cast<int>(request.width);
        const int height = request.height == 0 ? kHeight : static_cast<int>(request.height);
        scene_->set(options_, "resolution", scene::Value::integers({ width, height }));
    }
    scene_->set(options_, "pixelAspect", scene::Value::number(request.pixelAspect));
}

void Frame::frameAspectRatio(float aspect) {
    scene_->set(options_, "frameAspect", scene::Value::number(aspect));
}

void Frame::screenWindow(const v3d::rib::requests::ScreenWindow & request) {
    scene_->set(camera_, "screen", scene::Value::floats({ request.left, request.right, request.bottom, request.top }));
}

void Frame::cropWindow(const v3d::rib::requests::CropWindow & request) {
    scene_->set(options_, "crop", scene::Value::floats({ request.xmin, request.xmax, request.ymin, request.ymax }));
}

void Frame::projection(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name != "perspective" && name != "orthographic") {
        warnings_->once("projection " + name, "moya's camera is perspective or orthographic, so Projection \"" + name + "\" changes nothing");
        return;
    }
    scene_->set(camera_, "projection", scene::Value::string(name));
    if (parameters.has("fov")) {
        scene_->set(camera_, "fov", scene::Value::number(parameters.number("fov", 0.0F)));
    }
}

void Frame::clipping(const v3d::rib::requests::Clipping & request) {
    scene_->set(camera_, "near", scene::Value::number(request.hither));
    scene_->set(camera_, "far", scene::Value::number(request.yon));
}

void Frame::depthOfField(const v3d::rib::requests::DepthOfField & request) {
    scene_->set(camera_, "fstop", scene::Value::number(request.fstop));
    scene_->set(camera_, "focalLength", scene::Value::number(request.focalLength));
    scene_->set(camera_, "focalDistance", scene::Value::number(request.focalDistance));
}

void Frame::shutter(const v3d::rib::requests::Shutter & request) {
    scene_->set(camera_, "shutter", scene::Value::floats({ request.open, request.close }));
}

void Frame::pixelSamples(const glm::uvec2 & samples) {
    scene_->set(options_, "samples", scene::Value::integer(static_cast<std::int32_t>(samples.x * samples.y)));
}

void Frame::pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth) {
    scene_->set(options_, "filter", scene::Value::string(v3d::rib::filterName(filter)));
    scene_->set(options_, "filterWidth", scene::Value::floats({ xwidth, ywidth }));
}

void Frame::pixelVariance(float variation) {
    scene_->set(options_, "noiseThreshold", scene::Value::number(variation));
}

void Frame::option(const std::string & name, const v3d::rib::ParameterList & parameters) {
    static const std::map<std::string, std::set<std::string>> kRead { { "searchpath", { "texture", "shader" } },
        { "moya", { "denoise", "deepTolerance" } }, { "limits", { "texturememory", "bucketsize", "gridsize" } }, { "trace", { "maxdepth" } } };
    const auto read = kRead.find(name);
    warnings_->unread("Option", name, parameters, read == kRead.end() ? std::set<std::string> {} : read->second);

    if (name == "trace" && parameters.has("maxdepth")) {
        const float depth = parameters.number("maxdepth", 0.0F);
        if (!inIntegers(depth, 0.0F)) {
            warnings_->once("maxdepth", "Option \"trace\" \"maxdepth\" has to be from 0 to the most an integer holds, so it changes nothing");
        } else {
            // checked: within an integer's range, as the test above holds it
            scene_->set(options_, "maxDepth", scene::Value::integer(static_cast<std::int32_t>(depth)));
        }
    }
    if (name == "searchpath" && parameters.has("texture")) {
        textureSearchPath_ = searchPath(parameters.string("texture"), textureSearchPath_);
        scene_->set(options_, "textureSearchPath", scene::Value::string(textureSearchPath_));
    }
    if (name == "searchpath" && parameters.has("shader")) {
        shaderSearchPath_ = searchPath(parameters.string("shader"), shaderSearchPath_);
        scene_->set(options_, "shaderSearchPath", scene::Value::string(shaderSearchPath_));
    }
    if (name == "moya" && parameters.has("denoise")) {
        scene_->set(options_, "denoise", scene::Value::integer(parameters.number("denoise", 0.0F) != 0.0F ? 1 : 0));
    }
    if (name == "moya" && parameters.has("deepTolerance")) {
        scene_->set(options_, "deepTolerance", scene::Value::number(parameters.number("deepTolerance", 0.0F)));
    }
    if (name == "limits" && parameters.has("texturememory")) {
        const float kilobytes = parameters.number("texturememory", 0.0F);
        if (!inIntegers(kilobytes, 1.0F)) {
            warnings_->once("texturememory", "Option \"limits\" \"texturememory\" has to be from 1 to the most an integer holds, so it changes nothing");
            return;
        }
        // checked: within an integer's range, as the test above holds it
        scene_->set(options_, "textureMemory", scene::Value::integer(static_cast<std::int32_t>(kilobytes)));
    }
}

void Frame::hider(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name != "raytrace" && name != "hidden") {
        warnings_->once("hider " + name, "moya renders by path tracing alone, so Hider \"" + name + "\" changes nothing");
    }
    warnings_->unread("Hider", name, parameters, {});
}

void Frame::displayFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) {
    if (request.type != "PxrBackgroundDisplayFilter") {
        warnings_->once("display filter " + request.type, "moya runs no display filter " + request.type + ", so it changes nothing");
        return;
    }
    background(parameters, "backgroundColor");
}

void Frame::imager(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name.empty()) {
        return;
    }
    if (name != "background") {
        warnings_->once("imager " + name, "moya runs no imager " + name + ", so it changes nothing");
        return;
    }
    background(parameters, "background");
}

void Frame::background(const v3d::rib::ParameterList & parameters, const std::string & colour) {
    glm::vec3 given(0.0F);
    if (parameters.has(colour) && parameters.floats(colour).size() >= 3U) {
        const std::vector<float> & floats = parameters.floats(colour);
        given = glm::vec3 { floats[0], floats[1], floats[2] };
    }
    scene_->set(options_, "background", scene::Value::colours({ given }));
}

void Frame::frameBegin(int frame) {
    scene_->set(options_, "frame", scene::Value::integer(frame));
}

void Frame::worldBegin(const Sampled & camera) {
    camera.set(scene_, camera_, "transform", logger_);
}

};  // namespace v3d::moya::ri::internal
