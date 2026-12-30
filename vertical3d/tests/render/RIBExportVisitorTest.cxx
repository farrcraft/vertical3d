/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curves.h>
#include <api/curve/Poly.h>
#include <api/log/Logger.h>
#include <api/rib/Accepted.h>
#include <api/rib/Declaration.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Reader.h>
#include <api/rib/Writer.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/render/Triangles.h>
#include <vertical3d/src/render/Varying.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <array>
#include <cstddef>
#include <expected>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>
#include <boost/filesystem/operations.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * What the RIB reader parsed from the file. The tests assert on this rather than on the
 * text, because the export has to be readable by a renderer.
 **/
class ImportHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted format(const v3d::rib::requests::Format & request) override {
        width_ = request.width;
        height_ = request.height;
        return {};
    }
    v3d::rib::Accepted projection(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        projection_ = name;
        return {};
    }
    v3d::rib::Accepted screenWindow(const v3d::rib::requests::ScreenWindow & request) override {
        right_ = request.right;
        top_ = request.top;
        return {};
    }
    v3d::rib::Accepted clipping(const v3d::rib::requests::Clipping & request) override {
        hither_ = request.hither;
        yon_ = request.yon;
        return {};
    }
    v3d::rib::Accepted transform(const glm::mat4x4 & matrix) override {  // NOLINT(build/include_what_you_use)
        camera_ = matrix;
        return {};
    }
    v3d::rib::Accepted concatTransform(const glm::mat4x4 & matrix) override {
        placements_.push_back(matrix);
        return {};
    }
    v3d::rib::Accepted pixelSamples(const glm::uvec2 & samples) override {
        samples_ = samples;
        return {};
    }
    v3d::rib::Accepted hider(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)name;
        (void)parameters;
        hid_ = true;
        return {};
    }
    v3d::rib::Accepted option(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        if (name == "moya" && parameters.has("device")) {
            device_ = parameters.string("device");
        }
        return {};
    }
    v3d::rib::Accepted display(const v3d::rib::requests::Display & request,
        const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        display_ = request;
        return {};
    }
    v3d::rib::Accepted surface(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        (void)parameters;
        surface_ = name;
        return {};
    }
    v3d::rib::Accepted worldBegin() override {
        worlds_++;
        return {};
    }
    v3d::rib::Accepted worldEnd() override {
        worlds_++;
        return {};
    }
    v3d::rib::Accepted attributeBegin() override {
        blocks_++;
        shape_ += "(";
        return {};
    }
    v3d::rib::Accepted attributeEnd() override {
        shape_ += ")";
        return {};
    }
    v3d::rib::Accepted objectBegin(const std::string & handle) override {
        shape_ += "{";
        objects_.push_back(handle);
        return {};
    }
    v3d::rib::Accepted objectEnd() override {
        shape_ += "}";
        return {};
    }
    v3d::rib::Accepted objectInstance(const std::string & handle) override {
        shape_ += "I";
        instances_.push_back(handle);
        return {};
    }
    v3d::rib::Accepted attribute(const std::string & name, const v3d::rib::ParameterList & parameters) override {
        if (name == "identifier") {
            names_.push_back(parameters.string("name"));
        } else if (parameters.has("materials")) {
            materials_.push_back(parameters.strings("materials"));
        }
        return {};
    }
    v3d::rib::Accepted lightSource(const v3d::rib::requests::LightSource & request,
        const v3d::rib::ParameterList & parameters) override {
        lights_.push_back(request.shader);
        order_ += "L";
        froms_.push_back(parameters.points("from").empty() ? glm::vec3(-99.0F) : parameters.points("from").front());
        tos_.push_back(parameters.points("to").empty() ? glm::vec3(-99.0F) : parameters.points("to").front());
        cones_.push_back(parameters.number("coneangle", -1.0F));
        intensities_.push_back(parameters.number("intensity", -1.0F));
        return {};
    }
    v3d::rib::Accepted polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) override {
        order_ += "P";
        if (shape_.empty() || shape_.back() != 'P') {
            shape_ += "P";
        }
        faces_++;
        corners_ += vertices;
        points_ = parameters.points("P");
        if (points_.size() == 3) {
            triangles_.push_back({ points_[0], points_[1], points_[2] });
        }
        return {};
    }

    /**
     * A mesh's faces, each booked as polygon() books a polygon, with its corners taken from the
     * mesh's points by index.
     **/
    v3d::rib::Accepted pointsPolygons(const v3d::rib::requests::PointsPolygons & request,
        const v3d::rib::ParameterList & parameters) override {
        const std::vector<glm::vec3> points = parameters.points("P");
        std::size_t at = 0;
        for (const unsigned int count : request.counts) {
            v3d::rib::ParameterList face;
            std::vector<float> corners;
            for (unsigned int corner = 0; corner < count; ++corner) {
                const glm::vec3 & point = points.at(request.indices.at(at + corner));
                corners.insert(corners.end(), { point.x, point.y, point.z });
            }
            face.add("P", v3d::rib::Declaration(v3d::rib::Declaration::Storage::VERTEX,
                v3d::rib::Declaration::Type::POINT, 1), corners, {});
            if (v3d::rib::Accepted taken = polygon(count, face); !taken) {
                return taken;
            }
            at += count;
        }
        return {};
    }

    std::vector<std::string> lights_;
    std::vector<glm::vec3> froms_;
    std::vector<glm::vec3> tos_;
    std::vector<float> cones_;
    std::vector<float> intensities_;
    std::string order_;
    // each block as brackets, with a P inside for the polygons a block holds, an object as
    // braces and an I for each instance of one
    std::string shape_;
    std::vector<std::string> objects_;
    std::vector<std::string> instances_;
    std::vector<glm::mat4x4> placements_;
    std::vector<std::string> names_;
    /** Each list of materials by slot, in the order they were read. **/
    std::vector<std::vector<std::string>> materials_;
    std::vector<glm::vec3> points_;
    std::vector<std::array<glm::vec3, 3>> triangles_;
    glm::mat4x4 camera_ = glm::mat4x4(1.0F);
    std::string projection_;
    glm::uvec2 samples_ = glm::uvec2(0U);
    /** Whether a Hider request was read. **/
    bool hid_ = false;
    std::string device_;
    v3d::rib::requests::Display display_;
    std::string surface_;
    float right_ = 0.0F;
    float top_ = 0.0F;
    float hither_ = 0.0F;
    float yon_ = 0.0F;
    unsigned int width_ = 0;
    unsigned int height_ = 0;
    unsigned int faces_ = 0;
    unsigned int corners_ = 0;
    unsigned int worlds_ = 0;
    unsigned int blocks_ = 0;
};

