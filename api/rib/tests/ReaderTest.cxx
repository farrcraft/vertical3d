/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Sampling.h>
#include <api/rib/Bases.h>
#include <api/rib/Declaration.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/Declare.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/requests/Volume.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>

#include <spdlog/sinks/ringbuffer_sink.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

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

/**
 * Takes the curves and the bases a reader hands it.
 **/
class CurveHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted basis(const v3d::rib::requests::Basis & request) override {
        bases_.push_back(request);
        return {};
    }
    v3d::rib::Accepted curves(const v3d::rib::requests::Curves & request, const v3d::rib::ParameterList & parameters) override {
        curves_.push_back(request);
        points_.push_back(parameters.floats("P").size() / 3);
        widths_.push_back(parameters.floats("constantwidth"));
        return {};
    }
    std::vector<v3d::rib::requests::Basis> bases_;
    std::vector<v3d::rib::requests::Curves> curves_;
    std::vector<std::size_t> points_;
    std::vector<std::vector<float>> widths_;
};

/**
 * Takes the volumes a reader hands it, and the parameters of each.
 **/
class VolumeHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted volume(const v3d::rib::requests::Volume & request, const v3d::rib::ParameterList & parameters) override {
        volumes_.push_back(request);
        parameters_.push_back(parameters);
        return {};
    }
    std::vector<v3d::rib::requests::Volume> volumes_;
    std::vector<v3d::rib::ParameterList> parameters_;
};

/**
 * A handler that overrides the Handler defaults to sample an area light, make a texture, and
 * build a primitive that deforms.
 **/
class CapableHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted areaLightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        area_ = request.shader + "|" + request.handle;
        return {};
    }
    v3d::rib::Accepted lightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override {
        (void)request;
        (void)parameters;
        lights_++;
        return {};
    }
    v3d::rib::Accepted light(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override {
        renderman_ = request.shader + "|" + request.handle + "|" + std::to_string(parameters.number("intensity", 0.0F)) + "|" +
            std::to_string(parameters.points("lightColor").front().y);
        return {};
    }
    v3d::rib::Accepted makeTexture(const v3d::rib::requests::MakeTexture & request, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        made_ = request.picture + "|" + request.texture + "|" + request.swrap + "|" + request.twrap + "|" + request.filter + "|" +
            std::to_string(static_cast<int>(request.swidth)) + "|" + std::to_string(static_cast<int>(request.twidth));
        return {};
    }
    v3d::rib::Accepted polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        vertices_.push_back(vertices);
        return {};
    }
    Handler* deformation() override {
        return &later_;
    }

    /** Receives the later poses, kept apart from the first. **/
    class Later final : public v3d::rib::Handler {
     public:
        v3d::rib::Accepted polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) override {
            (void)parameters;
            vertices_.push_back(vertices);
            return {};
        }
        std::vector<unsigned int> vertices_;
    };

    std::string area_;
    std::string made_;
    std::string renderman_;
    unsigned int lights_ = 0;
    std::vector<unsigned int> vertices_;
    Later later_;
};

/** A handler that keeps the Pattern and Bxdf requests it is given, and their parameters. **/
class NetworkHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted pattern(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override {
        nodes_.push_back("Pattern|" + request.type + "|" + request.handle + "|" + std::to_string(parameters.floats("value").size()));
        return {};
    }
    v3d::rib::Accepted bxdf(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override {
        const v3d::rib::Declaration * declared = parameters.declaration("base_color");
        nodes_.push_back("Bxdf|" + request.type + "|" + request.handle + "|" + (declared != nullptr && declared->reference() ? "reference " : "") +
            parameters.strings("base_color").front());
        return {};
    }

    std::vector<std::string> nodes_;
};

/**
 * A handler that refuses each sphere and each attribute, as a renderer refuses a request whose
 * values its scene does not admit.
 **/
class RefusingHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) override {
        (void)request;
        (void)parameters;
        return v3d::type::fail("a sphere cannot be made here");
    }
    v3d::rib::Accepted attribute(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        return v3d::type::fail("no attribute " + name);
    }
    v3d::rib::Accepted worldEnd() override {
        ended_ = true;
        return {};
    }
    bool ended_ = false;
};

bool read(const std::string & source, v3d::rib::Handler * handler, v3d::rib::Reader * reader) {
    std::istringstream stream(source);
    return reader->read(stream, handler).has_value();
}

/** Read a source, and say what stopped the read, or nothing when it read to the end. **/
std::string stopped(const std::string & source, v3d::rib::Handler * handler, v3d::rib::Reader * reader) {
    std::istringstream stream(source);
    const std::expected<void, v3d::type::Failure> read = reader->read(stream, handler);
    return read ? std::string() : read.error().describe();
}

