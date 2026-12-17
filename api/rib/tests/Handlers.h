/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Accepted.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/Sampling.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/Declare.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/Shutter.h>
#include <api/rib/requests/Sphere.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <sstream>
#include <string>
#include <vector>

/**
 * What the reader's cases share: a handler that records what it is given, and reading a source
 * from a string.
 **/
namespace v3d::rib::reading {

/**
 * Counts the requests it receives, so the reader can be tested without a renderer.
 **/
class CountingHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted version(float number) override {
        version_ = number;
        counts_["version"]++;
        return {};
    }
    v3d::rib::Accepted declare(const v3d::rib::requests::Declare & request) override {
        declared_.push_back(request.name);
        counts_["Declare"]++;
        return {};
    }
    v3d::rib::Accepted option(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)name;
        bucket_ = parameters.floats("bucketsize");
        if (parameters.has("texture")) {
            texturePath_ = parameters.string("texture");
        }
        counts_["Option"]++;
        return {};
    }
    v3d::rib::Accepted hider(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        hider_ = name;
        counts_["Hider"]++;
        return {};
    }
    v3d::rib::Accepted format(const v3d::rib::requests::Format & request) override {
        width_ = request.width;
        height_ = request.height;
        pixelAspect_ = request.pixelAspect;
        counts_["Format"]++;
        return {};
    }
    v3d::rib::Accepted projection(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        projection_ = name;
        fov_ = parameters.number("fov", 90.0F);
        counts_["Projection"]++;
        return {};
    }
    v3d::rib::Accepted clipping(const v3d::rib::requests::Clipping & request) override {
        hither_ = request.hither;
        yon_ = request.yon;
        counts_["Clipping"]++;
        return {};
    }
    v3d::rib::Accepted display(const v3d::rib::requests::Display & request, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        display_ = request.name + "|" + request.type + "|" + request.mode;
        counts_["Display"]++;
        return {};
    }
    v3d::rib::Accepted depthOfField(const v3d::rib::requests::DepthOfField & request) override {
        lens_ = glm::vec3(request.fstop, request.focalLength, request.focalDistance);
        counts_["DepthOfField"]++;
        return {};
    }
    v3d::rib::Accepted shutter(const v3d::rib::requests::Shutter & request) override {
        shutter_ = glm::vec2(request.open, request.close);
        counts_["Shutter"]++;
        return {};
    }
    v3d::rib::Accepted pixelSamples(const glm::uvec2 & samples) override {
        samples_ = samples;
        counts_["PixelSamples"]++;
        return {};
    }
    v3d::rib::Accepted pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth) override {
        filter_ = filter;
        filterWidth_ = glm::vec2(xwidth, ywidth);
        counts_["PixelFilter"]++;
        return {};
    }
    v3d::rib::Accepted pixelVariance(float variation) override {
        variance_ = variation;
        counts_["PixelVariance"]++;
        return {};
    }
    v3d::rib::Accepted motionBegin(const std::vector<float> & times) override {
        motionTimes_ = times;
        counts_["MotionBegin"]++;
        return {};
    }
    v3d::rib::Accepted motionEnd() override {
        counts_["MotionEnd"]++;
        return {};
    }
    v3d::rib::Accepted frameBegin(int frame) override {
        frame_ = frame;
        counts_["FrameBegin"]++;
        return {};
    }
    v3d::rib::Accepted frameEnd() override {
        counts_["FrameEnd"]++;
        return {};
    }
    v3d::rib::Accepted worldBegin() override {
        counts_["WorldBegin"]++;
        return {};
    }
    v3d::rib::Accepted worldEnd() override {
        counts_["WorldEnd"]++;
        return {};
    }
    v3d::rib::Accepted attributeBegin() override {
        counts_["AttributeBegin"]++;
        return {};
    }
    v3d::rib::Accepted attributeEnd() override {
        counts_["AttributeEnd"]++;
        return {};
    }
    v3d::rib::Accepted transform(const glm::mat4x4 & matrix) override {  // NOLINT(build/include_what_you_use)
        transform_ = matrix;
        counts_["Transform"]++;
        return {};
    }
    v3d::rib::Accepted concatTransform(const glm::mat4x4 & matrix) override {
        transform_ = matrix;
        counts_["ConcatTransform"]++;
        return {};
    }
    v3d::rib::Accepted translate(float dx, float dy, float dz) override {
        translate_ = glm::vec3(dx, dy, dz);
        counts_["Translate"]++;
        return {};
    }
    v3d::rib::Accepted coordinateSystem(const std::string & space) override {
        spaces_.push_back("save " + space);
        counts_["CoordinateSystem"]++;
        return {};
    }
    v3d::rib::Accepted coordSysTransform(const std::string & space) override {
        spaces_.push_back("use " + space);
        counts_["CoordSysTransform"]++;
        return {};
    }
    v3d::rib::Accepted color(const glm::vec3 & value) override {
        color_ = value;
        counts_["Color"]++;
        return {};
    }
    v3d::rib::Accepted surface(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        surface_ = name;
        roughness_ = parameters.number("roughness", -1.0F);
        counts_["Surface"]++;
        return {};
    }
    v3d::rib::Accepted displacement(const std::string & name, const v3d::rib::ParameterList & /* parameters */) override {
        displacement_ = name;
        counts_["Displacement"]++;
        return {};
    }
    v3d::rib::Accepted lightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override {
        lights_.push_back(request.shader + "|" + request.handle + "|" +
            std::to_string(parameters.number("intensity", -1.0F)));
        counts_["LightSource"]++;
        return {};
    }
    v3d::rib::Accepted illuminate(const std::string & handle, bool on) override {
        illuminated_.push_back(handle + (on ? "|on" : "|off"));
        counts_["Illuminate"]++;
        return {};
    }
    v3d::rib::Accepted imager(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        imager_ = name;
        background_ = parameters.points("background");
        counts_["Imager"]++;
        return {};
    }
    v3d::rib::Accepted attribute(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)name;
        identifier_ = parameters.string("name");
        counts_["Attribute"]++;
        return {};
    }
    v3d::rib::Accepted polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) override {
        vertices_ = vertices;
        points_ = parameters.points("P");
        colors_ = parameters.points("Cs");
        counts_["Polygon"]++;
        return {};
    }
    v3d::rib::Accepted pointsPolygons(const v3d::rib::requests::PointsPolygons & request, const v3d::rib::ParameterList & parameters) override {
        perPolygon_ = request.counts;
        indices_ = request.indices;
        points_ = parameters.points("P");
        counts_["PointsPolygons"]++;
        return {};
    }
    v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) override {
        colors_ = parameters.points("Cs");
        radius_ = request.radius;
        counts_["Sphere"]++;
        return {};
    }

    unsigned int count(const std::string & name) const {
        const std::map<std::string, unsigned int>::const_iterator found = counts_.find(name);
        return found == counts_.end() ? 0U : found->second;
    }

    std::map<std::string, unsigned int> counts_;
    std::vector<std::string> declared_;
    std::vector<std::string> lights_;
    std::vector<std::string> illuminated_;
    std::vector<std::string> spaces_;
    std::vector<glm::vec3> background_;
    std::vector<float> bucket_;
    std::string texturePath_;
    std::vector<float> motionTimes_;
    std::vector<glm::vec3> points_;
    std::vector<glm::vec3> colors_;
    std::vector<unsigned int> perPolygon_;
    std::vector<unsigned int> indices_;
    glm::mat4x4 transform_ = glm::mat4x4(1.0F);
    glm::vec3 translate_ = glm::vec3(0.0F);
    glm::vec3 color_ = glm::vec3(0.0F);
    glm::vec3 lens_ = glm::vec3(0.0F);
    glm::vec2 shutter_ = glm::vec2(0.0F);
    glm::vec2 filterWidth_ = glm::vec2(0.0F);
    glm::uvec2 samples_ = glm::uvec2(0);
    v3d::rib::Filter filter_ = v3d::rib::Filter::Box;
    float variance_ = 0.0F;
    std::string projection_;
    std::string display_;
    std::string surface_;
    std::string displacement_;
    std::string imager_;
    std::string hider_;
    std::string identifier_;
    float version_ = 0.0F;
    float pixelAspect_ = 0.0F;
    float hither_ = 0.0F;
    float yon_ = 0.0F;
    float fov_ = 0.0F;
    float roughness_ = 0.0F;
    float radius_ = 0.0F;
    unsigned int width_ = 0;
    unsigned int height_ = 0;
    unsigned int vertices_ = 0;
    int frame_ = 0;
};

/** Read a source, and say whether it read to the end. **/
inline bool read(const std::string & source, v3d::rib::Handler * handler, v3d::rib::Reader * reader) {
    std::istringstream stream(source);
    return reader->read(stream, handler).has_value();
}

/** Read a source, and say what stopped the read, or nothing when it read to the end. **/
inline std::string stopped(const std::string & source, v3d::rib::Handler * handler, v3d::rib::Reader * reader) {
    std::istringstream stream(source);
    const std::expected<void, v3d::type::Failure> read = reader->read(stream, handler);
    return read ? std::string() : read.error().describe();
}

};  // namespace v3d::rib::reading