/**
 * A handler that refuses each mesh, as a renderer refuses one its scene does not admit, and
 * counts the world blocks it is sent.
 **/
class RefusingHandler final : public v3d::rib::Handler {
 public:
    v3d::rib::Accepted pointsPolygons(const v3d::rib::requests::PointsPolygons & request, const v3d::rib::ParameterList & parameters) override {
        (void)request;
        (void)parameters;
        return v3d::type::fail("no mesh here");
    }
    v3d::rib::Accepted worldEnd() override {
        ended_ = true;
        return {};
    }
    bool ended_ = false;
};

v3d::type::camera::Camera camera(bool orthographic) {
    v3d::type::camera::Profile profile("export");
    profile.orthographic(orthographic);
    profile.orthoZoom(2.0F);
    profile.pixelAspect(4.0F / 3.0F);
    profile.fov(50.0F);
    profile.clipping(glm::vec2(0.5F, 250.0F));
    profile.eye(glm::vec3(0.0F, 0.0F, -8.0F));

    v3d::type::camera::Camera result(profile);
    result.profile().size(glm::uvec2(320, 240));
    result.createProjection();
    result.createView();
    return result;
}

std::string exportScene(const boost::shared_ptr<v3d::editor::scene::Scene> & scene, const v3d::editor::render::RIBExportVisitor::Output & output) {
    std::ostringstream stream;
    v3d::rib::Writer writer(&stream);
    v3d::editor::render::RIBExportVisitor visitor(&writer);
    visitor.begin(camera(false), output);
    scene->accept(&visitor);
    BOOST_REQUIRE(visitor.end().has_value());
    return stream.str();
}

std::string exportScene(const boost::shared_ptr<v3d::editor::scene::Scene> & scene, bool orthographic) {
    std::ostringstream stream;
    v3d::rib::Writer writer(&stream);
    v3d::editor::render::RIBExportVisitor visitor(&writer);
    const v3d::type::camera::Camera view = camera(orthographic);
    v3d::editor::render::RIBExportVisitor::Output output;
    output.settings.size = glm::uvec2(320, 240);
    visitor.begin(view, output);
    scene->accept(&visitor);
    BOOST_REQUIRE(visitor.end().has_value());
    return stream.str();
}