BOOST_AUTO_TEST_CASE(ribreader_camera_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "version 3.03\n"
        "Format 640 480 1\n"
        "Projection \"perspective\" \"fov\" 45\n"
        "Clipping 1 100\n"
        "Display \"out.png\" \"file\" \"rgb\"\n"
        "FrameBegin 1\n"
        "WorldBegin\n"
        "WorldEnd\n"
        "FrameEnd\n", &handler, &reader));

    BOOST_CHECK_CLOSE(handler.version_, 3.03F, 0.01F);
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);
    BOOST_CHECK_EQUAL(handler.projection_, "perspective");
    BOOST_CHECK_EQUAL(handler.fov_, 45.0F);
    BOOST_CHECK_EQUAL(handler.hither_, 1.0F);
    BOOST_CHECK_EQUAL(handler.yon_, 100.0F);
    BOOST_CHECK_EQUAL(handler.display_, "out.png|file|rgb");
    BOOST_CHECK_EQUAL(handler.frame_, 1);
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.count("WorldEnd"), 1U);
}

/**
 * RIB carries no vertex count. The count is the length of the position array.
 **/
BOOST_AUTO_TEST_CASE(ribreader_polygon_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Polygon \"P\" [-1 -1 5  1 -1 5  1 1 5  -1 1 5]\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK_EQUAL(handler.vertices_, 4U);
    BOOST_REQUIRE_EQUAL(handler.points_.size(), 4U);
    BOOST_CHECK_EQUAL(handler.points_[2].x, 1.0F);
    BOOST_CHECK_EQUAL(handler.points_[2].y, 1.0F);
    BOOST_CHECK_EQUAL(handler.points_[2].z, 5.0F);
}

/**
 * A polygon's count is the length of "P" or "Pw". RI gives "Pz" a position only on a patch, so
 * a polygon of "Pz" alone counts no vertices.
 **/
