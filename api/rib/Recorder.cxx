/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Recorder.h"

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

Accepted Recorder::replay(Handler * handler) const {
    for (const Request & request : requests_) {
        if (Accepted taken = request(*handler); !taken) {
            return taken;
        }
    }
    return {};
}

bool Recorder::empty() const {
    return requests_.empty();
}

Accepted Recorder::version(float number) {
    requests_.emplace_back([number](Handler & to) { return to.version(number); });
    return {};
}

Accepted Recorder::declare(const requests::Declare & request) {
    requests_.emplace_back([request](Handler & to) { return to.declare(request); });
    return {};
}

Accepted Recorder::option(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.option(name, parameters); });
    return {};
}

Accepted Recorder::hider(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.hider(name, parameters); });
    return {};
}

Accepted Recorder::format(const requests::Format & request) {
    requests_.emplace_back([request](Handler & to) { return to.format(request); });
    return {};
}

Accepted Recorder::frameAspectRatio(float aspect) {
    requests_.emplace_back([aspect](Handler & to) { return to.frameAspectRatio(aspect); });
    return {};
}

Accepted Recorder::screenWindow(const requests::ScreenWindow & request) {
    requests_.emplace_back([request](Handler & to) { return to.screenWindow(request); });
    return {};
}

Accepted Recorder::cropWindow(const requests::CropWindow & request) {
    requests_.emplace_back([request](Handler & to) { return to.cropWindow(request); });
    return {};
}

Accepted Recorder::projection(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.projection(name, parameters); });
    return {};
}

Accepted Recorder::clipping(const requests::Clipping & request) {
    requests_.emplace_back([request](Handler & to) { return to.clipping(request); });
    return {};
}

Accepted Recorder::depthOfField(const requests::DepthOfField & request) {
    requests_.emplace_back([request](Handler & to) { return to.depthOfField(request); });
    return {};
}

Accepted Recorder::shutter(const requests::Shutter & request) {
    requests_.emplace_back([request](Handler & to) { return to.shutter(request); });
    return {};
}

Accepted Recorder::pixelSamples(const glm::uvec2 & samples) {
    requests_.emplace_back([samples](Handler & to) { return to.pixelSamples(samples); });
    return {};
}

Accepted Recorder::pixelFilter(Filter filter, float xwidth, float ywidth) {
    requests_.emplace_back([filter, xwidth, ywidth](Handler & to) { return to.pixelFilter(filter, xwidth, ywidth); });
    return {};
}

Accepted Recorder::pixelVariance(float variation) {
    requests_.emplace_back([variation](Handler & to) { return to.pixelVariance(variation); });
    return {};
}

Accepted Recorder::display(const requests::Display & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.display(request, parameters); });
    return {};
}

Accepted Recorder::displayChannel(const requests::DisplayChannel & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.displayChannel(request, parameters); });
    return {};
}

Accepted Recorder::sampleFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.sampleFilter(request, parameters); });
    return {};
}

Accepted Recorder::displayFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.displayFilter(request, parameters); });
    return {};
}

Accepted Recorder::frameBegin(int frame) {
    requests_.emplace_back([frame](Handler & to) { return to.frameBegin(frame); });
    return {};
}

Accepted Recorder::frameEnd() {
    requests_.emplace_back([](Handler & to) { return to.frameEnd(); });
    return {};
}

Accepted Recorder::worldBegin() {
    requests_.emplace_back([](Handler & to) { return to.worldBegin(); });
    return {};
}

Accepted Recorder::worldEnd() {
    requests_.emplace_back([](Handler & to) { return to.worldEnd(); });
    return {};
}

Accepted Recorder::attributeBegin() {
    requests_.emplace_back([](Handler & to) { return to.attributeBegin(); });
    return {};
}

Accepted Recorder::attributeEnd() {
    requests_.emplace_back([](Handler & to) { return to.attributeEnd(); });
    return {};
}

Accepted Recorder::transformBegin() {
    requests_.emplace_back([](Handler & to) { return to.transformBegin(); });
    return {};
}

