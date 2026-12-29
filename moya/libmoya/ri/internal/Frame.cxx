/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Frame.h"

#include <api/log/Logger.h>
#include <api/rib/Integers.h>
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
#include <api/type/Checked.h>
#include <moya/libmoya/scene/build/Lens.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/build/Picture.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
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

bool Frame::resolution(int width, int height) {
    if (!v3d::rib::resolution(static_cast<float>(width)) || !v3d::rib::resolution(static_cast<float>(height))) {
        return false;
    }
    resolution_ = glm::ivec2(width, height);
    set(options_, scene::build::Picture { .resolution = resolution_ }.parameters());
    return true;
}

void Frame::format(const v3d::rib::requests::Format & request) {
    scene::build::Picture picture { .pixelAspect = request.pixelAspect };
    if (!resolution_) {
        const int width = request.width == 0 ? kWidth : static_cast<int>(request.width);
        const int height = request.height == 0 ? kHeight : static_cast<int>(request.height);
        picture.resolution = glm::ivec2(width, height);
    }
    set(options_, picture.parameters());
}

void Frame::set(const scene::Handle & object, const scene::build::Parameters & parameters) {
    for (const auto & [parameter, value] : parameters) {
        scene_->set(object, parameter, value);
    }
}

void Frame::frameAspectRatio(float aspect) {
    scene_->set(options_, "frameAspect", scene::Value::number(aspect));
}

void Frame::screenWindow(const v3d::rib::requests::ScreenWindow & request) {
    set(camera_, scene::build::Lens { .screen = std::array<float, 4> { request.left, request.right, request.bottom, request.top } }.parameters());
}

void Frame::cropWindow(const v3d::rib::requests::CropWindow & request) {
    scene_->set(options_, "crop", scene::Value::floats({ request.xmin, request.xmax, request.ymin, request.ymax }));
}

void Frame::projection(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name != "perspective" && name != "orthographic") {
        warnings_->once("projection " + name, "moya's camera is perspective or orthographic, so Projection \"" + name + "\" changes nothing");
        return;
    }
    scene::build::Lens lens { .projection = name == "orthographic" ? scene::build::Lens::Projection::Orthographic : scene::build::Lens::Projection::Perspective };
    if (parameters.has("fov")) {
        lens.fov = parameters.number("fov", 0.0F);
    }
    set(camera_, lens.parameters());
}

void Frame::clipping(const v3d::rib::requests::Clipping & request) {
    set(camera_, scene::build::Lens { .clipping = glm::vec2(request.hither, request.yon) }.parameters());
}

void Frame::depthOfField(const v3d::rib::requests::DepthOfField & request) {
    const scene::build::Lens::Focus focus { .fstop = request.fstop, .focalLength = request.focalLength, .focalDistance = request.focalDistance };
    set(camera_, scene::build::Lens { .focus = focus }.parameters());
}

void Frame::shutter(const v3d::rib::requests::Shutter & request) {
    set(camera_, scene::build::Lens { .shutter = glm::vec2(request.open, request.close) }.parameters());
}

void Frame::pixelSamples(const glm::uvec2 & samples) {
    set(options_, scene::build::Picture { .samples = samples }.parameters());
}

void Frame::pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth) {
    scene_->set(options_, "filter", scene::Value::string(v3d::rib::filterName(filter)));
    scene_->set(options_, "filterWidth", scene::Value::floats({ xwidth, ywidth }));
}

void Frame::pixelVariance(float variation) {
    scene_->set(options_, "noiseThreshold", scene::Value::number(variation));
}