BOOST_AUTO_TEST_CASE(ribreader_pz_counts_no_vertices_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Polygon \"Pw\" [0 0 0 1  1 0 0 1  1 1 0 1]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
    BOOST_REQUIRE(read("Polygon \"Pz\" [1 2 3]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.vertices_, 0U);
}

/**
 * A varying parameter carries one element per vertex, so a colour per corner reads back as
 * four colours, although the file never states the count.
 **/
BOOST_AUTO_TEST_CASE(ribreader_varying_parameter_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "        \"Cs\" [1 0 0  0 1 0  0 0 1]\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
    BOOST_REQUIRE_EQUAL(handler.colors_.size(), 3U);
    BOOST_CHECK_EQUAL(handler.colors_[2].z, 1.0F);
}

BOOST_AUTO_TEST_CASE(ribreader_points_polygons_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PointsPolygons [3 3] [0 1 2  0 2 3] \"P\" [0 0 0  1 0 0  1 1 0  0 1 0]\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.perPolygon_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.perPolygon_[0], 3U);
    BOOST_REQUIRE_EQUAL(handler.indices_.size(), 6U);
    BOOST_CHECK_EQUAL(handler.indices_[4], 2U);
    BOOST_CHECK_EQUAL(handler.points_.size(), 4U);
}

/**
 * An unbracketed value is legal for a uniform parameter. Only the declaration table gives
 * how many values it takes.
 **/
BOOST_AUTO_TEST_CASE(ribreader_unbracketed_parameter_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Surface \"plastic\" \"roughness\" .3\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.surface_, "plastic");
    BOOST_CHECK_CLOSE(handler.roughness_, 0.3F, 0.01F);
}

BOOST_AUTO_TEST_CASE(ribreader_declare_then_use_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Declare \"squish\" \"uniform float\"\n"
        "Surface \"marble\" \"squish\" 5\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.declared_.size(), 1U);
    BOOST_CHECK_EQUAL(handler.declared_[0], "squish");
    BOOST_CHECK_EQUAL(handler.count("Surface"), 1U);
}

/**
 * An undeclared parameter with an array is recoverable, because the array bounds itself. One
 * without an array is not, and is reported as an error rather than reading the next request
 * as a value.
 **/
BOOST_AUTO_TEST_CASE(ribreader_undeclared_parameter_test) {
    CountingHandler bracketed;
    v3d::rib::Reader first(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(read("Surface \"marble\" \"veins\" [1 2 3]\nWorldBegin\n", &bracketed, &first));
    BOOST_CHECK_EQUAL(bracketed.count("Surface"), 1U);
    BOOST_CHECK_EQUAL(bracketed.count("WorldBegin"), 1U);

    CountingHandler bare;
    v3d::rib::Reader second(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(stopped("Surface \"marble\" \"veins\" 3\n", &bare, &second).contains("undeclared parameter 'veins'"));
}

/**
 * The requests that say how a pixel is sampled reach the handler with their arguments, and
 * a sample rate is a count by the time it does.
 **/
BOOST_AUTO_TEST_CASE(ribreader_sampling_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PixelSamples 4 2.6\n"
        "PixelFilter \"catmull-rom\" 3 4\n"
        "PixelVariance 0.05\n"
        "Shutter 0 0.5\n"
        "DepthOfField 8 0.1 3\n"
        "WorldBegin\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_CHECK(reader.unrecognised().empty());
    BOOST_CHECK_EQUAL(handler.samples_.x, 4U);
    BOOST_CHECK_EQUAL(handler.samples_.y, 3U);
    BOOST_CHECK(handler.filter_ == v3d::rib::Filter::CatmullRom);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 3.0F);
    BOOST_CHECK_EQUAL(handler.filterWidth_.y, 4.0F);
    BOOST_CHECK_CLOSE(handler.variance_, 0.05F, 1.0e-4F);
    BOOST_CHECK_EQUAL(handler.shutter_.x, 0.0F);
    BOOST_CHECK_EQUAL(handler.shutter_.y, 0.5F);
    BOOST_CHECK_EQUAL(handler.lens_.x, 8.0F);
    BOOST_CHECK_CLOSE(handler.lens_.y, 0.1F, 1.0e-4F);
    BOOST_CHECK_EQUAL(handler.lens_.z, 3.0F);
}

/**
 * A filter the reader does not recognise is reported and never reaches the handler, so the
 * renderer keeps the filter it had. The rest of the scene still reads.
 **/
BOOST_AUTO_TEST_CASE(ribreader_unknown_filter_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PixelFilter \"mitchell\" 2 2\n"
        "PixelSamples 1 1\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("PixelFilter"), 0U);
    BOOST_CHECK_EQUAL(handler.count("PixelSamples"), 1U);
    BOOST_CHECK(reader.unrecognised().empty());
}

/**
 * RIB's DepthOfField with no arguments sets a pinhole, which RI writes as an infinite
 * fstop, and a sample rate below one still takes a sample.
 **/
BOOST_AUTO_TEST_CASE(ribreader_pinhole_and_rate_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "DepthOfField\n"
        "PixelSamples 0.25 0\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("DepthOfField"), 1U);
    BOOST_CHECK(std::isinf(handler.lens_.x));
    BOOST_CHECK_EQUAL(handler.samples_.x, 1U);
    BOOST_CHECK_EQUAL(handler.samples_.y, 1U);

    // a rate too large for a pixel's grid of samples, or for the conversion, is capped
    BOOST_REQUIRE(read("PixelSamples 65536 1e39\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.samples_.x, v3d::rib::maximumSamples);
    BOOST_CHECK_EQUAL(handler.samples_.y, v3d::rib::maximumSamples);
}

/**
 * An unrecognised request is reported once per name and its arguments are skipped, so the
 * request after it is still read.
 **/
BOOST_AUTO_TEST_CASE(ribreader_unrecognised_request_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Orientation \"lh\"\n"
        "Exterior \"MyShader\" \"squish\" [5]\n"
        "Orientation \"rh\"\n"
        "WorldBegin\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(reader.unrecognised().size(), 2U);
    BOOST_CHECK_EQUAL(reader.unrecognised()[0], "Orientation");
    BOOST_CHECK_EQUAL(reader.unrecognised()[1], "Exterior");
    // everything after them still arrived
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
}

/**
 * MakeTexture is recognised and makes nothing, because the image a scene names is the
 * texture. The texture search path reaches the renderer as a string.
 **/
BOOST_AUTO_TEST_CASE(ribreader_texture_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Option \"searchpath\" \"texture\" [\"maps:&\"]\n"
        "MakeTexture \"grid.png\" \"grid.tx\" \"periodic\" \"periodic\" \"gaussian\" 2 2 \"float fov\" [1]\n"
        "WorldBegin\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_CHECK(reader.unrecognised().empty());
    BOOST_CHECK_EQUAL(handler.texturePath_, "maps:&");
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
}

/**
 * A matrix read in RIB's order needs no transpose to become glm's. The test checks the
 * convention by applying the result to a point rather than comparing storage.
 **/
BOOST_AUTO_TEST_CASE(ribreader_transform_convention_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Transform [1 0 0 0  0 1 0 0  0 0 1 0  2 3 4 1]\n", &handler, &reader));

    const glm::vec4 moved = handler.transform_ * glm::vec4(0.0F, 0.0F, 0.0F, 1.0F);
    BOOST_CHECK_EQUAL(moved.x, 2.0F);
    BOOST_CHECK_EQUAL(moved.y, 3.0F);
    BOOST_CHECK_EQUAL(moved.z, 4.0F);
}

/**
 * CoordinateSystem and CoordSysTransform each take the name of a space, and reach the handler
 * in the order the file gives them.
 **/
BOOST_AUTO_TEST_CASE(ribreader_coordinate_system_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "CoordinateSystem \"lamp\"\n"
        "Translate 1 0 0\n"
        "CoordSysTransform \"lamp\"\n", &handler, &reader));

    BOOST_TEST(reader.unrecognised().empty());
    BOOST_TEST(handler.spaces_ == std::vector<std::string>({ "save lamp", "use lamp" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(ribreader_graphics_state_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "AttributeBegin\n"
        "Color [0.9 0.2 0.1]\n"
        "Translate 1 2 3\n"
        "Attribute \"identifier\" \"name\" [\"myball\"]\n"
        "Sphere .5 0 .5 360\n"
        "AttributeEnd\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("AttributeBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.count("AttributeEnd"), 1U);
    BOOST_CHECK_CLOSE(handler.color_.r, 0.9F, 0.01F);
    BOOST_CHECK_EQUAL(handler.translate_.z, 3.0F);
    BOOST_CHECK_EQUAL(handler.identifier_, "myball");
    BOOST_CHECK_EQUAL(handler.radius_, 0.5F);
}

/**
 * A basis is a name RI defines or sixteen numbers, each followed by its step, and a curve is
 * its type, its counts, its wrap and its parameters.
 **/
BOOST_AUTO_TEST_CASE(ribreader_basis_and_curves_test) {
    CurveHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(
        "Basis \"catmull-rom\" 1 [1 0 0 0  0 1 0 0  0 0 1 0  0 0 0 1] 4\n"
        "Curves \"cubic\" [4 5] \"nonperiodic\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0  0 1 0 1 1 0 2 1 0 3 1 0 4 1 0]"
        " \"constantwidth\" 0.1\n"
        "Curves \"linear\" [3] \"periodic\" \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.bases_.size(), 1U);
    v3d::rib::requests::Basis::Matrix catmullRom{};
    BOOST_REQUIRE(v3d::rib::namedBasis("catmull-rom", &catmullRom));
    BOOST_CHECK((handler.bases_[0].u == catmullRom));
    BOOST_CHECK_EQUAL(handler.bases_[0].ustep, 1U);
    BOOST_CHECK_EQUAL(v3d::rib::basisName(handler.bases_[0].v), "power");
    BOOST_CHECK_EQUAL(handler.bases_[0].vstep, 4U);

    BOOST_REQUIRE_EQUAL(handler.curves_.size(), 2U);
    BOOST_CHECK(handler.curves_[0].cubic);
    BOOST_CHECK(!handler.curves_[0].periodic);
    BOOST_CHECK((handler.curves_[0].vertices == std::vector<unsigned int>{ 4, 5 }));
    BOOST_CHECK_EQUAL(handler.points_[0], 9U);
    BOOST_REQUIRE_EQUAL(handler.widths_[0].size(), 1U);
    BOOST_CHECK_CLOSE(handler.widths_[0][0], 0.1F, 0.001F);
    BOOST_CHECK(!handler.curves_[1].cubic);
    BOOST_CHECK(handler.curves_[1].periodic);
}

/**
 * A basis RI does not name, a step outside 1 to 4, and a curve type or wrap RI does not define
 * are errors in the scene.
 **/
BOOST_AUTO_TEST_CASE(ribreader_bad_basis_and_curves_test) {
    for (const char* source : { "Basis \"wobbly\" 1 \"bezier\" 3\n", "Basis \"bezier\" 3 \"bezier\" 5\n",
        "Curves \"quintic\" [4] \"nonperiodic\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0]\n",
        "Curves \"cubic\" [4] \"wrapped\" \"P\" [0 0 0 1 0 0 2 0 0 3 0 0]\n" }) {
        CurveHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        BOOST_CHECK_MESSAGE(!read(source, &handler, &reader), source);
        BOOST_CHECK(handler.curves_.empty());
        BOOST_CHECK(handler.bases_.empty());
    }
}

/**
 * A volume is its type, its box, its three voxel counts and its parameters. RenderMan's OpenVDB
 * volume names its file and grid in its string arguments, and each grid it reads by an empty
 * varying array. A shape's varying value is one per voxel, so a bare one has a length.
 **/
BOOST_AUTO_TEST_CASE(ribreader_volume_test) {
    VolumeHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(
        "Volume \"blobbydso:impl_openvdb\" [-1 1 -2 2 -3 3] [0 0 0]"
        " \"constant string[2] blobbydso:stringargs\" [\"smoke.vdb\" \"density:fogvolume\"] \"varying float temperature\" []\n"
        "Volume \"box\" [0 1 0 1 0 1] [2 1 1] \"varying float density\" 0.25 0.5\n", &handler, &reader));
    BOOST_TEST(reader.unrecognised().empty());

    BOOST_TEST_REQUIRE(handler.volumes_.size() == 2U);
    BOOST_TEST(handler.volumes_[0].type == "blobbydso:impl_openvdb");
    BOOST_TEST((handler.volumes_[0].bound == std::array<float, 6> { -1, 1, -2, 2, -3, 3 }));
    BOOST_TEST((handler.volumes_[0].voxels == std::array<unsigned int, 3> { 0, 0, 0 }));
    BOOST_TEST((handler.parameters_[0].strings("blobbydso:stringargs") == std::vector<std::string> { "smoke.vdb", "density:fogvolume" }));
    BOOST_TEST(handler.parameters_[0].has("temperature"));
    BOOST_TEST(handler.parameters_[0].floats("temperature").empty());
    BOOST_TEST(handler.volumes_[1].type == "box");
    BOOST_TEST((handler.volumes_[1].voxels == std::array<unsigned int, 3> { 2, 1, 1 }));
    BOOST_TEST((handler.parameters_[1].floats("density") == std::vector<float> { 0.25F, 0.5F }));
}

/**
 * A volume that gives two voxel counts, or four, is an error in the scene.
 **/
BOOST_AUTO_TEST_CASE(ribreader_volume_of_other_than_three_counts_test) {
    for (const char* source : { "Volume \"box\" [0 1 0 1 0 1] [2 2]\n", "Volume \"box\" [0 1 0 1 0 1] [2 2 2 2]\n" }) {
        VolumeHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        BOOST_CHECK_MESSAGE(!read(source, &handler, &reader), source);
        BOOST_CHECK(handler.volumes_.empty());
    }
}

/**
 * The name of each basis RI defines gives back its matrix, and the matrix its name.
 **/
BOOST_AUTO_TEST_CASE(ribreader_basis_names_test) {
    for (const char* name : { "bezier", "b-spline", "catmull-rom", "hermite", "power" }) {
        v3d::rib::requests::Basis::Matrix matrix{};
        BOOST_REQUIRE(v3d::rib::namedBasis(name, &matrix));
        BOOST_CHECK_EQUAL(v3d::rib::basisName(matrix), name);
    }
    v3d::rib::requests::Basis::Matrix matrix{};
    BOOST_CHECK(v3d::rib::namedBasis("bezier", &matrix));
    BOOST_CHECK((matrix == v3d::rib::requests::Basis::BEZIER));
    matrix[0] = 7;
    BOOST_CHECK(v3d::rib::basisName(matrix).empty());
}

/**
 * A parse error gives the problem and its position, rather than leaving a scene that silently
 * rendered nothing.
 **/
BOOST_AUTO_TEST_CASE(ribreader_error_position_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::string why = stopped("Format 640 480 1\nClipping 1 \"near\"\n", &handler, &reader);
    BOOST_CHECK(why.contains("expected a number"));
    BOOST_CHECK(why.contains("line 2"));
}

/**
 * A lexer error inside a request's arguments is reported as itself, not as the failure of the
 * request that read the end it left.
 **/
BOOST_AUTO_TEST_CASE(ribreader_lexer_error_is_the_cause_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::string string = stopped("Format 640 480 1\nProjection \"perspective\n", &handler, &reader);
    BOOST_TEST(string.contains("unterminated string"));
    BOOST_TEST(!string.contains("expected"));

    v3d::rib::Reader number(boost::make_shared<v3d::log::Logger>());
    const std::string sign = stopped("Clipping 1 -\n", &handler, &number);
    BOOST_TEST(sign.contains("is not a number"));
    BOOST_TEST(!sign.contains("expected"));
}

/**
 * A request the handler refuses stops the read there. The failure gives the handler's reason, the
 * request it refused, and the request's line and column in the source named, and no later request
 * reaches the handler. A primitive and a request of a name and a parameter list are refused alike.
 **/
BOOST_AUTO_TEST_CASE(ribreader_refusal_stops_the_read_test) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        { "WorldBegin\n  Sphere 1 -1 1 360\nWorldEnd\n", "Sphere was refused - a sphere cannot be made here" },
        { "WorldBegin\n  Attribute \"shade\" \"float intersectpriority\" [1]\nWorldEnd\n", "Attribute was refused - no attribute shade" } };
    for (const auto & [source, reason] : cases) {
        RefusingHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        std::istringstream stream(source);
        const std::expected<void, v3d::type::Failure> read = reader.read(stream, &handler, "refused.rib");
        BOOST_REQUIRE_MESSAGE(!read.has_value(), source);
        BOOST_TEST(read.error().reason == reason);
        BOOST_REQUIRE(read.error().place.has_value());
        const v3d::type::Place place = read.error().place.value_or(v3d::type::Place{});
        BOOST_TEST(place.source == "refused.rib");
        BOOST_TEST(place.line == 2U);
        BOOST_TEST(place.column == 3U);
        BOOST_TEST(!handler.ended_);
    }
}

BOOST_AUTO_TEST_CASE(ribreader_missing_file_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    const std::expected<void, v3d::type::Failure> read = reader.read("data/no-such-scene.rib", &handler);
    BOOST_REQUIRE(!read.has_value());
    BOOST_CHECK(read.error().reason.contains("could not open"));
}

/**
 * The standard's own example file end to end: two frames, nested attribute blocks, a matrix
 * spanning lines, structure comments, an inline declaration and unbracketed values.
 **/
BOOST_AUTO_TEST_CASE(ribreader_example_file_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(reader.read("data/example.rib", &handler).has_value());

    BOOST_CHECK_EQUAL(handler.count("FrameBegin"), 2U);
    BOOST_CHECK_EQUAL(handler.count("FrameEnd"), 2U);
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Transform"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Sphere"), 4U);
    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK_EQUAL(handler.count("Option"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Declare"), 2U);
    BOOST_CHECK_EQUAL(handler.count("LightSource"), 3U);
    BOOST_CHECK_EQUAL(handler.count("Illuminate"), 2U);
    BOOST_CHECK_EQUAL(handler.count("Imager"), 1U);
    // the floor polygon is the only geometry with vertices in the file
    BOOST_CHECK_EQUAL(handler.vertices_, 4U);

    // the file's displacement shader reaches the handler with its name
    BOOST_CHECK_EQUAL(handler.count("Displacement"), 1U);
    BOOST_CHECK_EQUAL(handler.displacement_, "MyUserShader");
}

/**
 * A light carries a handle, and a later Illuminate names it by that handle. RIB 3.03
 * writes the handle as a sequence number and later RIB writes a string. Both reach the
 * handler as a string.
 **/
BOOST_AUTO_TEST_CASE(ribreader_light_handles_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "LightSource \"distantlight\" 1 \"intensity\" [2]\n"
        "LightSource \"pointlight\" \"fill\" \"intensity\" [0.5]\n"
        "Illuminate 1 0\n"
        "Illuminate \"fill\" 1\n", &handler, &reader));

    BOOST_REQUIRE_EQUAL(handler.lights_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.lights_[0], "distantlight|1|2.000000");
    BOOST_CHECK_EQUAL(handler.lights_[1], "pointlight|fill|0.500000");
    BOOST_REQUIRE_EQUAL(handler.illuminated_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.illuminated_[0], "1|off");
    BOOST_CHECK_EQUAL(handler.illuminated_[1], "fill|on");
}

/**
 * RenderMan's Light reaches light() with its shader, its handle and its parameters, typed where
 * it names them. A handler that does not override light() ignores it, as an ordinary light, and
 * the reader still recognises it.
 **/
BOOST_AUTO_TEST_CASE(ribreader_renderman_light_test) {
    const std::string source = "Light \"PxrRectLight\" \"key\" \"float intensity\" [3] \"color lightColor\" [1 0.5 0.25]\n";
    CapableHandler capable;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(source, &capable, &reader));
    BOOST_CHECK_EQUAL(capable.renderman_, "PxrRectLight|key|3.000000|0.500000");
    BOOST_CHECK_EQUAL(capable.lights_, 0U);

    CountingHandler counting;
    v3d::rib::Reader other(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(source, &counting, &other));
    BOOST_TEST(counting.lights_.empty());
    BOOST_TEST(other.unrecognised().empty());
}

/**
 * RenderMan's Pattern and Bxdf reach pattern() and bxdf() with their type, their handle and their
 * parameters. A reference parameter holds the output it names as a string. A handler that does
 * not override them ignores them, and the reader still recognises them.
 **/
BOOST_AUTO_TEST_CASE(ribreader_renderman_shading_nodes_test) {
    const std::string source = "Pattern \"ND_constant_color3\" \"tint\" \"color value\" [0.9 0.6 0.2]\n"
                               "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"gold\" \"reference color base_color\" [\"tint:out\"]\n";
    NetworkHandler network;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(source, &network, &reader));
    BOOST_REQUIRE_EQUAL(network.nodes_.size(), 2U);
    BOOST_CHECK_EQUAL(network.nodes_[0], "Pattern|ND_constant_color3|tint|3");
    BOOST_CHECK_EQUAL(network.nodes_[1], "Bxdf|ND_open_pbr_surface_surfaceshader|gold|reference tint:out");

    CountingHandler counting;
    v3d::rib::Reader other(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read(source, &counting, &other));
    BOOST_TEST(other.unrecognised().empty());
}

