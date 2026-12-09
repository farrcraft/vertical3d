/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Footprint.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Globals.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace colour = v3d::moya::colour;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace osl = v3d::moya::osl;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;

/** How far apart two floats a shader and the shading point give may lie. **/
constexpr float kNear = 1.0e-4F;

/** A shader's outputs, each output's floats by its name. **/
using Outputs = std::map<std::string, std::vector<float>>;

/** A ray's hit, the shading point made of it with a footprint, and the globals made of both. **/
struct Shaded {
    kernel::geometry::Ray ray;
    kernel::geometry::Hit hit;
    kernel::surface::ShadingPoint point;
    osl::library::Point globals;
};

/**
 * The scene on the CPU device: its surfaces, the hierarchy rays are traced through, and the
 * services made of them.
 **/
class Stage final {
 public:
    Stage();

    const osl::Services & services() const {
        return services_;
    }

    kernel::camera::Camera camera() const {
        return v3d::moya::camera::fromScene(scene_);
    }

    /**
     * Where a ray from a point along a direction at a time meets the scene first, with a
     * footprint 0.01 wide, as a camera ray's.
     **/
    Shaded shade(const glm::vec3 & from, const glm::vec3 & direction, float time) {
        Shaded out {};
        out.ray.origin = from;
        out.ray.direction = direction;
        out.ray.time = time;
        out.hit = view::trace(device_, tracing_, { out.ray }).value().nearest.front();
        BOOST_TEST_REQUIRE(out.hit.found());
        const kernel::surface::Surfaces held = surfaces_.view();
        out.point = held.at(out.hit, out.ray);
        out.point.footprint = kernel::surface::footprintOf(0.01F, direction, out.point.shading);
        out.globals = osl::globalsOf(held, out.hit, out.ray, out.point, osl::library::kCameraRay);
        return out;
    }

 private:
    scene::Scene scene_;
    v3d::moya::device::CpuDevice device_;
    geometry::Prototypes prototypes_;
    geometry::Surfaces surfaces_;
    view::Tracing tracing_;
    osl::Services services_;
};

/** Where the panel lies: a square stretched to twice its width, turned about z, moved along x. **/
glm::mat4 panelPlacement() {
    return glm::translate(glm::mat4(1.0F), glm::vec3 { 1.0F, 0.0F, 0.0F }) * glm::rotate(glm::mat4(1.0F), 0.3F, glm::vec3 { 0.0F, 0.0F, 1.0F }) *
        glm::scale(glm::mat4(1.0F), glm::vec3 { 2.0F, 1.0F, 1.0F });
}

/** The camera's transformation from its space to the world: below the scene, looking up +z. **/
glm::mat4 cameraPlacement() {
    return glm::translate(glm::mat4(1.0F), glm::vec3 { 0.5F, 0.25F, -20.0F }) * glm::rotate(glm::mat4(1.0F), 0.2F, glm::vec3 { 0.0F, 0.0F, 1.0F });
}

/** A square of side two about the origin in z = 0, facing +z, as one face of four corners. **/
scene::Handle square(scene::Scene & scene, const std::string & name) {
    const scene::Handle out = scene.create("mesh", name);
    scene.set(out, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(out, "vertices", scene::Value::integers({ 4 }));
    scene.set(out, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    return out;
}

void place(scene::Scene & scene, const std::string & name, const scene::Handle & prototype, const glm::mat4 & transform) {
    const scene::Handle instance = scene.create("instance", name);
    scene.set(instance, "prototype", scene::Value::handle(prototype));
    scene.set(instance, "transform", scene::Value::matrix(transform));
}

/**
 * The scene the cases shade: the panel, coloured by a constant Cs, and a wall of the square's own
 * size three units above the origin. A perspective camera of 64 by 48 pixels, whose shutter is
 * open from 0 to 1. A coordinate system, lamp, that moves from the origin to x = 2 over the
 * shutter.
 **/
scene::Scene & build(scene::Scene & scene) {
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(camera, "transform", scene::Value::matrix(cameraPlacement()));
    scene.set(camera, "projection", scene::Value::string("perspective"));
    scene.set(camera, "fov", scene::Value::number(50.0F));
    scene.set(camera, "near", scene::Value::number(0.1F));
    scene.set(camera, "far", scene::Value::number(100.0F));
    scene.set(camera, "shutter", scene::Value::floats({ 0.0F, 1.0F }));
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ 64, 48 }));

    const scene::Handle panel = square(scene, "panel");
    scene.declare(panel,
        scene::Declaration { .name = "Cs",
            .type = scene::Type::Colour,
            .count = scene::Declaration::kAny,
            .fallback = scene::Value::colours({}),
            .interpolation = scene::Interpolation::Constant });
    scene.set(panel, "Cs", scene::Value::colours({ glm::vec3 { 0.2F, 0.4F, 0.6F } }));
    place(scene, "panel", panel, panelPlacement());
    place(scene, "wall", square(scene, "wall"), glm::translate(glm::mat4(1.0F), glm::vec3 { 0.0F, 0.0F, 3.0F }));

    const scene::Handle lamp = scene.create("coordinateSystem", "lamp");
    scene.set(lamp, "transform", { 0.0F, 1.0F },
        { scene::Value::matrix(glm::mat4(1.0F)), scene::Value::matrix(glm::translate(glm::mat4(1.0F), glm::vec3 { 2.0F, 0.0F, 0.0F })) });
    scene.commit();
    scene.apply();
    return scene;
}

