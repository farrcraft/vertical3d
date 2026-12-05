/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/rib/Integers.h>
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
#include <api/type/Failure.h>

#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <system_error>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "Accepted.h"
#include "Bases.h"
#include "Declaration.h"
#include "Declarations.h"
#include "Geometry.h"
#include "Parameters.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::rib {

Writer::Writer(std::ostream * stream) : stream_(stream) {
}

Writer & Writer::start(const char * name) {
    *stream_ << name;
    return *this;
}

Writer & Writer::number(float value) {
    if (std::isnan(value)) {
        value = 0.0F;
    } else if (std::isinf(value)) {
        value = std::copysign(std::numeric_limits<float>::max(), value);
    }
    // the shortest form that reads back as the same float
    std::array<char, 32> digits {};
    const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    *stream_ << ' ' << std::string(digits.data(), written.ptr);
    return *this;
}

Writer & Writer::text(const std::string & value) {
    *stream_ << " \"";
    for (const char character : value) {
        if (character == '"' || character == '\\') {
            *stream_ << '\\' << character;
        } else if (character == '\n') {
            *stream_ << "\\n";
        } else {
            *stream_ << character;
        }
    }
    *stream_ << '"';
    return *this;
}

Writer & Writer::array(const std::vector<float> & values) {
    *stream_ << " [";
    for (const float value : values) {
        number(value);
    }
    *stream_ << " ]";
    return *this;
}

Writer & Writer::counts(const std::vector<unsigned int> & values) {
    *stream_ << " [";
    for (const unsigned int value : values) {
        *stream_ << ' ' << value;
    }
    *stream_ << " ]";
    return *this;
}

Writer & Writer::strings(const std::vector<std::string> & values) {
    *stream_ << " [";
    for (const std::string & value : values) {
        text(value);
    }
    *stream_ << " ]";
    return *this;
}

Writer & Writer::handle(const std::string & value) {
    // a number only when it is one exactly as written, and within the range a reader takes
    int32_t parsed = 0;
    const std::from_chars_result read = std::from_chars(value.data(), value.data() + value.size(), parsed);
    const bool whole = read.ec == std::errc() && read.ptr == value.data() + value.size();
    if (whole && parsed >= integerRange.minimum && parsed <= integerRange.maximum && std::to_string(parsed) == value) {
        *stream_ << ' ' << value;
        return *this;
    }
    return text(value);
}

Writer & Writer::parameters(const ParameterList & list) {
    for (const std::string & name : list.names()) {
        const Declaration & declaration = *list.declaration(name);
        std::string known;
        Declaration inForce;
        const bool declared = declarations_.resolve(name, &known, &inForce) && inForce == declaration;
        text(declared ? name : declaration.text() + " " + name);
        if (declaration.textual()) {
            *stream_ << " [";
            for (const std::string & value : list.strings(name)) {
                text(value);
            }
            *stream_ << " ]";
        } else {
            array(list.floats(name));
        }
    }
    return *this;
}

Accepted Writer::end() {
    *stream_ << '\n';
    if (!*stream_) {
        return v3d::type::fail("the RIB could not be written");
    }
    return {};
}

Accepted Writer::version(float number) {
    return start("version").number(number).end();
}

Accepted Writer::declare(const requests::Declare & request) {
    // a declaration that does not parse declares nothing here, as it declares nothing in a reader
    (void)declarations_.declare(request);
    return start("Declare").text(request.name).text(request.type).end();
}

Accepted Writer::option(const std::string & name, const ParameterList & parameters) {
    return start("Option").text(name).parameters(parameters).end();
}

Accepted Writer::hider(const std::string & name, const ParameterList & parameters) {
    return start("Hider").text(name).parameters(parameters).end();
}

Accepted Writer::format(const requests::Format & request) {
    *stream_ << "Format " << request.width << ' ' << request.height;
    return number(request.pixelAspect).end();
}

Accepted Writer::frameAspectRatio(float aspect) {
    return start("FrameAspectRatio").number(aspect).end();
}

Accepted Writer::screenWindow(const requests::ScreenWindow & request) {
    return start("ScreenWindow").number(request.left).number(request.right).number(request.bottom).number(request.top).end();
}

Accepted Writer::cropWindow(const requests::CropWindow & request) {
    return start("CropWindow").number(request.xmin).number(request.xmax).number(request.ymin).number(request.ymax).end();
}

Accepted Writer::projection(const std::string & name, const ParameterList & parameters) {
    return start("Projection").text(name).parameters(parameters).end();
}

Accepted Writer::clipping(const requests::Clipping & request) {
    return start("Clipping").number(request.hither).number(request.yon).end();
}

Accepted Writer::depthOfField(const requests::DepthOfField & request) {
    start("DepthOfField");
    if (!std::isinf(request.fstop)) {
        number(request.fstop).number(request.focalLength).number(request.focalDistance);
    }
    return end();
}

Accepted Writer::shutter(const requests::Shutter & request) {
    return start("Shutter").number(request.open).number(request.close).end();
}