/**
 * An area light reaches a handler that does not override areaLightSource() as an ordinary
 * light, so a scene using one is still lit.
 **/
BOOST_AUTO_TEST_CASE(ribreader_area_light_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("AreaLightSource \"arealight\" 3 \"intensity\" [4]\n", &handler, &reader));
    BOOST_REQUIRE_EQUAL(handler.lights_.size(), 1U);
    BOOST_CHECK_EQUAL(handler.lights_[0], "arealight|3|4.000000");
}

/**
 * Imager names the shader run over the finished frame, and reaches the handler with its
 * parameters.
 **/
BOOST_AUTO_TEST_CASE(ribreader_imager_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Imager \"background\" \"background\" [0.1 0.2 0.3]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.imager_, "background");
    BOOST_REQUIRE_EQUAL(handler.background_.size(), 1U);
    BOOST_CHECK_CLOSE(handler.background_[0].b, 0.3F, 0.01F);
}

/**
 * Hider names how the renderer decides what the camera sees, and reaches the handler by name.
 **/
BOOST_AUTO_TEST_CASE(ribreader_hider_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Hider \"raytrace\"\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Hider"), 1U);
    BOOST_CHECK_EQUAL(handler.hider_, "raytrace");
    BOOST_CHECK(reader.unrecognised().empty());
}