/** Builds the scene and gathers, holds and traces its surfaces on the CPU device. **/
Stage::Stage()
    : scene_(scene::kinds()), prototypes_(geometry::gather(build(scene_), nullptr)), surfaces_(device_, prototypes_, colour::Config()),
      tracing_(device_, prototypes_, view::Tracer::Hierarchy, 0.0F),
      services_(scene_, surfaces_.view(), prototypes_.primvarNames,
          [this](const kernel::geometry::Ray & ray) { return view::trace(device_, tracing_, { ray }).value().nearest.front(); }) {}

/** Runs a compiled shader at a point, through the services, and gives each output asked for. **/
Outputs run(const std::string & name, const std::string & oso, const std::vector<std::string> & outputs, const osl::library::Point & point,
    const osl::Services & services) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    const std::expected<void, v3d::type::Failure> loaded = system->load(name, oso);
    BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    const std::expected<osl::Group, v3d::type::Failure> group = system->group(name, outputs);
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    const std::expected<std::vector<float>, v3d::type::Failure> ran = group->run(point, services.table());
    BOOST_TEST_REQUIRE(ran.has_value(), (ran.has_value() ? std::string() : ran.error().reason));
    Outputs out;
    std::size_t at = 0;
    for (std::size_t i = 0; i < outputs.size(); ++i) {
        const std::uint32_t floats = group->floats()[i];
        out[outputs[i]] = std::vector<float>(ran->begin() + static_cast<std::ptrdiff_t>(at), ran->begin() + static_cast<std::ptrdiff_t>(at + floats));
        at += floats;
    }
    return out;
}

glm::vec3 vec3(const std::vector<float> & values) {
    BOOST_TEST_REQUIRE(values.size() == 3U);
    return glm::vec3 { values[0], values[1], values[2] };
}

glm::mat4 mat4(const std::vector<float> & values) {
    BOOST_TEST_REQUIRE(values.size() == 16U);
    return glm::make_mat4(values.data());
}

/** A point through a matrix that may project, divided by its w. **/
glm::vec3 projected(const glm::mat4 & matrix, const glm::vec3 & point) {
    const glm::vec4 out = matrix * glm::vec4(point, 1.0F);
    return glm::vec3(out) / out.w;
}

bool within(const glm::vec3 & expected, const glm::vec3 & actual, float tolerance = kNear) {
    return glm::distance(expected, actual) <= tolerance;
}

bool within(const glm::mat4 & expected, const glm::mat4 & actual) {
    for (int column = 0; column < 4; ++column) {
        if (glm::distance(expected[column], actual[column]) > kNear) {
            return false;
        }
    }
    return true;
}

/** Whether a point lies at one of the panel's four corners. **/
bool atPanelCorner(const glm::vec3 & point) {
    return std::ranges::any_of(std::vector<glm::vec2> { { -1.0F, -1.0F }, { 1.0F, -1.0F }, { 1.0F, 1.0F }, { -1.0F, 1.0F } }, [&](const glm::vec2 & corner) {
        return within(glm::vec3(panelPlacement() * glm::vec4(corner, 0.0F, 1.0F)), point, 1.0e-3F);
    });
}

/** The outputs of the globals shader. **/
std::vector<std::string> globalNames() {
    return { "position", "shading", "geometric", "incident", "surfaceU", "surfaceV", "alongU", "alongV", "acrossX", "acrossY", "uAcrossX", "uAcrossY",
        "vAcrossX", "vAcrossY", "when", "cameraRay", "shadowRay", "back", "objectToWorld", "worldToCamera", "worldToScreen", "worldToNdc", "worldToRaster",
        "lampToWorld", "inLamp" };
}

/**
 * Checks a globals shader's outputs against the shading point they were run at: each global, and
 * each space's matrix against the camera and the scene at the point's time.
 **/