Accepted Writer::pixelSamples(const glm::uvec2 & samples) {
    *stream_ << "PixelSamples " << samples.x << ' ' << samples.y;
    return end();
}

Accepted Writer::pixelFilter(Filter filter, float xwidth, float ywidth) {
    return start("PixelFilter").text(filterName(filter)).number(xwidth).number(ywidth).end();
}

Accepted Writer::pixelVariance(float variation) {
    return start("PixelVariance").number(variation).end();
}

Accepted Writer::display(const requests::Display & request, const ParameterList & parameters) {
    return start("Display").text(request.name).text(request.type).text(request.mode).parameters(parameters).end();
}

Accepted Writer::displayChannel(const requests::DisplayChannel & request, const ParameterList & parameters) {
    return start("DisplayChannel").text(request.declaration).parameters(parameters).end();
}

Accepted Writer::sampleFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
    return start("SampleFilter").text(request.type).text(request.handle).parameters(parameters).end();
}

Accepted Writer::displayFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
    return start("DisplayFilter").text(request.type).text(request.handle).parameters(parameters).end();
}

Accepted Writer::frameBegin(int frame) {
    *stream_ << "FrameBegin " << frame;
    return end();
}

Accepted Writer::frameEnd() {
    return start("FrameEnd").end();
}

Accepted Writer::worldBegin() {
    return start("WorldBegin").end();
}

Accepted Writer::worldEnd() {
    return start("WorldEnd").end();
}

Accepted Writer::attributeBegin() {
    return start("AttributeBegin").end();
}

Accepted Writer::attributeEnd() {
    return start("AttributeEnd").end();
}

Accepted Writer::transformBegin() {
    return start("TransformBegin").end();
}

Accepted Writer::transformEnd() {
    return start("TransformEnd").end();
}

Accepted Writer::identity() {
    return start("Identity").end();
}

// the sixteen floats in the order glm stores them, which is RIB's order, as ParameterList::matrix
// explains
Accepted Writer::transform(const glm::mat4x4 & matrix) {
    return start("Transform").array(std::vector<float>(&matrix[0][0], &matrix[0][0] + 16)).end();
}

Accepted Writer::concatTransform(const glm::mat4x4 & matrix) {
    return start("ConcatTransform").array(std::vector<float>(&matrix[0][0], &matrix[0][0] + 16)).end();
}

Accepted Writer::translate(float dx, float dy, float dz) {
    return start("Translate").number(dx).number(dy).number(dz).end();
}

Accepted Writer::rotate(float angle, const glm::vec3 & axis) {
    return start("Rotate").number(angle).number(axis.x).number(axis.y).number(axis.z).end();
}

Accepted Writer::scale(float sx, float sy, float sz) {
    return start("Scale").number(sx).number(sy).number(sz).end();
}

Accepted Writer::coordinateSystem(const std::string & space) {
    return start("CoordinateSystem").text(space).end();
}

Accepted Writer::coordSysTransform(const std::string & space) {
    return start("CoordSysTransform").text(space).end();
}

Accepted Writer::motionBegin(const std::vector<float> & times) {
    return start("MotionBegin").array(times).end();
}

Accepted Writer::motionEnd() {
    return start("MotionEnd").end();
}

// a standard basis is written by its name, and any other as its sixteen numbers
Accepted Writer::basis(const requests::Basis & request) {
    start("Basis");
    for (const auto& [matrix, step] : { std::pair(request.u, request.ustep), std::pair(request.v, request.vstep) }) {
        const std::string name = basisName(matrix);
        if (name.empty()) {
            array(std::vector<float>(matrix.begin(), matrix.end()));
        } else {
            text(name);
        }
        number(static_cast<float>(step));
    }
    return end();
}

Accepted Writer::color(const glm::vec3 & value) {
    return start("Color").array({ value.x, value.y, value.z }).end();
}

Accepted Writer::opacity(const glm::vec3 & value) {
    return start("Opacity").array({ value.x, value.y, value.z }).end();
}

Accepted Writer::shadingRate(float size) {
    return start("ShadingRate").number(size).end();
}

Accepted Writer::sides(int count) {
    *stream_ << "Sides " << count;
    return end();
}

Accepted Writer::attribute(const std::string & name, const ParameterList & parameters) {
    return start("Attribute").text(name).parameters(parameters).end();
}

Accepted Writer::surface(const std::string & name, const ParameterList & parameters) {
    return start("Surface").text(name).parameters(parameters).end();
}

Accepted Writer::displacement(const std::string & name, const ParameterList & parameters) {
    return start("Displacement").text(name).parameters(parameters).end();
}

Accepted Writer::pattern(const requests::ShadingNode & request, const ParameterList & parameters) {
    return start("Pattern").text(request.type).text(request.handle).parameters(parameters).end();
}

Accepted Writer::bxdf(const requests::ShadingNode & request, const ParameterList & parameters) {
    return start("Bxdf").text(request.type).text(request.handle).parameters(parameters).end();
}

