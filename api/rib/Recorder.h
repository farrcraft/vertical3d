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

#include <functional>
#include <string>
#include <vector>

#include "Accepted.h"
#include "Geometry.h"
#include "Handler.h"
#include "Parameters.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::rib {

/**
 * Keeps each request it receives, with copies of its arguments, and passes them in the same
 * order to another handler later.
 *
 * A scene can be gathered where it is safe to read, such as on the thread that edits it, and
 * sent to a renderer on another thread. A recording holds no reference to anything it was
 * given, so it outlives the scene.
 *
 * A recording replays a deforming primitive to the handler's deformation(), as a reader would.
 **/
class Recorder final : public Handler {
 public:
    Recorder() = default;
    Recorder(const Recorder &) = delete;
    Recorder & operator=(const Recorder &) = delete;
    Recorder(Recorder &&) = delete;
    Recorder & operator=(Recorder &&) = delete;
    ~Recorder() override = default;

    /**
     * Pass every request kept so far to a handler, in the order they arrived. The recording
     * is unchanged, so it can be replayed again.
     *
     * @return the first refusal, after which no later request is passed
     **/
    [[nodiscard]] Accepted replay(Handler * handler) const;

    /** Whether no request has been kept. **/
    bool empty() const;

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
    typedef std::function<Accepted(Handler &)> Request;
    typedef std::function<Accepted(Geometry &)> Primitive;

    /**
     * The deformations of a recording: each primitive it receives is kept in the recording,
     * and replayed to the deformation() of the handler the recording replays to.
     **/
    class Deforming final : public Geometry {
     public:
        explicit Deforming(Recorder * recording);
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

     private:
        /** Keep a primitive, for the deformation() of the handler replayed to. **/
        void keep(const Primitive & primitive);

        Recorder * recording_;
    };

    std::vector<Request> requests_;
    Deforming deforming_{ this };
};

};  // namespace v3d::rib