/**
 * A motion block's times reach the handler, and so does every transform request inside it.
 * Each request is the transformation at one of the times.
 **/
BOOST_AUTO_TEST_CASE(ribreader_motion_block_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "WorldBegin\n"
        "MotionBegin [0 0.5]\n"
        "Translate 0 0 0\n"
        "Translate 1 0 0\n"
        "MotionEnd\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("MotionBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.count("MotionEnd"), 1U);
    BOOST_CHECK_EQUAL(handler.count("Translate"), 2U);
    BOOST_REQUIRE_EQUAL(handler.motionTimes_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.motionTimes_[1], 0.5F);
    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK(reader.unsupported().empty());
}

/**
 * A primitive repeated inside a motion block deforms, and the default handler does not build a
 * deforming primitive. The first pose reaches the handler and the second is read and reported.
 * The request after the block still reads.
 **/
BOOST_AUTO_TEST_CASE(ribreader_deforming_motion_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "WorldBegin\n"
        "MotionBegin [0 1]\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "Polygon \"P\" [0 0 2  2 0 2  2 2 2  0 2 2]\n"
        "MotionEnd\n"
        "Color [0.5 0.5 0.5]\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("Polygon"), 1U);
    BOOST_CHECK_EQUAL(handler.vertices_, 3U);
    BOOST_REQUIRE_EQUAL(reader.unsupported().size(), 1U);
    BOOST_CHECK_EQUAL(reader.unsupported()[0], "deforming Polygon");
    BOOST_CHECK_EQUAL(handler.count("Color"), 1U);
}