Accepted Recorder::transformEnd() {
    requests_.emplace_back([](Handler & to) { return to.transformEnd(); });
    return {};
}

Accepted Recorder::identity() {
    requests_.emplace_back([](Handler & to) { return to.identity(); });
    return {};
}

Accepted Recorder::transform(const glm::mat4x4 & matrix) {
    requests_.emplace_back([matrix](Handler & to) { return to.transform(matrix); });  // NOLINT(build/include_what_you_use)
    return {};
}

Accepted Recorder::concatTransform(const glm::mat4x4 & matrix) {
    requests_.emplace_back([matrix](Handler & to) { return to.concatTransform(matrix); });
    return {};
}

Accepted Recorder::translate(float dx, float dy, float dz) {
    requests_.emplace_back([dx, dy, dz](Handler & to) { return to.translate(dx, dy, dz); });
    return {};
}

Accepted Recorder::rotate(float angle, const glm::vec3 & axis) {
    requests_.emplace_back([angle, axis](Handler & to) { return to.rotate(angle, axis); });
    return {};
}

Accepted Recorder::scale(float sx, float sy, float sz) {
    requests_.emplace_back([sx, sy, sz](Handler & to) { return to.scale(sx, sy, sz); });
    return {};
}

Accepted Recorder::coordinateSystem(const std::string & space) {
    requests_.emplace_back([space](Handler & to) { return to.coordinateSystem(space); });
    return {};
}

Accepted Recorder::coordSysTransform(const std::string & space) {
    requests_.emplace_back([space](Handler & to) { return to.coordSysTransform(space); });
    return {};
}

Accepted Recorder::motionBegin(const std::vector<float> & times) {
    requests_.emplace_back([times](Handler & to) { return to.motionBegin(times); });
    return {};
}

Accepted Recorder::motionEnd() {
    requests_.emplace_back([](Handler & to) { return to.motionEnd(); });
    return {};
}

Accepted Recorder::basis(const requests::Basis & request) {
    requests_.emplace_back([request](Handler & to) { return to.basis(request); });
    return {};
}

Accepted Recorder::color(const glm::vec3 & value) {
    requests_.emplace_back([value](Handler & to) { return to.color(value); });
    return {};
}

Accepted Recorder::opacity(const glm::vec3 & value) {
    requests_.emplace_back([value](Handler & to) { return to.opacity(value); });
    return {};
}

Accepted Recorder::shadingRate(float size) {
    requests_.emplace_back([size](Handler & to) { return to.shadingRate(size); });
    return {};
}

Accepted Recorder::sides(int count) {
    requests_.emplace_back([count](Handler & to) { return to.sides(count); });
    return {};
}

Accepted Recorder::attribute(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.attribute(name, parameters); });
    return {};
}

Accepted Recorder::surface(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.surface(name, parameters); });
    return {};
}

Accepted Recorder::displacement(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.displacement(name, parameters); });
    return {};
}

Accepted Recorder::pattern(const requests::ShadingNode & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.pattern(request, parameters); });
    return {};
}

Accepted Recorder::bxdf(const requests::ShadingNode & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.bxdf(request, parameters); });
    return {};
}

Accepted Recorder::lightSource(const requests::LightSource & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.lightSource(request, parameters); });
    return {};
}

Accepted Recorder::light(const requests::LightSource & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.light(request, parameters); });
    return {};
}

Accepted Recorder::areaLightSource(const requests::LightSource & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.areaLightSource(request, parameters); });
    return {};
}

Accepted Recorder::illuminate(const std::string & handle, bool on) {
    requests_.emplace_back([handle, on](Handler & to) { return to.illuminate(handle, on); });
    return {};
}

Accepted Recorder::makeTexture(const requests::MakeTexture & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.makeTexture(request, parameters); });
    return {};
}

Accepted Recorder::imager(const std::string & name, const ParameterList & parameters) {
    requests_.emplace_back([name, parameters](Handler & to) { return to.imager(name, parameters); });
    return {};
}

