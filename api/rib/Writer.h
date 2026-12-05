/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Sampling.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/Cone.h>
#include <api/rib/requests/CropWindow.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/Cylinder.h>
#include <api/rib/requests/Declare.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Disk.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/DisplayChannel.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/Hyperboloid.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/Paraboloid.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/Shutter.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/requests/SubdivisionMesh.h>
#include <api/rib/requests/Torus.h>
#include <api/rib/requests/Volume.h>

#include <iosfwd>
#include <string>
#include <vector>

#include "Accepted.h"
#include "Declarations.h"
#include "Geometry.h"
#include "Handler.h"
#include "Parameters.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::rib {

/**
 * Writes each request it receives as a line of ASCII RIB, which Reader reads back as the same
 * request.
 *
 * A number is written in the fewest digits that read back as the same float. RIB has no
 * number for an infinity or a NaN, so an infinity is written as the largest float of its sign
 * and a NaN as 0. DepthOfField's infinite fstop is the exception: it is written as the request
 * with no arguments, which RIB reads as a pinhole.
 *
 * A parameter is written by its name alone when its declaration is the one in force, from the
 * standard or an earlier declare(). Any other parameter carries its declaration inline, as in
 * "uniform float Ks".
 *
 * A primitive after the first in a motion block is written as it is, because RIB carries a
 * deformation as the same primitive given again.
 *
 * A request is refused when the stream fails, as it does when a disk fills.
 **/
class Writer final : public Handler {
 public:
    /**
     * @param stream where the RIB goes. Nothing here closes or flushes it
     **/
    explicit Writer(std::ostream * stream);

    [[nodiscard]] Accepted version(float number) override;
    [[nodiscard]] Accepted declare(const requests::Declare & request) override;
    [[nodiscard]] Accepted option(const std::string & name, const ParameterList & parameters) override;
    [[nodiscard]] Accepted hider(const std::string & name, const ParameterList & parameters) override;

    [[nodiscard]] Accepted format(const requests::Format & request) override;
    [[nodiscard]] Accepted frameAspectRatio(float aspect) override;
    [[nodiscard]] Accepted screenWindow(const requests::ScreenWindow & request) override;
    [[nodiscard]] Accepted cropWindow(const requests::CropWindow & request) override;
    [[nodiscard]] Accepted projection(const std::string & name, const ParameterList & parameters) override;
    [[nodiscard]] Accepted clipping(const requests::Clipping & request) override;
    [[nodiscard]] Accepted depthOfField(const requests::DepthOfField & request) override;
    [[nodiscard]] Accepted shutter(const requests::Shutter & request) override;

    [[nodiscard]] Accepted pixelSamples(const glm::uvec2 & samples) override;
    [[nodiscard]] Accepted pixelFilter(Filter filter, float xwidth, float ywidth) override;
    [[nodiscard]] Accepted pixelVariance(float variation) override;
    [[nodiscard]] Accepted display(const requests::Display & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted displayChannel(const requests::DisplayChannel & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted sampleFilter(const requests::ShadingNode & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted displayFilter(const requests::ShadingNode & request, const ParameterList & parameters) override;

    [[nodiscard]] Accepted frameBegin(int frame) override;
    [[nodiscard]] Accepted frameEnd() override;
    [[nodiscard]] Accepted worldBegin() override;
    [[nodiscard]] Accepted worldEnd() override;
    [[nodiscard]] Accepted attributeBegin() override;
    [[nodiscard]] Accepted attributeEnd() override;
    [[nodiscard]] Accepted transformBegin() override;
    [[nodiscard]] Accepted transformEnd() override;

    [[nodiscard]] Accepted identity() override;
    [[nodiscard]] Accepted transform(const glm::mat4x4 & matrix) override;  // NOLINT(build/include_what_you_use)
    [[nodiscard]] Accepted concatTransform(const glm::mat4x4 & matrix) override;
    [[nodiscard]] Accepted translate(float dx, float dy, float dz) override;
    [[nodiscard]] Accepted rotate(float angle, const glm::vec3 & axis) override;
    [[nodiscard]] Accepted scale(float sx, float sy, float sz) override;
    [[nodiscard]] Accepted coordinateSystem(const std::string & space) override;
    [[nodiscard]] Accepted coordSysTransform(const std::string & space) override;
    [[nodiscard]] Accepted motionBegin(const std::vector<float> & times) override;
    [[nodiscard]] Accepted motionEnd() override;

    [[nodiscard]] Accepted color(const glm::vec3 & value) override;
    [[nodiscard]] Accepted basis(const requests::Basis & request) override;
    [[nodiscard]] Accepted opacity(const glm::vec3 & value) override;
    [[nodiscard]] Accepted shadingRate(float size) override;
    [[nodiscard]] Accepted sides(int count) override;
    [[nodiscard]] Accepted attribute(const std::string & name, const ParameterList & parameters) override;
    [[nodiscard]] Accepted surface(const std::string & name, const ParameterList & parameters) override;
    [[nodiscard]] Accepted displacement(const std::string & name, const ParameterList & parameters) override;
    [[nodiscard]] Accepted pattern(const requests::ShadingNode & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted bxdf(const requests::ShadingNode & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted lightSource(const requests::LightSource & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted light(const requests::LightSource & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted areaLightSource(const requests::LightSource & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted illuminate(const std::string & handle, bool on) override;
    [[nodiscard]] Accepted makeTexture(const requests::MakeTexture & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted imager(const std::string & name, const ParameterList & parameters) override;

    Geometry* deformation() override;
    [[nodiscard]] Accepted polygon(unsigned int vertices, const ParameterList & parameters) override;
    [[nodiscard]] Accepted pointsPolygons(const requests::PointsPolygons & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted sphere(const requests::Sphere & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted curves(const requests::Curves & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted points(unsigned int count, const ParameterList & parameters) override;
    [[nodiscard]] Accepted cone(const requests::Cone & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted cylinder(const requests::Cylinder & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted hyperboloid(const requests::Hyperboloid & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted paraboloid(const requests::Paraboloid & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted disk(const requests::Disk & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted torus(const requests::Torus & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted subdivisionMesh(const requests::SubdivisionMesh & request, const ParameterList & parameters) override;
    [[nodiscard]] Accepted volume(const requests::Volume & request, const ParameterList & parameters) override;

    [[nodiscard]] Accepted objectBegin(const std::string & handle) override;
    [[nodiscard]] Accepted objectEnd() override;
    [[nodiscard]] Accepted objectInstance(const std::string & handle) override;

 private:
    /** A request's name, which starts its line. **/
    Writer & start(const char * name);
    /** A number, after a space. **/
    Writer & number(float value);
    /** A string in quotes, after a space, with a quote, a backslash and a newline escaped. **/
    Writer & text(const std::string & value);
    /** Numbers in brackets, after a space. **/
    Writer & array(const std::vector<float> & values);
    /** Counts in brackets, after a space, written whole. **/
    Writer & counts(const std::vector<unsigned int> & values);
    /** Strings in brackets, after a space, each as text() writes it. **/
    Writer & strings(const std::vector<std::string> & values);
    /**
     * A light's or an object's handle: a number when it is one, as RIB 3.03 writes it, and a
     * string otherwise.
     **/
    Writer & handle(const std::string & value);
    /** Each parameter's name and its values, after a space. **/
    Writer & parameters(const ParameterList & list);
    /** End the request's line, or say that the stream failed. **/
    Accepted end();

    std::ostream * stream_;
    Declarations declarations_;
};

};  // namespace v3d::rib