void checkGlobals(const Outputs & out, const Shaded & shaded, const kernel::camera::Camera & camera, const glm::vec3 & where) {
    const kernel::surface::ShadingPoint & point = shaded.point;
    const glm::vec3 position = vec3(out.at("position"));
    BOOST_TEST(within(where, position));
    BOOST_TEST(within(point.position, position));
    BOOST_TEST(within(point.shading, vec3(out.at("shading"))));
    BOOST_TEST(within(point.geometric, vec3(out.at("geometric"))));
    BOOST_TEST(within(glm::vec3 { 0.0F, 0.0F, 1.0F }, vec3(out.at("geometric"))));
    BOOST_TEST(within(glm::normalize(shaded.ray.direction), vec3(out.at("incident"))));
    const float u = out.at("surfaceU").front();
    const float v = out.at("surfaceV").front();
    BOOST_TEST(u == point.uv.x);
    BOOST_TEST(v == point.uv.y);

    // the point is its triangle's first corner moved along dPdu by u and along dPdv by v, and
    // each edge ends at a corner of the panel
    const glm::vec3 alongU = vec3(out.at("alongU"));
    const glm::vec3 alongV = vec3(out.at("alongV"));
    const glm::vec3 first = position - (alongU * u) - (alongV * v);
    BOOST_TEST(atPanelCorner(first));
    BOOST_TEST(atPanelCorner(first + alongU));
    BOOST_TEST(atPanelCorner(first + alongV));

    // the derivatives across x and y are the footprint's axes, and u's and v's are their parts
    // along dPdu and dPdv
    const glm::vec3 acrossX = vec3(out.at("acrossX"));
    const glm::vec3 acrossY = vec3(out.at("acrossY"));
    BOOST_TEST(glm::length(point.footprint.major) > 0.0F);
    BOOST_TEST(within(point.footprint.major, acrossX));
    BOOST_TEST(within(point.footprint.minor, acrossY));
    BOOST_TEST(within(acrossX, (alongU * out.at("uAcrossX").front()) + (alongV * out.at("vAcrossX").front())));
    BOOST_TEST(within(acrossY, (alongU * out.at("uAcrossY").front()) + (alongV * out.at("vAcrossY").front())));

    const float time = out.at("when").front();
    BOOST_TEST(time == shaded.ray.time);
    BOOST_TEST(time == point.time);
    BOOST_TEST(out.at("cameraRay").front() == 1.0F);
    BOOST_TEST(out.at("shadowRay").front() == 0.0F);
    BOOST_TEST(out.at("back").front() == (point.front ? 0.0F : 1.0F));

    BOOST_TEST(within(panelPlacement(), mat4(out.at("objectToWorld"))));
    BOOST_TEST(within(glm::inverse(camera.toWorld), mat4(out.at("worldToCamera"))));
    const glm::vec3 raster = projected(mat4(out.at("worldToRaster")), position);
    const glm::vec2 seen = camera.raster(position);
    BOOST_TEST(within(glm::vec3(seen, 0.0F), glm::vec3(raster.x, raster.y, 0.0F), 1.0e-3F));
    BOOST_TEST(raster.z > 0.0F);
    BOOST_TEST(raster.z < 1.0F);
    const glm::vec3 ndc = projected(mat4(out.at("worldToNdc")), position);
    BOOST_TEST(within(glm::vec3(seen / camera.resolution, 0.0F), glm::vec3(ndc.x, ndc.y, 0.0F)));
    const glm::vec3 screen = projected(mat4(out.at("worldToScreen")), position);
    const glm::vec2 onScreen { camera.screen.x + (ndc.x * (camera.screen.y - camera.screen.x)), camera.screen.w - (ndc.y * (camera.screen.w - camera.screen.z)) };
    BOOST_TEST(within(glm::vec3(onScreen, 0.0F), glm::vec3(screen.x, screen.y, 0.0F)));

    // the lamp moves from the origin to x = 2 over the shutter, and is read at the point's time
    const glm::vec3 lamp { 2.0F * time, 0.0F, 0.0F };
    BOOST_TEST(within(glm::translate(glm::mat4(1.0F), lamp), mat4(out.at("lampToWorld"))));
    BOOST_TEST(within(position - lamp, vec3(out.at("inLamp"))));
}

