/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Declaration.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/tests/Handlers.h>

#include <sstream>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace v3d::rib::reading {
namespace {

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

};  // namespace
};  // namespace v3d::rib::reading