void Frame::option(const std::string & name, const v3d::rib::ParameterList & parameters) {
    static const std::map<std::string, std::set<std::string>> kRead { { "searchpath", { "texture", "shader", "archive" } },
        { "moya", { "denoise", "deepTolerance", "device", "guiding", "guidingLimit", "mnee", "mneeInterfaces", "mneeIterations" } },
        { "limits", { "texturememory", "bucketsize", "gridsize" } }, { "trace", { "maxdepth" } } };
    const auto read = kRead.find(name);
    warnings_->unread("Option", name, parameters, read == kRead.end() ? std::set<std::string> {} : read->second);

    if (name == "trace" && parameters.has("maxdepth")) {
        const std::optional<std::int32_t> depth =
            v3d::type::toInteger(parameters.number("maxdepth", 0.0F), { .minimum = 0, .maximum = v3d::rib::integerRange.maximum });
        if (!depth) {
            warnings_->once("maxdepth", "Option \"trace\" \"maxdepth\" has to be from 0 to the most a RIB integer holds, so it changes nothing");
        } else {
            scene_->set(options_, "maxDepth", scene::Value::integer(*depth));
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
    if (name == "searchpath" && parameters.has("archive")) {
        archiveSearchPath_ = searchPath(parameters.string("archive"), archiveSearchPath_);
    }
    if (name == "moya") {
        moyaOption(parameters);
    }
    if (name == "limits" && parameters.has("texturememory")) {
        const std::optional<std::int32_t> kilobytes =
            v3d::type::toInteger(parameters.number("texturememory", 0.0F), { .minimum = 1, .maximum = v3d::rib::integerRange.maximum });
        if (!kilobytes) {
            warnings_->once("texturememory", "Option \"limits\" \"texturememory\" has to be from 1 to the most a RIB integer holds, so it changes nothing");
            return;
        }
        scene_->set(options_, "textureMemory", scene::Value::integer(*kilobytes));
    }
}

void Frame::moyaOption(const v3d::rib::ParameterList & parameters) {
    if (parameters.has("denoise")) {
        set(options_, scene::build::Picture { .denoise = parameters.number("denoise", 0.0F) != 0.0F }.parameters());
    }
    if (parameters.has("device")) {
        const std::string device = parameters.string("device");
        if (device != "cpu" && device != "gpu") {
            warnings_->once("device", "Option \"moya\" \"device\" has to be cpu or gpu, so it changes nothing");
        } else {
            set(options_, scene::build::Picture { .device = device }.parameters());
        }
    }
    if (parameters.has("deepTolerance")) {
        scene_->set(options_, "deepTolerance", scene::Value::number(parameters.number("deepTolerance", 0.0F)));
    }
    for (const char * named : { "guiding", "mnee" }) {
        if (parameters.has(named)) {
            scene_->set(options_, named, scene::Value::integer(parameters.number(named, 0.0F) != 0.0F ? 1 : 0));
        }
    }
    for (const char * named : { "guidingLimit", "mneeInterfaces", "mneeIterations" }) {
        if (!parameters.has(named)) {
            continue;
        }
        const std::optional<std::int32_t> limit =
            v3d::type::toInteger(parameters.number(named, 0.0F), { .minimum = 0, .maximum = v3d::rib::integerRange.maximum });
        if (!limit) {
            warnings_->once(named, std::string("Option \"moya\" \"") + named + "\" has to be from 0 to the most a RIB integer holds, so it changes nothing");
        } else {
            scene_->set(options_, named, scene::Value::integer(*limit));
        }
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

const std::string & Frame::shaderSearchPath() const {
    return shaderSearchPath_;
}

std::optional<std::string> Frame::archive(const v3d::rib::requests::ReadArchive & request) const {
    const boost::filesystem::path beside = boost::filesystem::path(request.source).parent_path();
    std::vector<std::string> directories = scene::directoriesOf(archiveSearchPath_);
    directories.push_back(beside.empty() ? "." : beside.string());
    const std::optional<std::string> file = scene::found(request.name, directories);
    if (!file) {
        return std::nullopt;
    }
    // an archive that names itself through its parent directory is given the same path each time
    return boost::filesystem::path(*file).lexically_normal().generic_string();
}

void Frame::worldBegin(const Sampled & camera) {
    camera.set(scene_, camera_, "transform", logger_);
}

};  // namespace v3d::moya::ri::internal