// a shader's globals are the shading point's, and its matrices the camera's spaces and a scene's
// coordinate system at the point's time: from below the panel, at its back, and from above it
BOOST_AUTO_TEST_CASE(moya_osl_a_shaders_globals_are_the_shading_points_test) {
    Stage stage;
    const kernel::camera::Camera camera = stage.camera();

    const Shaded below = stage.shade({ 0.25F, 0.5F, -5.0F }, { 0.0F, 0.0F, 1.0F }, 0.5F);
    BOOST_TEST(!below.point.front);
    checkGlobals(run("globals", V3D_MOYA_OSL_GLOBALS, globalNames(), below.globals, stage.services()), below, camera, { 0.25F, 0.5F, 0.0F });

    const Shaded above = stage.shade({ 2.5F, -0.5F, 5.0F }, { 0.0F, 0.0F, -1.0F }, 0.25F);
    BOOST_TEST(above.point.front);
    checkGlobals(run("globals", V3D_MOYA_OSL_GLOBALS, globalNames(), above.globals, stage.services()), above, camera, { 2.5F, -0.5F, 0.0F });
}

// getattribute() reads the camera's attributes, the point's instance's name and place, and a
// primvar of its geometry. A name that is none of those is not given
BOOST_AUTO_TEST_CASE(moya_osl_getattribute_reads_the_camera_the_instance_and_primvars_test) {
    Stage stage;
    const kernel::camera::Camera camera = stage.camera();
    const Shaded shaded = stage.shade({ 0.25F, 0.5F, -5.0F }, { 0.0F, 0.0F, 1.0F }, 0.5F);
    const Outputs out = run("attributes", V3D_MOYA_OSL_ATTRIBUTES,
        { "named", "resolution", "pixelAspect", "perspective", "fov", "clip", "shutter", "window", "location", "colour", "unknown" }, shaded.globals,
        stage.services());
    BOOST_TEST(out.at("named").front() == 1.0F);
    BOOST_TEST(out.at("resolution") == (std::vector<float> { 64.0F, 48.0F }), boost::test_tools::per_element());
    BOOST_TEST(out.at("pixelAspect").front() == 1.0F);
    BOOST_TEST(out.at("perspective").front() == 1.0F);
    BOOST_TEST(out.at("fov").front() == 50.0F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(out.at("clip") == (std::vector<float> { 0.1F, 100.0F }), boost::test_tools::per_element());
    BOOST_TEST(out.at("shutter") == (std::vector<float> { 0.0F, 1.0F }), boost::test_tools::per_element());
    BOOST_TEST(out.at("window") == (std::vector<float> { camera.screen.x, camera.screen.y, camera.screen.z, camera.screen.w }),
        boost::test_tools::per_element());
    BOOST_TEST(within(glm::vec3 { 1.0F, 0.0F, 0.0F }, vec3(out.at("location"))));
    BOOST_TEST(within(glm::vec3 { 0.2F, 0.4F, 0.6F }, vec3(out.at("colour"))));
    BOOST_TEST(out.at("unknown").front() == 0.0F);
}

// trace() from a point under the wall meets the wall three units above it, and getmessage()
// gives where, its normal, how far and its instance's name
BOOST_AUTO_TEST_CASE(moya_osl_a_trace_meets_a_known_surface_test) {
    Stage stage;
    const Shaded shaded = stage.shade({ 0.25F, 0.5F, -5.0F }, { 0.0F, 0.0F, 1.0F }, 0.5F);
    const Outputs out = run("traced", V3D_MOYA_OSL_TRACED, { "hit", "reported", "distance", "where", "facing", "named" }, shaded.globals, stage.services());
    BOOST_TEST(out.at("hit").front() == 1.0F);
    BOOST_TEST(out.at("reported").front() == 1.0F);
    BOOST_TEST(out.at("distance").front() == 3.0F, boost::test_tools::tolerance(1.0e-4F));
    BOOST_TEST(within(glm::vec3 { 0.25F, 0.5F, 3.0F }, vec3(out.at("where"))));
    BOOST_TEST(within(glm::vec3 { 0.0F, 0.0F, 1.0F }, vec3(out.at("facing"))));
    BOOST_TEST(out.at("named").front() == 1.0F);
}

// trace() from a point beside the wall meets nothing, and getmessage() gives only that it missed
BOOST_AUTO_TEST_CASE(moya_osl_a_trace_that_misses_meets_nothing_test) {
    Stage stage;
    const Shaded shaded = stage.shade({ 2.5F, -0.5F, 5.0F }, { 0.0F, 0.0F, -1.0F }, 0.25F);
    const Outputs out = run("traced", V3D_MOYA_OSL_TRACED, { "hit", "reported", "distance", "where", "facing", "named" }, shaded.globals, stage.services());
    BOOST_TEST(out.at("hit").front() == 0.0F);
    BOOST_TEST(out.at("reported").front() == 0.0F);
    BOOST_TEST(out.at("distance").front() == -1.0F);
    BOOST_TEST(out.at("named").front() == 0.0F);
}

};  // namespace