bool reimport(const std::string & source, ImportHandler * handler) {
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());
    std::istringstream stream(source);
    return reader.read(stream, handler).has_value();
}

/**
 * A request the handler refuses ends the export. The shot returns the refusal, and the handler is
 * sent nothing after it, so the world block it was in is never closed.
 **/
BOOST_AUTO_TEST_CASE(ribexport_refusal_ends_the_shot_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube()));
    v3d::editor::render::RIBExportVisitor::Output output;
    output.settings.size = glm::uvec2(320, 240);

    RefusingHandler handler;
    const std::expected<void, v3d::type::Failure> shot =
        v3d::editor::render::shoot(&handler, *scene, scene->evaluate(), camera(false).profile(), output);
    BOOST_REQUIRE(!shot.has_value());
    BOOST_TEST(shot.error().reason == "no mesh here");
    BOOST_TEST(!handler.ended_);
}

/**
 * A cube out of the editor comes back as six faces of four corners, inside one world block. Its
 * block is named after the item, and the light the scene is given is named before it.
 **/
BOOST_AUTO_TEST_CASE(ribexport_round_trip_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(cube);

    const std::string exported = exportScene(scene, false);

    // beside the executable, so that a person can render it and check the image by eye. A
    // round trip through the reader cannot check what the render looks like
    boost::filesystem::create_directory("data_out");
    std::ofstream file("data_out/export.rib");
    file << exported;
    file.close();

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exported, &handler));

    BOOST_CHECK_EQUAL(handler.width_, 320U);
    BOOST_CHECK_EQUAL(handler.height_, 240U);
    BOOST_CHECK_EQUAL(handler.worlds_, 2U);
    BOOST_CHECK_EQUAL(handler.blocks_, 1U);
    // each of the cube's six faces is two triangles
    BOOST_CHECK_EQUAL(handler.faces_, 12U);
    BOOST_CHECK_EQUAL(handler.corners_, 36U);
    BOOST_REQUIRE_EQUAL(handler.names_.size(), 2U);
    BOOST_CHECK_EQUAL(handler.names_[0], "camera light");
    BOOST_CHECK_EQUAL(handler.names_[1], cube->name());
}

/**
 * A face that is not convex is sent as triangles that stay inside it, each winding
 * counter-clockwise seen from the side the face is seen from.
 **/
BOOST_AUTO_TEST_CASE(ribexport_concave_face_test) {
    // an L of six corners, which a Polygon of six would draw across its notch. A face is built
    // clockwise seen from where it faces, which is +z here
    const v3d::brep::build::Polygons ell = v3d::brep::build::Polygons::of({ { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(0.0F, 2.0F, 0.0F), glm::vec3(1.0F, 2.0F, 0.0F),
        glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F) } });
    const boost::shared_ptr<v3d::brep::BRep> shape = v3d::brep::build::mesh(ell, v3d::brep::build::Options{}).value().mesh;
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(shape));

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));
    BOOST_CHECK_EQUAL(handler.faces_, 4U);
    BOOST_CHECK_EQUAL(handler.corners_, 12U);
    BOOST_REQUIRE_EQUAL(handler.triangles_.size(), 4U);
    float area = 0.0F;
    for (const std::array<glm::vec3, 3>& triangle : handler.triangles_) {
        // counter-clockwise seen from +z, where the face faces, and none in the notch above x 1,
        // y 1
        const float signed_ = glm::cross(triangle[1] - triangle[0], triangle[2] - triangle[0]).z / 2.0F;
        BOOST_CHECK_GT(signed_, 0.0F);
        area += signed_;
        const glm::vec3 middle = (triangle[0] + triangle[1] + triangle[2]) / 3.0F;
        BOOST_CHECK(middle.x <= 1.0F || middle.y <= 1.0F);
    }
    BOOST_CHECK_CLOSE(area, 3.0F, 0.001F);
}

/**
 * Two meshes are two attribute blocks, each with its own placement.
 **/