/**
 * A handler decides what it supports: an area light, a texture to make and a
 * deforming primitive each reach a handler that takes them, and nothing is reported.
 **/
BOOST_AUTO_TEST_CASE(ribreader_capable_handler_test) {
    CapableHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    std::istringstream stream(
        "MakeTexture \"grid.png\" \"grid.tx\" \"periodic\" \"clamp\" \"gaussian\" 2 3\n"
        "WorldBegin\n"
        "AreaLightSource \"arealight\" 3 \"intensity\" [4]\n"
        "MotionBegin [0 1]\n"
        "Polygon \"P\" [0 0 1  1 0 1  1 1 1]\n"
        "Polygon \"P\" [0 0 2  2 0 2  2 2 2  0 2 2]\n"
        "MotionEnd\n"
        "WorldEnd\n");
    BOOST_REQUIRE(reader.read(stream, &handler).has_value());

    BOOST_CHECK_EQUAL(handler.made_, "grid.png|grid.tx|periodic|clamp|gaussian|2|3");
    BOOST_CHECK_EQUAL(handler.area_, "arealight|3");
    BOOST_CHECK_EQUAL(handler.lights_, 0U);
    BOOST_CHECK((handler.vertices_ == std::vector<unsigned int>{ 3U }));
    BOOST_CHECK((handler.later_.vertices_ == std::vector<unsigned int>{ 4U }));
    BOOST_CHECK(reader.unsupported().empty());
}