Accepted Writer::lightSource(const requests::LightSource & request, const ParameterList & parameters) {
    return start("LightSource").text(request.shader).handle(request.handle).parameters(parameters).end();
}

Accepted Writer::light(const requests::LightSource & request, const ParameterList & parameters) {
    return start("Light").text(request.shader).handle(request.handle).parameters(parameters).end();
}

Accepted Writer::areaLightSource(const requests::LightSource & request, const ParameterList & parameters) {
    return start("AreaLightSource").text(request.shader).handle(request.handle).parameters(parameters).end();
}

Accepted Writer::illuminate(const std::string & handle, bool on) {
    start("Illuminate").handle(handle);
    *stream_ << (on ? " 1" : " 0");
    return end();
}

Accepted Writer::makeTexture(const requests::MakeTexture & request, const ParameterList & parameters) {
    return start("MakeTexture").text(request.picture).text(request.texture).text(request.swrap).text(request.twrap)
        .text(request.filter).number(request.swidth).number(request.twidth).parameters(parameters).end();
}

Accepted Writer::imager(const std::string & name, const ParameterList & parameters) {
    return start("Imager").text(name).parameters(parameters).end();
}

Geometry* Writer::deformation() {
    return this;
}

// RIB carries no vertex count: a reader takes it from the length of "P"
Accepted Writer::polygon(unsigned int vertices, const ParameterList & parameters) {
    (void)vertices;
    return start("Polygon").parameters(parameters).end();
}

Accepted Writer::pointsPolygons(const requests::PointsPolygons & request, const ParameterList & parameters) {
    return start("PointsPolygons").counts(request.counts).counts(request.indices).parameters(parameters).end();
}

Accepted Writer::sphere(const requests::Sphere & request, const ParameterList & parameters) {
    return start("Sphere").number(request.radius).number(request.zmin).number(request.zmax).number(request.thetamax)
        .parameters(parameters).end();
}

Accepted Writer::curves(const requests::Curves & request, const ParameterList & parameters) {
    return start("Curves").text(request.cubic ? "cubic" : "linear").counts(request.vertices)
        .text(request.periodic ? "periodic" : "nonperiodic").parameters(parameters).end();
}

// RIB carries no count: a reader takes it from the length of "P"
Accepted Writer::points(unsigned int count, const ParameterList & parameters) {
    (void)count;
    return start("Points").parameters(parameters).end();
}

Accepted Writer::cone(const requests::Cone & request, const ParameterList & parameters) {
    return start("Cone").number(request.height).number(request.radius).number(request.thetamax).parameters(parameters).end();
}

Accepted Writer::cylinder(const requests::Cylinder & request, const ParameterList & parameters) {
    return start("Cylinder").number(request.radius).number(request.zmin).number(request.zmax).number(request.thetamax)
        .parameters(parameters).end();
}

Accepted Writer::hyperboloid(const requests::Hyperboloid & request, const ParameterList & parameters) {
    start("Hyperboloid");
    for (const float value : request.point1) {
        number(value);
    }
    for (const float value : request.point2) {
        number(value);
    }
    return number(request.thetamax).parameters(parameters).end();
}

Accepted Writer::paraboloid(const requests::Paraboloid & request, const ParameterList & parameters) {
    return start("Paraboloid").number(request.rmax).number(request.zmin).number(request.zmax).number(request.thetamax)
        .parameters(parameters).end();
}

Accepted Writer::disk(const requests::Disk & request, const ParameterList & parameters) {
    return start("Disk").number(request.height).number(request.radius).number(request.thetamax).parameters(parameters).end();
}

Accepted Writer::torus(const requests::Torus & request, const ParameterList & parameters) {
    return start("Torus").number(request.majorRadius).number(request.minorRadius).number(request.phimin).number(request.phimax)
        .number(request.thetamax).parameters(parameters).end();
}

// the strings' array follows only when each tag gives three counts, as RIB after RI 3.2 does
Accepted Writer::subdivisionMesh(const requests::SubdivisionMesh & request, const ParameterList & parameters) {
    start("SubdivisionMesh").text(request.scheme).counts(request.counts).counts(request.indices).strings(request.tags)
        .counts(request.arguments).counts(request.integers).array(request.floats);
    if (!request.tags.empty() && request.arguments.size() == 3 * request.tags.size()) {
        strings(request.strings);
    }
    return this->parameters(parameters).end();
}

Accepted Writer::volume(const requests::Volume & request, const ParameterList & parameters) {
    return start("Volume").text(request.type).array({ request.bound.begin(), request.bound.end() })
        .counts({ request.voxels.begin(), request.voxels.end() }).parameters(parameters).end();
}

Accepted Writer::objectBegin(const std::string & handle) {
    return start("ObjectBegin").handle(handle).end();
}

Accepted Writer::objectEnd() {
    return start("ObjectEnd").end();
}

Accepted Writer::objectInstance(const std::string & handle) {
    return start("ObjectInstance").handle(handle).end();
}

};  // namespace v3d::rib