BOOST_AUTO_TEST_CASE(ribexport_placement_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    first->translation(glm::vec3(3.0F, 4.0F, 5.0F));
    scene->add(first);
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane()));

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));

    BOOST_CHECK_EQUAL(handler.blocks_, 2U);
    BOOST_REQUIRE_EQUAL(handler.placements_.size(), 2U);

    // the placement carries the mesh's transform, and a transpose here would move the object
    // to where its axes point instead
    const glm::vec4 moved = handler.placements_[0] * glm::vec4(0.0F, 0.0F, 0.0F, 1.0F);
    BOOST_CHECK_CLOSE(moved.x, 3.0F, 0.01F);
    BOOST_CHECK_CLOSE(moved.y, 4.0F, 0.01F);
    BOOST_CHECK_CLOSE(moved.z, 5.0F, 0.01F);
}

/**
 * The camera the export names is the view's, and its aperture is written out rather than
 * left for a reader to derive from the frame aspect.
 **/
BOOST_AUTO_TEST_CASE(ribexport_camera_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();

    ImportHandler orthographic;
    BOOST_REQUIRE(reimport(exportScene(scene, true), &orthographic));
    BOOST_CHECK_EQUAL(orthographic.projection_, "orthographic");
    BOOST_CHECK_CLOSE(orthographic.top_, 2.0F, 0.01F);
    BOOST_CHECK_CLOSE(orthographic.right_, 2.0F * 4.0F / 3.0F, 0.01F);
    BOOST_CHECK_CLOSE(orthographic.hither_, 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(orthographic.yon_, 250.0F, 0.01F);

    ImportHandler perspective;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &perspective));
    BOOST_CHECK_EQUAL(perspective.projection_, "perspective");
    BOOST_CHECK_CLOSE(perspective.top_, 1.0F, 0.01F);
    BOOST_CHECK_CLOSE(perspective.right_, 4.0F / 3.0F, 0.01F);

    // a view matrix is the world to camera transformation, so it puts an eye eight units
    // back at the origin of camera space
    const glm::vec4 eye = perspective.camera_ * glm::vec4(0.0F, 0.0F, -8.0F, 1.0F);
    BOOST_CHECK_SMALL(eye.x, 0.01F);
    BOOST_CHECK_SMALL(eye.y, 0.01F);
    BOOST_CHECK_SMALL(eye.z, 0.01F);
}

/**
 * An empty scene is still a valid file: a header, a camera and an empty world block.
 **/
BOOST_AUTO_TEST_CASE(ribexport_empty_scene_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));
    BOOST_CHECK_EQUAL(handler.worlds_, 2U);
    BOOST_CHECK_EQUAL(handler.faces_, 0U);
}

/**
 * A shot leaves out an item that is not shown in renders, and everything beneath it. An item
 * hidden only in the views is still rendered.
 **/
BOOST_AUTO_TEST_CASE(ribexport_leaves_out_what_renders_do_not_show_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Group> holder = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> held = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> beside = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(holder);
    scene->add(held);
    scene->add(beside);
    scene->parent(held->id(), holder->id());
    const auto faces = [&scene]() {
        std::ostringstream stream;
        v3d::editor::render::RIBExportVisitor::Output output;
        output.settings.size = glm::uvec2(320, 240);
        BOOST_REQUIRE(v3d::editor::render::writeShot(&stream, *scene, scene->evaluate(), camera(false).profile(), output).has_value());
        ImportHandler handler;
        BOOST_REQUIRE(reimport(stream.str(), &handler));
        return handler.faces_;
    };

    const unsigned int both = faces();
    BOOST_CHECK_GT(both, 0U);
    beside->shown({ .views = false, .renders = true });
    BOOST_CHECK_EQUAL(faces(), both);
    holder->shown({ .views = true, .renders = false });
    BOOST_CHECK_EQUAL(faces(), both / 2);
    beside->shown({ .views = true, .renders = false });
    BOOST_CHECK_EQUAL(faces(), 0U);
}