/**
 * A Format, a FrameBegin or a PixelFilter width that is not a size is skipped with a warning.
 * Converting an out of range value to an unsigned count is undefined. A Format side above
 * largestResolution, infinite, or between 0 and 1 is not a size. The file still reads, and
 * the requests that are sizes still arrive.
 **/
BOOST_AUTO_TEST_CASE(ribreader_sizes_that_are_not_sizes_are_skipped_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Format 65537 480 1\n"
        "Format 640 1e39 1\n"
        "Format 0.5 480 1\n"
        "PixelFilter \"box\" 0 1\n"
        "FrameBegin 1e30\n"
        "FrameEnd\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 0U);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 0.0F);
    BOOST_CHECK_EQUAL(handler.count("PixelFilter"), 0U);
    BOOST_CHECK_EQUAL(handler.count("FrameBegin"), 0U);
    BOOST_CHECK_EQUAL(handler.count("FrameEnd"), 1U);

    BOOST_REQUIRE(read("Format 64 48 1\nPixelFilter \"box\" 2 2\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 64U);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 2.0F);
}

/**
 * A Format side of zero or less selects the renderer's default for that side, as RI reads it.
 * It arrives as 0, and the other side arrives as named.
 **/
BOOST_AUTO_TEST_CASE(ribreader_format_nonpositive_side_asks_for_the_default_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Format -1 480 1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 1U);
    BOOST_CHECK_EQUAL(handler.width_, 0U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);

    BOOST_REQUIRE(read("Format 640 0 1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 2U);
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 0U);
}

/**
 * A pixel aspect of zero or less selects the device's own. The size still arrives, with
 * square pixels.
 **/
BOOST_AUTO_TEST_CASE(ribreader_default_pixel_aspect_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Format 640 480 -1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);

    BOOST_REQUIRE(read("Format 320 240 1e39\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 320U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);
}

/**
 * A count or a light handle too large for an integer is an error, rather than a conversion
 * that is undefined.
 **/
BOOST_AUTO_TEST_CASE(ribreader_counts_and_handles_out_of_range_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(stopped("PointsPolygons [1e39] [0 1 2] \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader).contains("expected a count"));

    v3d::rib::Reader second(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK(stopped("Illuminate 1e39 1\n", &handler, &second).contains("expected a handle"));
}

/**
 * A quadric has four varying values, one at each corner of its parameter space, so a sphere's
 * varying "Cs" holds four colours, and the reader does not warn that the array is the wrong
 * length.
 **/
BOOST_AUTO_TEST_CASE(ribreader_a_sphere_reads_four_varying_values_test) {
    CountingHandler handler;
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> heard = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(16);
    logger->get()->sinks().push_back(heard);
    v3d::rib::Reader reader(logger);
    BOOST_REQUIRE(read("Sphere 1 -1 1 360 \"Cs\" [1 0 0  0 1 0  0 0 1  1 1 1]\n", &handler, &reader));
    logger->get()->sinks().pop_back();

    BOOST_CHECK_EQUAL(handler.count("Sphere"), 1U);
    BOOST_CHECK_EQUAL(handler.colors_.size(), 4U);
    for (const std::string & line : heard->last_formatted()) {
        BOOST_CHECK_MESSAGE(!line.contains("carries"), line);
    }
}

/**
 * The geometry and instancing requests are recognised, so a scene that uses them reports none of
 * them as unrecognised.
 **/
BOOST_AUTO_TEST_CASE(ribreader_geometry_and_instancing_are_recognised_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(read("ObjectBegin 1\nCone 1 1 360\nObjectEnd\nObjectInstance 1\nCylinder 1 -1 1 360\nHyperboloid 1 0 -1 1 0 1 360\n"
        "Paraboloid 1 0 1 360\nDisk 0 1 360\nTorus 1 0.25 0 360 360\nPoints \"P\" [0 0 0 1 1 1]\n"
        "SubdivisionMesh \"catmull-clark\" [3] [0 1 2] [] [] [] [] \"P\" [0 0 0 1 0 0 0 1 0]\n", &handler, &reader));
    BOOST_TEST(reader.unrecognised().empty());
}

/**
 * The fuzzer's fixture of the geometry and instancing requests reads whole, with nothing
 * unrecognised.
 **/
BOOST_AUTO_TEST_CASE(ribreader_the_geometry_fixture_reads_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(reader.read("data/geometry.rib", &handler).has_value());
    BOOST_TEST(reader.unrecognised().empty());
}

/**
 * A malformed geometry or instancing request is an error, not a crash. The cases are a quadric
 * short of its numbers, an object with no handle, and a subdivision mesh whose tags' counts do
 * not match the arguments it gives.
 **/
BOOST_AUTO_TEST_CASE(ribreader_malformed_geometry_and_instancing_test) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        { "Torus 1 0.25 0 360\n", "expected a number" },
        { "Hyperboloid 1 0 -1 1 0\n", "expected a number" },
        { "ObjectBegin\n", "expected a quoted string" },
        { "ObjectInstance [1]\n", "expected a quoted string" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1] [2] []\n", "two or three argument counts" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1 1] [2] []\n", "more or fewer arguments" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [\"corner\"] [1 0 1] [2] []\n", "expected '['" },
        { "SubdivisionMesh \"loop\" [3] [0 1 2] [corner] [] [] []\n", "expected a quoted string" } };
    for (const auto & [source, error] : cases) {
        CountingHandler handler;
        v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
        const std::string why = stopped(source, &handler, &reader);
        BOOST_CHECK_MESSAGE(why.contains(error), source << " gave " << why);
    }
}

};  // namespace