Geometry* Recorder::deformation() {
    return &deforming_;
}

Accepted Recorder::polygon(unsigned int vertices, const ParameterList & parameters) {
    requests_.emplace_back([vertices, parameters](Handler & to) { return to.polygon(vertices, parameters); });
    return {};
}

Accepted Recorder::pointsPolygons(const requests::PointsPolygons & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.pointsPolygons(request, parameters); });
    return {};
}

Accepted Recorder::sphere(const requests::Sphere & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.sphere(request, parameters); });
    return {};
}

Accepted Recorder::curves(const requests::Curves & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.curves(request, parameters); });
    return {};
}

Accepted Recorder::points(unsigned int count, const ParameterList & parameters) {
    requests_.emplace_back([count, parameters](Handler & to) { return to.points(count, parameters); });
    return {};
}

Accepted Recorder::cone(const requests::Cone & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.cone(request, parameters); });
    return {};
}

Accepted Recorder::cylinder(const requests::Cylinder & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.cylinder(request, parameters); });
    return {};
}

Accepted Recorder::hyperboloid(const requests::Hyperboloid & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.hyperboloid(request, parameters); });
    return {};
}

Accepted Recorder::paraboloid(const requests::Paraboloid & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.paraboloid(request, parameters); });
    return {};
}

Accepted Recorder::disk(const requests::Disk & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.disk(request, parameters); });
    return {};
}

Accepted Recorder::torus(const requests::Torus & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.torus(request, parameters); });
    return {};
}

Accepted Recorder::subdivisionMesh(const requests::SubdivisionMesh & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.subdivisionMesh(request, parameters); });
    return {};
}

Accepted Recorder::volume(const requests::Volume & request, const ParameterList & parameters) {
    requests_.emplace_back([request, parameters](Handler & to) { return to.volume(request, parameters); });
    return {};
}

Accepted Recorder::objectBegin(const std::string & handle) {
    requests_.emplace_back([handle](Handler & to) { return to.objectBegin(handle); });
    return {};
}

Accepted Recorder::objectEnd() {
    requests_.emplace_back([](Handler & to) { return to.objectEnd(); });
    return {};
}

Accepted Recorder::objectInstance(const std::string & handle) {
    requests_.emplace_back([handle](Handler & to) { return to.objectInstance(handle); });
    return {};
}

Recorder::Deforming::Deforming(Recorder * recording) : recording_(recording) {
}

// a handler with no deformation() drops the primitive, as a reader does
void Recorder::Deforming::keep(const Primitive & primitive) {
    recording_->requests_.emplace_back([primitive](Handler & to) -> Accepted {
        Geometry* deformation = to.deformation();
        if (deformation == nullptr) {
            return {};
        }
        return primitive(*deformation);
    });
}

Accepted Recorder::Deforming::polygon(unsigned int vertices, const ParameterList & parameters) {
    keep([vertices, parameters](Geometry & to) { return to.polygon(vertices, parameters); });
    return {};
}

Accepted Recorder::Deforming::pointsPolygons(const requests::PointsPolygons & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.pointsPolygons(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::sphere(const requests::Sphere & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.sphere(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::curves(const requests::Curves & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.curves(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::points(unsigned int count, const ParameterList & parameters) {
    keep([count, parameters](Geometry & to) { return to.points(count, parameters); });
    return {};
}

Accepted Recorder::Deforming::cone(const requests::Cone & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.cone(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::cylinder(const requests::Cylinder & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.cylinder(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::hyperboloid(const requests::Hyperboloid & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.hyperboloid(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::paraboloid(const requests::Paraboloid & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.paraboloid(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::disk(const requests::Disk & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.disk(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::torus(const requests::Torus & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.torus(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::subdivisionMesh(const requests::SubdivisionMesh & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.subdivisionMesh(request, parameters); });
    return {};
}

Accepted Recorder::Deforming::volume(const requests::Volume & request, const ParameterList & parameters) {
    keep([request, parameters](Geometry & to) { return to.volume(request, parameters); });
    return {};
}

};  // namespace v3d::rib