BOOST_AUTO_TEST_CASE(ribexport_lights_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane()));

    const boost::shared_ptr<v3d::editor::scene::item::Light> point = boost::make_shared<v3d::editor::scene::item::Light>();
    point->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    point->emission({ .type = v3d::editor::scene::item::Light::Type::Point, .intensity = 12.0F });
    scene->add(point);

    // a spot turned a quarter about y shines along +x
    const boost::shared_ptr<v3d::editor::scene::item::Light> spot = boost::make_shared<v3d::editor::scene::item::Light>();
    spot->translation(glm::vec3(0.0F, 5.0F, 0.0F));
    spot->rotation(glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 1.0F, 0.0F)));
    spot->emission({ .type = v3d::editor::scene::item::Light::Type::Spot, .cone = 0.4F, .delta = 0.05F });
    scene->add(spot);
    scene->add(boost::make_shared<v3d::editor::scene::item::Light>());
    scene->items().back()->rotation(glm::angleAxis(glm::radians(180.0F), glm::vec3(1.0F, 0.0F, 0.0F)));
    v3d::editor::scene::item::as<v3d::editor::scene::item::Light>(scene->items().back())->emission({ .type = v3d::editor::scene::item::Light::Type::Distant });

    // a camera item is not written: the export renders from the camera it is given
    scene->add(boost::make_shared<v3d::editor::scene::item::Camera>());

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));

    // every light is RI's standard shader for its type, written before every mesh, though
    // the plane comes first in the scene. The plane is two triangles
    BOOST_REQUIRE_EQUAL(handler.lights_.size(), 3U);
    BOOST_CHECK_EQUAL(handler.lights_[0], "pointlight");
    BOOST_CHECK_EQUAL(handler.lights_[1], "spotlight");
    BOOST_CHECK_EQUAL(handler.lights_[2], "distantlight");
    BOOST_CHECK_EQUAL(handler.order_, "LLLPP");

    // in world space: from where the light is, to one unit along its +z axis
    BOOST_CHECK_SMALL(glm::distance(handler.froms_[0], glm::vec3(1.0F, 2.0F, 3.0F)), 0.0001F);
    BOOST_CHECK_CLOSE(handler.intensities_[0], 12.0F, 0.001F);
    BOOST_CHECK_SMALL(glm::distance(handler.tos_[1], glm::vec3(1.0F, 5.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_CLOSE(handler.cones_[1], 0.4F, 0.001F);
    BOOST_CHECK_SMALL(glm::distance(handler.tos_[2], glm::vec3(0.0F, 0.0F, -1.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(ribexport_picture_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane()));
    v3d::editor::render::RIBExportVisitor::Output output;
    output.settings.size = glm::uvec2(200, 100);
    output.settings.samples = 3;
    output.file = "C:/renders/frame.png";

    // the settings give the picture's size, its samples and its device, and the display names the
    // file the picture is written to. No hider is written, since moya renders by path tracing alone
    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, output), &handler));
    BOOST_CHECK_EQUAL(handler.width_, 200U);
    BOOST_CHECK_EQUAL(handler.height_, 100U);
    BOOST_CHECK(handler.samples_ == glm::uvec2(3U, 3U));
    BOOST_CHECK_EQUAL(handler.device_, "cpu");
    BOOST_CHECK(!handler.hid_);
    BOOST_CHECK_EQUAL(handler.display_.name, "C:/renders/frame.png");
    BOOST_CHECK_EQUAL(handler.display_.type, "file");
    // the world begins with no surface, and lists what it holds as having no material
    BOOST_CHECK_EQUAL(handler.surface_, "");
    BOOST_CHECK(handler.materials_ == (std::vector<std::vector<std::string>>{ { "" } }));

    // with no file the picture stays in the renderer
    output.file.clear();
    ImportHandler kept;
    BOOST_REQUIRE(reimport(exportScene(scene, output), &kept));
    BOOST_CHECK_EQUAL(kept.display_.type, "framebuffer");

    // a render asked of the GPU names it
    output.settings.device = v3d::editor::scene::RenderSettings::Device::Gpu;
    ImportHandler gpu;
    BOOST_REQUIRE(reimport(exportScene(scene, output), &gpu));
    BOOST_CHECK_EQUAL(gpu.device_, "gpu");
}

BOOST_AUTO_TEST_CASE(ribexport_default_light_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane()));

    // a scene with no light is lit from the camera, the way it looks, before every mesh
    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));
    BOOST_REQUIRE_EQUAL(handler.lights_.size(), 1U);
    BOOST_CHECK_EQUAL(handler.lights_[0], "distantlight");
    BOOST_CHECK_EQUAL(handler.order_, "LPP");
    BOOST_CHECK_SMALL(glm::distance(handler.froms_[0], glm::vec3(0.0F, 0.0F, -8.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(handler.tos_[0], glm::vec3(0.0F, 0.0F, -7.0F)), 0.0001F);

    // and a scene with a light of its own gets none of the camera's
    scene->add(boost::make_shared<v3d::editor::scene::item::Light>());
    ImportHandler lit;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &lit));
    BOOST_REQUIRE_EQUAL(lit.lights_.size(), 1U);
    BOOST_CHECK_EQUAL(lit.lights_[0], "pointlight");
}

