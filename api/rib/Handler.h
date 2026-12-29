/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Geometry.h>
#include <api/rib/Sampling.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/CropWindow.h>
#include <api/rib/requests/Declare.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/DisplayChannel.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/ReadArchive.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>

#include <optional>
#include <string>
#include <vector>

#include "Accepted.h"
#include "Parameters.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::rib {

/**
 * The interface a RIB reader calls on a renderer, one method per request. It takes the
 * primitive requests from Geometry, which it extends.
 *
 * The methods mirror the RI request set. A method that does not correspond to an RI request
 * does not belong here.
 *
 * **Every method has an empty body, not a pure virtual one.** The RI standard requires a
 * renderer to accept a request for a feature it does not support. A method added here also
 * breaks no existing handler. A misspelled override would compile as a new method, so every
 * override carries `override`.
 *
 * **A method returns its refusal.** A handler refuses a request it cannot take, such as one whose
 * values its scene does not admit, and the reader stops there and reports the refusal at the
 * request's line. A request for a feature the renderer does not support is accepted, not refused.
 **/
class Handler : public Geometry {
 public:
    ~Handler() override { }

    [[nodiscard]] virtual Accepted version(float number) {
        (void)number;
        return {};
    }
    [[nodiscard]] virtual Accepted declare(const requests::Declare & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted option(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }
    /**
     * RiHider: how the renderer decides what the camera sees. RI names `"hidden"` as the
     * default; any other name is the renderer's own.
     **/
    [[nodiscard]] virtual Accepted hider(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }

    /**
     * RiReadArchive: where the file a request names is. The reader then reads that file in place
     * of the request, and its requests reach this handler as if the first file held them. The
     * handler finds the file, since the search path is one of its options. Nothing by default,
     * and the reader then skips the request.
     *
     * Each path is returned in one form, however the request reached the file. The reader compares
     * paths to refuse an archive that reads itself.
     **/
    [[nodiscard]] virtual std::optional<std::string> archive(const requests::ReadArchive & request) {
        (void)request;
        return std::nullopt;
    }

    // the camera
    [[nodiscard]] virtual Accepted format(const requests::Format & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted frameAspectRatio(float aspect) {
        (void)aspect;
        return {};
    }
    [[nodiscard]] virtual Accepted screenWindow(const requests::ScreenWindow & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted cropWindow(const requests::CropWindow & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted projection(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted clipping(const requests::Clipping & request) {
        (void)request;
        return {};
    }
    /**
     * RIB's DepthOfField with no arguments sets a pinhole, which arrives as an infinite fstop.
     **/
    [[nodiscard]] virtual Accepted depthOfField(const requests::DepthOfField & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted shutter(const requests::Shutter & request) {
        (void)request;
        return {};
    }

    // how a pixel is sampled
    [[nodiscard]] virtual Accepted pixelSamples(const glm::uvec2 & samples) {
        (void)samples;
        return {};
    }
    [[nodiscard]] virtual Accepted pixelFilter(Filter filter, float xwidth, float ywidth) {
        (void)filter;
        (void)xwidth;
        (void)ywidth;
        return {};
    }
    [[nodiscard]] virtual Accepted pixelVariance(float variation) {
        (void)variation;
        return {};
    }
    [[nodiscard]] virtual Accepted display(const requests::Display & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `DisplayChannel`: a channel a later Display's mode can name, and what it
     * collects. RI has no such request, so the default body ignores it.
     **/
    [[nodiscard]] virtual Accepted displayChannel(const requests::DisplayChannel & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `SampleFilter`: a filter of a type and a handle that each camera sample passes
     * through, such as `PxrCryptomatte`. RI has no such request, so the default body ignores it.
     **/
    [[nodiscard]] virtual Accepted sampleFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `DisplayFilter`: a filter of a type and a handle that the finished pixels pass
     * through before they are written, such as `PxrBackgroundDisplayFilter`. RI has no such
     * request, so the default body ignores it.
     **/
    [[nodiscard]] virtual Accepted displayFilter(const requests::ShadingNode & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }

    // block structure
    [[nodiscard]] virtual Accepted frameBegin(int frame) {
        (void)frame;
        return {};
    }
    [[nodiscard]] virtual Accepted frameEnd() { return {}; }
    [[nodiscard]] virtual Accepted worldBegin() { return {}; }
    [[nodiscard]] virtual Accepted worldEnd() { return {}; }
    [[nodiscard]] virtual Accepted attributeBegin() { return {}; }
    [[nodiscard]] virtual Accepted attributeEnd() { return {}; }
    [[nodiscard]] virtual Accepted transformBegin() { return {}; }
    [[nodiscard]] virtual Accepted transformEnd() { return {}; }

    // the transformation stack
    [[nodiscard]] virtual Accepted identity() { return {}; }
    [[nodiscard]] virtual Accepted transform(const glm::mat4x4 & matrix) {  // NOLINT(build/include_what_you_use) - RiTransform, not std::transform
        (void)matrix;
        return {};
    }
    [[nodiscard]] virtual Accepted concatTransform(const glm::mat4x4 & matrix) {
        (void)matrix;
        return {};
    }
    [[nodiscard]] virtual Accepted translate(float dx, float dy, float dz) {
        (void)dx;
        (void)dy;
        (void)dz;
        return {};
    }
    /**
     * @param angle in degrees, counter clockwise about the axis
     * @param axis the direction to turn about, through the origin of the current space. It
     *        need not be unit length
     **/
    [[nodiscard]] virtual Accepted rotate(float angle, const glm::vec3 & axis) {
        (void)angle;
        (void)axis;
        return {};
    }
    [[nodiscard]] virtual Accepted scale(float sx, float sy, float sz) {
        (void)sx;
        (void)sy;
        (void)sz;
        return {};
    }
    /**
     * RiCoordinateSystem: give the current transformation a name that a later request or a
     * shader can refer to.
     **/
    [[nodiscard]] virtual Accepted coordinateSystem(const std::string & space) {
        (void)space;
        return {};
    }
    /**
     * RiCoordSysTransform: make a named space the current transformation.
     **/
    [[nodiscard]] virtual Accepted coordSysTransform(const std::string & space) {
        (void)space;
        return {};
    }
    /**
     * Each transform request up to motionEnd() is the transformation at the next of these
     * times. A primitive inside the block reaches the handler once, at the first time. Each
     * later copy of it goes to deformation().
     **/
    [[nodiscard]] virtual Accepted motionBegin(const std::vector<float> & times) {
        (void)times;
        return {};
    }
    [[nodiscard]] virtual Accepted motionEnd() { return {}; }

    // the graphics state
    [[nodiscard]] virtual Accepted color(const glm::vec3 & value) {
        (void)value;
        return {};
    }
    [[nodiscard]] virtual Accepted opacity(const glm::vec3 & value) {
        (void)value;
        return {};
    }
    [[nodiscard]] virtual Accepted shadingRate(float size) {
        (void)size;
        return {};
    }
    /** How many faces of a surface are seen, 1 or 2. **/
    [[nodiscard]] virtual Accepted sides(int count) {
        (void)count;
        return {};
    }
    [[nodiscard]] virtual Accepted attribute(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted basis(const requests::Basis & request) {
        (void)request;
        return {};
    }
    [[nodiscard]] virtual Accepted surface(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted displacement(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `Pattern`: a node of a shading network, whose outputs a later node's reference
     * parameters read. RI's shading language has no such node, so the default body ignores it.
     **/
    [[nodiscard]] virtual Accepted pattern(const requests::ShadingNode & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `Bxdf`: the node of a shading network that gives a surface's scattering. The
     * default body ignores it, as it does a Pattern.
     **/
    [[nodiscard]] virtual Accepted bxdf(const requests::ShadingNode & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted lightSource(const requests::LightSource & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `Light`, which names a light such as `PxrRectLight` and its handle. RI's
     * shading language lights do not include these, so the default body ignores the request.
     **/
    [[nodiscard]] virtual Accepted light(const requests::LightSource & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * A light whose shape matters, bound to the geometry that follows it. A renderer that
     * cannot sample a light's area treats it as an ordinary light. The default body does
     * this, so a scene that uses one is still lit.
     **/
    [[nodiscard]] virtual Accepted areaLightSource(const requests::LightSource & request, const ParameterList & parameters) {
        return lightSource(request, parameters);
    }
    /**
     * Turn a light on or off in the current attribute state.
     **/
    [[nodiscard]] virtual Accepted illuminate(const std::string & handle, bool on) {
        (void)handle;
        (void)on;
        return {};
    }
    /**
     * Make a texture file from an image. Does nothing by default. A renderer that reads the
     * named image directly as the texture has nothing to make. The reader still counts the
     * request as recognised.
     **/
    [[nodiscard]] virtual Accepted makeTexture(const requests::MakeTexture & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * The shader run over the finished framebuffer. A scene uses it to set the value of a
     * pixel that nothing was drawn into.
     **/
    [[nodiscard]] virtual Accepted imager(const std::string & name, const ParameterList & parameters) {
        (void)name;
        (void)parameters;
        return {};
    }

    // geometry: the primitive requests are those of Geometry
    /**
     * What receives each primitive after the first in a motion block. Such a
     * primitive is the first one at a later time, so the primitive deforms. Null by default.
     * The reader then still parses the primitive, discards it, and lists it as unsupported.
     * The primitive is drawn at the block's first time only.
     **/
    virtual Geometry* deformation() { return nullptr; }

    // instancing
    /**
     * RiObjectBegin: the geometry up to objectEnd() is an object, held to be instanced rather than
     * drawn. RIB names it by a number or a string. An object holds geometry alone. Each instance
     * takes the attributes and transformation in force where it is placed.
     **/
    [[nodiscard]] virtual Accepted objectBegin(const std::string & handle) {
        (void)handle;
        return {};
    }
    [[nodiscard]] virtual Accepted objectEnd() { return {}; }
    /** RiObjectInstance: place an object, which an objectBegin() before it named. **/
    [[nodiscard]] virtual Accepted objectInstance(const std::string & handle) {
        (void)handle;
        return {};
    }
};

};  // namespace v3d::rib