BOOST_AUTO_TEST_CASE(ribexport_hierarchy_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Group> outer = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> held = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> inner = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::plane());
    const boost::shared_ptr<v3d::editor::scene::item::Group> empty = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    outer->translation(glm::vec3(0.0F, 10.0F, 0.0F));
    held->translation(glm::vec3(2.0F, 0.0F, 0.0F));
    light->translation(glm::vec3(0.0F, 0.0F, 3.0F));
    scene->add(outer);
    scene->add(held);
    scene->add(inner);
    scene->add(empty);
    scene->add(light);
    scene->parent(held->id(), outer->id());
    scene->parent(inner->id(), held->id());
    scene->parent(empty->id(), outer->id());
    scene->parent(light->id(), outer->id());

    ImportHandler handler;
    BOOST_REQUIRE(reimport(exportScene(scene, false), &handler));

    // the group's block holds the mesh's, which holds the mesh beneath it. A group with no
    // mesh beneath it, and a light, write no block
    BOOST_CHECK_EQUAL(handler.shape_, "((P(P)))");
    BOOST_CHECK_EQUAL(handler.blocks_, 3U);
    // the light is named at world level, before the blocks
    const std::vector<std::string> names{ light->name(), outer->name(), held->name(), inner->name() };
    BOOST_CHECK(handler.names_ == names);

    // each block holds its item's local matrix, which RI composes as the editor does
    BOOST_REQUIRE_EQUAL(handler.placements_.size(), 3U);
    BOOST_CHECK(handler.placements_[0] == outer->matrix());
    BOOST_CHECK(handler.placements_[1] == held->matrix());
    BOOST_CHECK(handler.placements_[2] == inner->matrix());

    // the light is written at world level, where the group puts it
    BOOST_REQUIRE_EQUAL(handler.froms_.size(), 1U);
    BOOST_CHECK_SMALL(glm::distance(handler.froms_[0], glm::vec3(0.0F, 10.0F, 3.0F)), 0.0001F);
    BOOST_CHECK_EQUAL(handler.order_, "LPPPP");
}

/**
 * Geometry two items show is one object, written in the first item's block and placed by each.
 * Once one of them is left out of renders, the other writes it as any mesh.
 **/
BOOST_AUTO_TEST_CASE(ribexport_a_shared_mesh_is_one_object_placed_twice_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> left = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> right = boost::make_shared<v3d::editor::scene::item::Mesh>(left->geometry());
    right->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    scene->add(left);
    scene->add(right);
    const auto shot = [&scene](ImportHandler * handler) {
        std::ostringstream stream;
        v3d::editor::render::RIBExportVisitor::Output output;
        output.settings.size = glm::uvec2(320, 240);
        BOOST_REQUIRE(v3d::editor::render::writeShot(&stream, *scene, scene->evaluate(), camera(false).profile(), output).has_value());
        BOOST_REQUIRE(reimport(stream.str(), handler));
    };

    ImportHandler shared;
    shot(&shared);
    BOOST_CHECK_EQUAL(shared.shape_, "({P}I)(I)");
    BOOST_CHECK(shared.objects_ == std::vector<std::string>{ "1" });
    BOOST_CHECK(shared.instances_ == (std::vector<std::string>{ "1", "1" }));
    // the cube's twelve triangles, once
    BOOST_CHECK_EQUAL(shared.faces_, 12U);
    BOOST_REQUIRE_EQUAL(shared.placements_.size(), 2U);
    BOOST_CHECK(shared.placements_[1] == right->matrix());

    right->shown({ .views = true, .renders = false });
    ImportHandler alone;
    shot(&alone);
    BOOST_CHECK_EQUAL(alone.shape_, "(P)");
    BOOST_CHECK(alone.objects_.empty());
    BOOST_CHECK_EQUAL(alone.faces_, 12U);
}

/**
 * A curve item writes Curves only when its style says it renders: a run of curves with one
 * basis and wrap is one request, after a Basis when they are cubic, at the style's width.
 **/
BOOST_AUTO_TEST_CASE(ribexport_curves_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Curve> guide = v3d::editor::scene::item::create_curve(v3d::editor::scene::item::CurveType::Bezier);
    scene->add(guide);
    BOOST_CHECK(exportScene(scene, false).find("Curves") == std::string::npos);

    // two Catmull-Rom curves make one run, and a poly curve after them another
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    const std::vector<glm::vec3> points{ { 0, 0, 0 }, { 1, 1, 0 }, { 2, 0, 0 } };
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::Poly{ points }, .closed = true }).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Curve> hair = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    hair->style({ .renders = true, .width = 0.25F });
    scene->add(hair);

    const std::string written = exportScene(scene, false);
    BOOST_CHECK(written.find("Basis \"bezier\" 3 \"catmull-rom\" 1") != std::string::npos);
    BOOST_CHECK(written.find("Curves \"cubic\" [ 5 5 ] \"nonperiodic\"") != std::string::npos);
    BOOST_CHECK(written.find("Curves \"linear\" [ 3 ] \"periodic\"") != std::string::npos);
    BOOST_CHECK(written.find("\"constantwidth\" [ 0.25 ]") != std::string::npos);

    // and it reads back as RIB
    ImportHandler handler;
    BOOST_CHECK(reimport(written, &handler));
}

/** The line of the first PointsPolygons a scene's export writes. **/
std::string meshLine(const boost::shared_ptr<v3d::editor::scene::Scene> & scene) {
    const std::string written = exportScene(scene, false);
    ImportHandler handler;
    BOOST_CHECK(reimport(written, &handler));
    const std::size_t begins = written.find("PointsPolygons");
    BOOST_REQUIRE(begins != std::string::npos);
    return written.substr(begins, written.find('\n', begins) - begins);
}

/** Every face of a mesh. **/
std::vector<v3d::brep::Index> everyFace(const v3d::brep::BRep & mesh) {
    std::vector<v3d::brep::Index> faces(mesh.faceCount());
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        faces[face] = face;
    }
    return faces;
}

/**
 * A mesh that holds no attribute writes its points, and a white Cs in place of a colour. The
 * triangles wind counter-clockwise from outside, which is up the z axis here.
 **/
BOOST_AUTO_TEST_CASE(ribexport_a_mesh_of_no_attribute_writes_its_points_and_white_test) {
    const v3d::brep::build::Polygons square = v3d::brep::build::Polygons::of({ { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F),
        glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) } });
    const boost::shared_ptr<v3d::brep::BRep> shape = v3d::brep::build::mesh(square, v3d::brep::build::Options{}).value().mesh;
    BOOST_REQUIRE(shape->attributes().layers().empty());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(shape));
    BOOST_CHECK_EQUAL(meshLine(scene), "PointsPolygons [ 3 3 ] [ 0 3 2 2 1 0 ] \"constant color Cs\" [ 1 1 1 ] \"P\" [ 0 0 0 0 1 0 1 1 0 1 0 0 ]");
}

/**
 * A mesh's normals are N, at vertex where every corner at a point holds the same one and
 * facevarying otherwise. A mesh whose faces are all flat writes none, and its UVs are st.
 **/
BOOST_AUTO_TEST_CASE(ribexport_a_smooth_mesh_writes_its_normals_test) {
    const boost::shared_ptr<v3d::brep::BRep> round = v3d::brep::cylinder();
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(round));

    // a primitive is made flat, with UVs a seam splits
    std::string line = meshLine(scene);
    BOOST_CHECK(line.find("normal N") == std::string::npos);
    BOOST_CHECK(line.find("\"facevarying float[2] st\"") != std::string::npos);

    BOOST_REQUIRE(v3d::brep::setFlat(*round, everyFace(*round), false).has_value());
    line = meshLine(scene);
    BOOST_CHECK(line.find("\"vertex normal N\"") != std::string::npos);

    // one flat face parts the normals at its corners
    BOOST_REQUIRE(v3d::brep::setFlat(*round, { 0 }, true).has_value());
    line = meshLine(scene);
    BOOST_CHECK(line.find("\"facevarying normal N\"") != std::string::npos);
    BOOST_CHECK(line.find("\"constant color Cs\" [ 1 1 1 ]") != std::string::npos);
}

/**
 * A colour on points is a vertex Cs, and one on corners is facevarying where the corners at a
 * point differ. Each corner's value is the one its face holds.
 **/
BOOST_AUTO_TEST_CASE(ribexport_a_painted_mesh_writes_its_colours_test) {
    const boost::shared_ptr<v3d::brep::BRep> box = v3d::brep::cube();
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(box));

    BOOST_REQUIRE(v3d::brep::setColor(*box, v3d::brep::Domain::Point, { 0 }, glm::vec4(1.0F, 0.0F, 0.0F, 0.5F)).has_value());
    BOOST_CHECK(meshLine(scene).find("\"vertex color Cs\"") != std::string::npos);

    // each face a colour of its own, which every corner of each of its triangles holds
    for (v3d::brep::Index face = 0; face < box->faceCount(); face++) {
        const glm::vec4 colour(static_cast<float>(face) / 8.0F, 0.25F, 0.5F, 1.0F);
        BOOST_REQUIRE(v3d::brep::setColor(*box, v3d::brep::Domain::Face, { face }, colour).has_value());
    }
    BOOST_CHECK(meshLine(scene).find("\"facevarying color Cs\"") != std::string::npos);
    const v3d::editor::render::Triangles cut = v3d::editor::render::Triangles::of(*box);
    BOOST_REQUIRE(cut.colors.has_value());
    if (!cut.colors) {
        return;
    }
    const v3d::editor::render::Varying<glm::vec3>& colours = *cut.colors;
    BOOST_REQUIRE(colours.corners);
    BOOST_REQUIRE_EQUAL(colours.values.size(), cut.indices.size());
    for (std::size_t triangle = 0; triangle < cut.indices.size() / 3; triangle++) {
        const std::size_t first = triangle * 3;
        // the face of the triangle is the one that faces the same way
        const glm::vec3 one = cut.points[static_cast<std::size_t>(cut.indices[first])];
        const glm::vec3 two = cut.points[static_cast<std::size_t>(cut.indices[first + 1])];
        const glm::vec3 three = cut.points[static_cast<std::size_t>(cut.indices[first + 2])];
        const glm::vec3 facing = glm::normalize(glm::cross(two - one, three - one));
        std::size_t found = box->faceCount();
        for (v3d::brep::Index face = 0; face < box->faceCount(); face++) {
            if (glm::dot(box->face(face)->normal(), facing) > 0.99F) {
                found = face;
            }
        }
        BOOST_REQUIRE_LT(found, box->faceCount());
        for (std::size_t corner = first; corner < first + 3; corner++) {
            BOOST_CHECK(colours.values[corner] == glm::vec3(static_cast<float>(found) / 8.0F, 0.25F, 0.5F));
        }
    }
}

/**
 * A mesh is written as its deformers leave it. Two items that show one geometry share an object
 * only while neither is deformed.
 **/
BOOST_AUTO_TEST_CASE(ribexport_a_deformed_mesh_writes_its_shape_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(first->geometry());
    v3d::editor::scene::Scene scene;
    scene.add(first);
    scene.add(second);
    const auto shot = [&scene](ImportHandler* handler) {
        v3d::editor::render::RIBExportVisitor::Output output;
        output.settings.size = glm::uvec2(320, 240);
        return v3d::editor::render::shoot(handler, scene, scene.evaluate(), camera(false).profile(), output).has_value();
    };
    ImportHandler plain;
    BOOST_REQUIRE(shot(&plain));
    BOOST_CHECK_EQUAL(plain.objects_.size(), 1U);
    BOOST_CHECK_EQUAL(plain.triangles_.size(), 12U);

    BOOST_REQUIRE(scene.deformers(first->id(), v3d::editor::test::offset(1, 2.0F)));
    BOOST_REQUIRE(scene.deformers(second->id(), v3d::editor::test::offset(2, -3.0F)));
    ImportHandler bent;
    BOOST_REQUIRE(shot(&bent));
    BOOST_CHECK(bent.objects_.empty());
    BOOST_REQUIRE_EQUAL(bent.triangles_.size(), 24U);
    for (std::size_t triangle = 0; triangle < bent.triangles_.size(); triangle++) {
        const float by = triangle < 12U ? 2.0F : -3.0F;
        for (std::size_t point = 0; point < 3U; point++) {
            BOOST_CHECK_SMALL(bent.triangles_[triangle][point].x - plain.triangles_[triangle % 12U][point].x - by, 0.0001F);
        }
    }
}

};  // namespace
