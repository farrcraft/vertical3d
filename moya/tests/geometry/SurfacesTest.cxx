/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Cache.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Placed.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Derivatives.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::moya::colour;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;
typedef v3d::moya::device::CpuDevice CpuDevice;

/** A scene's surfaces and its hits for some rays, through the hierarchy. **/
struct Shaded {
    geometry::Prototypes prototypes;
    std::vector<kernel::geometry::Ray> rays;
    std::vector<kernel::surface::ShadingPoint> points;
};

/** A primvar's declaration of three floats a value, of any count. **/
scene::Declaration primvar(const std::string & name, scene::Type type, scene::Interpolation interpolation) {
    return scene::Declaration { .name = name,
        .type = type,
        .count = scene::Declaration::kAny,
        .fallback = type == scene::Type::Colour ? scene::Value::colours({}) : scene::Value::normals({}),
        .interpolation = interpolation };
}

/** A ray from a point towards another, at a time. **/
kernel::geometry::Ray towards(const glm::vec3 & from, const glm::vec3 & to, float time = 0.0F) {
    kernel::geometry::Ray ray;
    ray.origin = from;
    ray.direction = glm::normalize(to - from);
    ray.time = time;
    return ray;
}

/** The shading point of each ray's nearest hit through a scene's hierarchy. **/
Shaded shade(const scene::Scene & scene, const std::vector<kernel::geometry::Ray> & rays) {
    Shaded out { .prototypes = geometry::gather(scene, {}), .rays = rays, .points = {} };
    CpuDevice device;
    const view::Traced traced = view::trace(device, out.prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, out.prototypes, colour::Config());
    const kernel::surface::Surfaces view = surfaces.view();
    for (std::size_t i = 0; i < rays.size(); ++i) {
        out.points.push_back(view.at(traced.nearest[i], rays[i]));
    }
    return out;
}

/** A primvar's value at a shading point, read through a scene's surfaces. **/
bool readAt(const scene::Scene & scene, const kernel::geometry::Ray & ray, std::uint32_t name, glm::vec3 & out) {
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, { ray }, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    float value[3] {};
    const bool found = held.read(held.at(traced.nearest.front(), ray), name, value, 3U);
    out = glm::vec3 { value[0], value[1], value[2] };
    return found;
}

/** A square of side two about the origin in z = 0, facing +z, as one face of four corners. **/
scene::Handle square(scene::Scene & scene, const std::string & name) {
    const scene::Handle out = scene.create("mesh", name);
    scene.set(out, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(out, "vertices", scene::Value::integers({ 4 }));
    scene.set(out, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    return out;
}

/** An octahedron of radius one about the origin, with or without N out from its centre. **/
scene::Handle octahedron(scene::Scene & scene, bool normals) {
    const std::vector<glm::vec3> vertices { { 1.0F, 0.0F, 0.0F }, { -1.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 0.0F, -1.0F, 0.0F },
        { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.0F, -1.0F } };
    const scene::Handle out = scene.create("mesh", "octahedron");
    scene.set(out, "P", scene::Value::points(vertices));
    scene.set(out, "vertices", scene::Value::integers(std::vector<std::int32_t>(8, 3)));
    scene.set(out, "indices", scene::Value::integers({ 0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0, 4, 2, 0, 5, 1, 2, 5, 3, 1, 5, 0, 3, 5 }));
    if (normals) {
        scene.declare(out, primvar("N", scene::Type::Normal, scene::Interpolation::Vertex));
        scene.set(out, "N", scene::Value::normals(vertices));
    }
    return out;
}

/** Rays from far around the origin towards points near it, at a time. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the count, then the reach
std::vector<kernel::geometry::Ray> inwards(std::size_t count, float reach, std::uint32_t & seed, float time = 0.0F) {
    std::vector<kernel::geometry::Ray> out;
    for (std::size_t i = 0; i < count; ++i) {
        const glm::vec3 from = glm::normalize(glm::vec3 { next(seed), next(seed), next(seed) } - 0.5F) * 10.0F;
        const glm::vec3 to = (glm::vec3 { next(seed), next(seed), next(seed) } - 0.5F) * reach;
        out.push_back(towards(from, to, time));
    }
    return out;
}

// a shading point lies where the ray met the surface, with the normal and face the placed scene
// gives the same hit. The scene holds meshes that bend, quadrics and points, through moving and
// nested instances, and is met at several times
BOOST_AUTO_TEST_CASE(moya_surfaces_a_shading_point_agrees_with_the_placed_scene_test) {
    scene::Scene scene(scene::kinds());
    shutter(scene);
    std::uint32_t seed = 7;
    const std::vector<glm::vec3> start = scattered(60, 4.0F, 0.6F, seed);
    std::vector<glm::vec3> finish = start;
    for (glm::vec3 & point : finish) {
        point += glm::vec3 { 0.3F, 0.0F, 0.2F };
    }
    const scene::Handle bending = mesh(scene, "bending", { 0.0F, 1.0F }, { start, finish });
    const scene::Handle ball = scene.create("sphere", "ball");
    scene.set(ball, "radius", scene::Value::number(0.8F));
    const scene::Handle ring = scene.create("torus", "ring");
    scene.set(ring, "majorRadius", scene::Value::number(1.0F));
    scene.set(ring, "minorRadius", scene::Value::number(0.3F));
    const scene::Handle cloud = scene.create("points", "cloud");
    scene.set(cloud, "P", scene::Value::points(scattered(10, 3.0F, 0.0F, seed)));
    scene.set(cloud, "constantWidth", scene::Value::floats({ 0.5F }));
    const scene::Handle group = scene.create("group", "group");
    instanced(scene, "ball in group", ball, group, moved(1.0F, 0.0F, 0.0F));
    instanced(scene, "ring in group", ring, group, {}, { glm::rotate(glm::mat4(1.0F), 0.4F, glm::vec3 { 1.0F, 0.0F, 0.0F }) });
    instanced(scene, "bending", bending, {}, moved(-2.0F, -2.0F, -2.0F));
    instanced(scene, "cloud", cloud, {}, moved(-1.5F, -1.5F, 1.0F));
    instanced(scene, "group", group, {}, { 0.0F, 1.0F }, { moved(0.0F, 1.0F, 0.0F), glm::rotate(moved(0.5F, 1.5F, 0.0F), 0.8F, glm::vec3 { 0.0F, 0.0F, 1.0F }) });
    instanced(scene, "group again", group, {}, glm::scale(moved(0.0F, -2.5F, 0.0F), glm::vec3 { 1.0F, 2.0F, 0.5F }));
    scene.commit();
    scene.apply();

    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(prototypes.reports.empty());
    CpuDevice device;
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    std::size_t met = 0;
    for (const float time : { 0.0F, 0.3F, 0.75F, 1.0F }) {
        const std::vector<kernel::geometry::Ray> rays = inwards(1500, 6.0F, seed, time);
        const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
        const geometry::World world(device, geometry::flatten(prototypes, time));
        const kernel::geometry::Placed placed = world.view();
        for (std::size_t i = 0; i < rays.size(); ++i) {
            const kernel::geometry::Hit & hit = traced.nearest[i];
            const kernel::surface::ShadingPoint point = held.at(hit, rays[i]);
            BOOST_TEST_CONTEXT("ray " << i << " at " << time) {
                BOOST_TEST(point.found() == hit.found());
                if (!hit.found()) {
                    continue;
                }
                ++met;
                const glm::vec3 along = rays[i].at(hit.distance);
                BOOST_TEST(glm::distance(point.position, along) <= 1.0e-3F * std::max(1.0F, hit.distance));
                BOOST_TEST(glm::dot(point.geometric, placed.normal(hit, rays[i])) >= 0.999F);
                BOOST_TEST(point.face == placed.face(hit));
                BOOST_TEST(point.front == (glm::dot(rays[i].direction, point.geometric) < 0.0F));
                BOOST_TEST(glm::dot(point.shading, point.geometric) >= 0.0F);
            }
        }
    }
    BOOST_TEST(met > 1000U);
}

// a sphere's shading normal at every hit is the direction from its centre, and the frame around
// it is of three directions at right angles
BOOST_AUTO_TEST_CASE(moya_surfaces_a_spheres_shading_normal_is_its_radius_direction_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle ball = scene.create("sphere", "ball");
    scene.set(ball, "radius", scene::Value::number(2.0F));
    const glm::vec3 centre { 3.0F, -1.0F, 2.0F };
    instanced(scene, "ball", ball, {}, moved(centre.x, centre.y, centre.z));
    scene.commit();
    scene.apply();
    std::uint32_t seed = 3;
    std::vector<kernel::geometry::Ray> rays = inwards(200, 2.0F, seed);
    for (kernel::geometry::Ray & ray : rays) {
        ray.origin += centre;
    }
    const Shaded shaded = shade(scene, rays);
    std::size_t met = 0;
    for (const kernel::surface::ShadingPoint & point : shaded.points) {
        if (!point.found()) {
            continue;
        }
        ++met;
        const glm::vec3 outward = point.position - centre;
        BOOST_TEST(glm::length(outward) == 2.0F, boost::test_tools::tolerance(1.0e-4F));
        BOOST_TEST(glm::dot(point.shading, glm::normalize(outward)) >= 0.9999F);
        BOOST_TEST(std::fabs(glm::dot(point.frame.tangent, point.frame.bitangent)) <= 1.0e-5F);
        BOOST_TEST(std::fabs(glm::dot(point.frame.tangent, point.frame.normal)) <= 1.0e-5F);
        BOOST_TEST(glm::length(point.frame.tangent) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(glm::dot(glm::cross(point.frame.tangent, point.frame.bitangent), point.frame.normal) >= 0.9999F);
        BOOST_TEST(glm::distance(point.leave, point.position) == 0.0F);
    }
    BOOST_TEST(met > 100U);
}

// a mesh with N at each vertex shades with the normal interpolated across the triangle it met, and
// one without shades with its triangle's own normal
BOOST_AUTO_TEST_CASE(moya_surfaces_a_mesh_shades_with_its_interpolated_normal_test) {
    const glm::vec3 normals[3] { glm::normalize(glm::vec3 { -0.5F, 0.0F, 1.0F }), glm::normalize(glm::vec3 { 0.5F, 0.2F, 1.0F }),
        glm::normalize(glm::vec3 { 0.0F, 0.6F, 1.0F }) };
    const std::vector<glm::vec3> corners { { 0.0F, 0.0F, 0.0F }, { 2.0F, 0.0F, 0.0F }, { 0.0F, 2.0F, 0.0F } };
    const glm::vec3 at { 0.4F, 0.6F, 0.0F };
    const kernel::geometry::Ray ray = towards(at + glm::vec3 { 0.0F, 0.0F, 5.0F }, at);

    for (const bool smooth : { true, false }) {
        scene::Scene scene(scene::kinds());
        const scene::Handle triangle = mesh(scene, "triangle", corners);
        if (smooth) {
            scene.declare(triangle, primvar("N", scene::Type::Normal, scene::Interpolation::Vertex));
            scene.set(triangle, "N", scene::Value::normals({ normals[0], normals[1], normals[2] }));
        }
        instanced(scene, "triangle", triangle, {}, glm::mat4(1.0F));
        scene.commit();
        scene.apply();
        const kernel::surface::ShadingPoint point = shade(scene, { ray }).points.front();
        BOOST_TEST_CONTEXT((smooth ? "with N" : "without N")) {
            BOOST_TEST_REQUIRE(point.found());
            BOOST_TEST(glm::dot(point.geometric, glm::vec3 { 0.0F, 0.0F, 1.0F }) >= 0.9999F);
            const glm::vec3 weights { 1.0F - 0.2F - 0.3F, 0.2F, 0.3F };
            const glm::vec3 expected = smooth ? glm::normalize((normals[0] * weights.x) + (normals[1] * weights.y) + (normals[2] * weights.z)) :
                                                glm::vec3 { 0.0F, 0.0F, 1.0F };
            BOOST_TEST(glm::dot(point.shading, expected) >= 0.9999F);
            BOOST_TEST(point.weights.y == 0.2F, boost::test_tools::tolerance(1.0e-4F));
            BOOST_TEST(point.weights.z == 0.3F, boost::test_tools::tolerance(1.0e-4F));
        }
    }
}

// a face-varying colour is read at each corner of a face, and a uniform one is its face's
BOOST_AUTO_TEST_CASE(moya_surfaces_a_colour_is_read_by_its_interpolation_test) {
    const glm::vec3 colours[4] { { 1.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 0.0F, 0.0F, 1.0F }, { 1.0F, 1.0F, 0.0F } };
    const glm::vec3 near[4] { { -0.99F, -0.99F, 0.0F }, { 0.99F, -0.99F, 0.0F }, { 0.99F, 0.99F, 0.0F }, { -0.99F, 0.99F, 0.0F } };
    scene::Scene scene(scene::kinds());
    const scene::Handle face = square(scene, "square");
    scene.declare(face, primvar("Cs", scene::Type::Colour, scene::Interpolation::FaceVarying));
    scene.set(face, "Cs", scene::Value::colours({ colours[0], colours[1], colours[2], colours[3] }));
    instanced(scene, "square", face, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    for (int corner = 0; corner < 4; ++corner) {
        glm::vec3 read { 0.0F };
        BOOST_TEST_CONTEXT("corner " << corner) {
            BOOST_TEST_REQUIRE(readAt(scene, towards(near[corner] + glm::vec3 { 0.0F, 0.0F, 3.0F }, near[corner]), kernel::surface::kColour, read));
            BOOST_TEST(glm::distance(read, colours[corner]) <= 0.02F);
        }
    }

    scene::Scene faces(scene::kinds());
    const scene::Handle two = faces.create("mesh", "two");
    faces.set(two, "P", scene::Value::points({ { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 2.0F, 0.0F, 0.0F },
        { 2.0F, 1.0F, 0.0F } }));
    faces.set(two, "vertices", scene::Value::integers({ 4, 4 }));
    faces.set(two, "indices", scene::Value::integers({ 0, 1, 2, 3, 1, 4, 5, 2 }));
    faces.declare(two, primvar("Cs", scene::Type::Colour, scene::Interpolation::Uniform));
    faces.set(two, "Cs", scene::Value::colours({ colours[0], colours[2] }));
    instanced(faces, "two", two, {}, glm::mat4(1.0F));
    faces.commit();
    faces.apply();
    glm::vec3 read { 0.0F };
    BOOST_TEST_REQUIRE(readAt(faces, towards({ 1.5F, 0.4F, 3.0F }, { 1.5F, 0.4F, 0.0F }), kernel::surface::kColour, read));
    BOOST_TEST(glm::distance(read, colours[2]) <= 1.0e-6F);
}

// a colour named in another space is read in ACEScg, and one that names none in the working space
BOOST_AUTO_TEST_CASE(moya_surfaces_a_colour_is_converted_into_acescg_test) {
    const glm::vec3 given { 0.8F, 0.3F, 0.1F };
    const colour::Config config;
    for (const std::string & space : { std::string(), std::string("Linear Rec.709 (sRGB)") }) {
        scene::Scene scene(scene::kinds());
        const scene::Handle face = square(scene, "square");
        scene.declare(face, primvar("Cs", scene::Type::Colour, scene::Interpolation::Constant));
        scene.set(face, "Cs", scene::Value::colours({ given }, space));
        instanced(scene, "square", face, {}, glm::mat4(1.0F));
        scene.commit();
        scene.apply();
        glm::vec3 read { 0.0F };
        BOOST_TEST_CONTEXT("space " << space) {
            BOOST_TEST_REQUIRE(readAt(scene, towards({ 0.1F, 0.2F, 3.0F }, { 0.1F, 0.2F, 0.0F }), kernel::surface::kColour, read));
            BOOST_TEST(glm::distance(read, config.input(space).value().apply(given)) <= 1.0e-5F);
        }
    }
}

// a colour named in a space the configuration lacks is read in the working space, and the surfaces
// note why
BOOST_AUTO_TEST_CASE(moya_surfaces_a_space_the_configuration_lacks_is_read_in_the_working_space_test) {
    const glm::vec3 given { 0.8F, 0.3F, 0.1F };
    const colour::Config config;
    scene::Scene scene(scene::kinds());
    const scene::Handle face = square(scene, "square");
    scene.declare(face, primvar("Cs", scene::Type::Colour, scene::Interpolation::Constant));
    scene.set(face, "Cs", scene::Value::colours({ given }, "No Such Space"));
    instanced(scene, "square", face, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();

    const kernel::geometry::Ray ray = towards({ 0.1F, 0.2F, 3.0F }, { 0.1F, 0.2F, 0.0F });
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, { ray }, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, config);
    const kernel::surface::Surfaces held = surfaces.view();
    float value[3] {};
    BOOST_TEST_REQUIRE(held.read(held.at(traced.nearest.front(), ray), kernel::surface::kColour, value, 3U));
    BOOST_TEST(glm::distance(glm::vec3 { value[0], value[1], value[2] }, config.working().apply(given)) <= 1.0e-5F);
    BOOST_TEST_REQUIRE(surfaces.notes().size() == 1U);
    BOOST_TEST(surfaces.notes().front().find("No Such Space") != std::string::npos, surfaces.notes().front());
}

// a ray leaving a coarse sphere of smooth normals starts out on the curved surface its corners
// and their normals describe, which is Phong's. It is no nearer the centre than the triangle it
// met. An octahedron's Phong surface bulges furthest at the middle of each edge, to 0.75 along
// both of its axes, a length of 1.0607. A sphere without normals leaves from where it was met
BOOST_AUTO_TEST_CASE(moya_surfaces_a_coarse_sphere_leaves_from_its_curved_surface_test) {
    for (const bool normals : { true, false }) {
        scene::Scene scene(scene::kinds());
        instanced(scene, "octahedron", octahedron(scene, normals), {}, glm::mat4(1.0F));
        scene.commit();
        scene.apply();
        std::uint32_t seed = 11;
        const Shaded shaded = shade(scene, inwards(400, 0.5F, seed));
        std::size_t moved = 0;
        std::size_t met = 0;
        for (const kernel::surface::ShadingPoint & point : shaded.points) {
            if (!point.found()) {
                continue;
            }
            ++met;
            BOOST_TEST_CONTEXT((normals ? "with N" : "without N")) {
                BOOST_TEST(glm::length(point.leave) >= glm::length(point.position) - 1.0e-6F);
                BOOST_TEST(glm::length(point.leave) <= 1.0607F);
                moved += glm::length(point.leave) > glm::length(point.position) + 0.01F ? 1 : 0;
                if (!normals) {
                    BOOST_TEST(glm::distance(point.leave, point.position) == 0.0F);
                }
            }
        }
        BOOST_TEST(met > 300U);
        BOOST_TEST((normals ? moved > met / 2 : moved == 0U));
    }
}

// an undisplaced subdivision surface shades with its limit normals, which turn smoothly across the
// triangles it is cut into while their own normals turn in steps
BOOST_AUTO_TEST_CASE(moya_surfaces_a_subdivision_surface_shades_with_its_limit_normal_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle cube = scene.create("subdivision", "cube");
    scene.set(cube, "P", scene::Value::points({ { -1.0F, -1.0F, -1.0F }, { 1.0F, -1.0F, -1.0F }, { 1.0F, 1.0F, -1.0F }, { -1.0F, 1.0F, -1.0F },
        { -1.0F, -1.0F, 1.0F }, { 1.0F, -1.0F, 1.0F }, { 1.0F, 1.0F, 1.0F }, { -1.0F, 1.0F, 1.0F } }));
    scene.set(cube, "vertices", scene::Value::integers(std::vector<std::int32_t>(6, 4)));
    scene.set(cube, "indices",
        scene::Value::integers({ 0, 3, 2, 1, 4, 5, 6, 7, 0, 1, 5, 4, 2, 3, 7, 6, 1, 2, 6, 5, 3, 0, 4, 7 }));
    instanced(scene, "cube", cube, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    // a row of rays across the surface, each a little along from the one before
    std::vector<kernel::geometry::Ray> rays;
    for (int i = 0; i < 400; ++i) {
        const float x = -0.6F + (1.2F * static_cast<float>(i) / 400.0F);
        rays.push_back(towards({ x, 0.13F, 5.0F }, { x, 0.13F, 0.0F }));
    }
    const Shaded shaded = shade(scene, rays);
    float shadingStep = 0.0F;
    float geometricStep = 0.0F;
    for (std::size_t i = 1; i < shaded.points.size(); ++i) {
        BOOST_TEST_REQUIRE(shaded.points[i].found());
        shadingStep = std::max(shadingStep, 1.0F - glm::dot(shaded.points[i].shading, shaded.points[i - 1].shading));
        geometricStep = std::max(geometricStep, 1.0F - glm::dot(shaded.points[i].geometric, shaded.points[i - 1].geometric));
    }
    BOOST_TEST(geometricStep > 1.0e-4F);
    BOOST_TEST(shadingStep < geometricStep / 10.0F);
}

// a sphere's normal turns along its surface by one over its radius, in two directions at right
// angles across the plane it faces
BOOST_AUTO_TEST_CASE(moya_surfaces_a_spheres_normal_turns_by_one_over_its_radius_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle ball = scene.create("sphere", "ball");
    scene.set(ball, "radius", scene::Value::number(2.0F));
    instanced(scene, "ball", ball, {}, moved(3.0F, -1.0F, 2.0F));
    scene.commit();
    scene.apply();
    std::uint32_t seed = 5;
    std::vector<kernel::geometry::Ray> rays = inwards(200, 2.0F, seed);
    for (kernel::geometry::Ray & ray : rays) {
        ray.origin += glm::vec3 { 3.0F, -1.0F, 2.0F };
    }
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    std::size_t met = 0;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        const kernel::surface::ShadingPoint point = held.at(traced.nearest[i], rays[i]);
        kernel::surface::Derivatives derivatives;
        if (!held.derivatives(point, derivatives)) {
            continue;
        }
        ++met;
        BOOST_TEST(glm::length(derivatives.alongU) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(glm::length(derivatives.alongV) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
        BOOST_TEST(std::fabs(glm::dot(derivatives.alongU, derivatives.alongV)) <= 1.0e-5F);
        BOOST_TEST(std::fabs(glm::dot(derivatives.alongU, point.geometric)) <= 1.0e-5F);
        BOOST_TEST(std::fabs(glm::dot(derivatives.alongV, point.geometric)) <= 1.0e-5F);
        BOOST_TEST(glm::distance(derivatives.normalU, derivatives.alongU * 0.5F) <= 1.0e-4F);
        BOOST_TEST(glm::distance(derivatives.normalV, derivatives.alongV * 0.5F) <= 1.0e-4F);
    }
    BOOST_TEST(met > 100U);
}

/**
 * How far a shading point's derivatives miss the turn of its normal between its two neighbours,
 * at most, as a share of how far apart the neighbours lie. Each ray has a neighbour a small step
 * to either side, and counts only where all three met the same primitive of a scene. A difference
 * taken across the point leaves no error of the surface's bending to first order. A point is left
 * out where the surface curves more tightly than a ball of radius kTightest, since the step is not
 * small there. The points counted are added to met.
 **/
float derivativeError(const scene::Scene & scene, std::size_t & met) {
    constexpr float kStep = 3.0e-3F;
    constexpr float kTightest = 0.25F;
    std::uint32_t seed = 17;
    std::vector<kernel::geometry::Ray> rays = inwards(600, 1.0F, seed);
    // each starts near the shape, since a quadric met from far away is found less precisely
    for (kernel::geometry::Ray & ray : rays) {
        ray.origin += ray.direction * (-glm::dot(ray.origin, ray.direction) - 3.0F);
    }
    const std::size_t count = rays.size();
    for (std::size_t i = 0; i < count; ++i) {
        // a step across the ray, so each neighbour meets the surface a step away
        const glm::vec3 aside = glm::normalize(glm::cross(rays[i].direction, glm::normalize(glm::vec3 { next(seed), next(seed), next(seed) } - 0.5F)));
        for (const float side : { 1.0F, -1.0F }) {
            kernel::geometry::Ray neighbour = rays[i];
            neighbour.origin += aside * (side * kStep);
            rays.push_back(neighbour);
        }
    }
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    float most = 0.0F;
    for (std::size_t i = 0; i < count; ++i) {
        const kernel::surface::ShadingPoint point = held.at(traced.nearest[i], rays[i]);
        const kernel::surface::ShadingPoint ahead = held.at(traced.nearest[count + (2 * i)], rays[count + (2 * i)]);
        const kernel::surface::ShadingPoint behind = held.at(traced.nearest[count + (2 * i) + 1], rays[count + (2 * i) + 1]);
        kernel::surface::Derivatives derivatives;
        if (!held.derivatives(point, derivatives)) {
            continue;
        }
        BOOST_TEST(std::fabs(glm::dot(derivatives.normalU, point.shading)) <= 1.0e-4F);
        BOOST_TEST(std::fabs(glm::dot(derivatives.normalV, point.shading)) <= 1.0e-4F);
        const bool same = ahead.found() && behind.found() && ahead.primitive == point.primitive && behind.primitive == point.primitive &&
            ahead.instance == point.instance && behind.instance == point.instance;
        const glm::vec3 step = ahead.position - behind.position;
        // a ray that grazes the surface meets it far along, where the step is no longer small
        const float bending = glm::length(glm::vec2 { glm::length(derivatives.normalU), glm::length(derivatives.normalV) });
        if (!same || glm::length(step) > 8.0F * kStep || bending > 1.0F / kTightest) {
            continue;
        }
        ++met;
        const glm::vec3 said = (derivatives.normalU * glm::dot(step, derivatives.alongU)) + (derivatives.normalV * glm::dot(step, derivatives.alongV));
        most = std::max(most, glm::distance(ahead.shading - behind.shading, said) / glm::length(step));
    }
    return most;
}

// how a shading point's normal turns along its surface agrees with the normals of hits a small
// step away. The shapes are every quadric, a round point and a coarse sphere of smooth normals,
// each placed turned and stretched. A curve has no derivatives
BOOST_AUTO_TEST_CASE(moya_surfaces_derivatives_agree_with_a_finite_difference_test) {
    const glm::mat4 placing = glm::scale(glm::rotate(glm::mat4(1.0F), 0.7F, glm::normalize(glm::vec3 { 1.0F, 2.0F, 0.5F })), glm::vec3 { 1.0F, 1.5F, 0.7F });
    for (const std::string kind : { "sphere", "cone", "cylinder", "hyperboloid", "paraboloid", "disk", "torus", "points", "octahedron" }) {
        scene::Scene scene(scene::kinds());
        scene::Handle shape;
        if (kind == "octahedron") {
            shape = octahedron(scene, true);
        } else if (kind == "points") {
            shape = scene.create("points", "cloud");
            scene.set(shape, "P", scene::Value::points({ { 0.0F, 0.0F, 0.0F } }));
            scene.set(shape, "constantWidth", scene::Value::floats({ 1.6F }));
        } else {
            shape = scene.create(kind, kind);
        }
        if (kind == "hyperboloid") {
            scene.set(shape, "point1", scene::Value::point(glm::vec3 { 1.0F, 0.0F, -1.0F }));
            scene.set(shape, "point2", scene::Value::point(glm::vec3 { 0.0F, 1.0F, 1.0F }));
        }
        instanced(scene, kind, shape, {}, placing);
        scene.commit();
        scene.apply();
        std::size_t met = 0;
        BOOST_TEST_CONTEXT(kind) {
            BOOST_TEST(derivativeError(scene, met) <= 0.02F);
            BOOST_TEST(met > 50U);
        }
    }
}

// a subdivision surface's normal turns by nearly the same amount on either side of an edge
// between the triangles it is cut into
BOOST_AUTO_TEST_CASE(moya_surfaces_a_subdivision_surfaces_derivatives_vary_smoothly_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle cube = scene.create("subdivision", "cube");
    scene.set(cube, "P", scene::Value::points({ { -1.0F, -1.0F, -1.0F }, { 1.0F, -1.0F, -1.0F }, { 1.0F, 1.0F, -1.0F }, { -1.0F, 1.0F, -1.0F },
        { -1.0F, -1.0F, 1.0F }, { 1.0F, -1.0F, 1.0F }, { 1.0F, 1.0F, 1.0F }, { -1.0F, 1.0F, 1.0F } }));
    scene.set(cube, "vertices", scene::Value::integers(std::vector<std::int32_t>(6, 4)));
    scene.set(cube, "indices",
        scene::Value::integers({ 0, 3, 2, 1, 4, 5, 6, 7, 0, 1, 5, 4, 2, 3, 7, 6, 1, 2, 6, 5, 3, 0, 4, 7 }));
    instanced(scene, "cube", cube, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    std::vector<kernel::geometry::Ray> rays;
    for (int i = 0; i < 400; ++i) {
        const float x = -0.6F + (1.2F * static_cast<float>(i) / 400.0F);
        rays.push_back(towards({ x, 0.13F, 5.0F }, { x, 0.13F, 0.0F }));
    }
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    // how the normal turns along x at each ray
    std::vector<glm::vec3> turning;
    std::size_t edges = 0;
    float most = 0.0F;
    float largest = 0.0F;
    std::uint32_t last = kernel::geometry::kNoPrimitive;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        const kernel::surface::ShadingPoint point = held.at(traced.nearest[i], rays[i]);
        kernel::surface::Derivatives derivatives;
        BOOST_TEST_REQUIRE(held.derivatives(point, derivatives));
        const glm::vec3 x { 1.0F, 0.0F, 0.0F };
        turning.push_back((derivatives.normalU * glm::dot(x, derivatives.alongU)) + (derivatives.normalV * glm::dot(x, derivatives.alongV)));
        largest = std::max(largest, glm::length(turning.back()));
        if (i > 0 && point.primitive != last) {
            ++edges;
            most = std::max(most, glm::distance(turning[i], turning[i - 1]));
        }
        last = point.primitive;
    }
    BOOST_TEST(edges > 4U);
    BOOST_TEST(most < largest / 20.0F);
}

// a primvar a geometry cannot hold is reported and left out, and the rest are held
BOOST_AUTO_TEST_CASE(moya_surfaces_a_primvar_that_cannot_be_held_is_reported_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle ball = scene.create("sphere", "ball");
    scene.declare(ball, primvar("Cs", scene::Type::Colour, scene::Interpolation::Varying));
    scene.set(ball, "Cs", scene::Value::colours({ glm::vec3 { 1.0F }, glm::vec3 { 1.0F }, glm::vec3 { 1.0F }, glm::vec3 { 1.0F } }));
    const scene::Handle face = square(scene, "square");
    scene.declare(face, primvar("Cs", scene::Type::Colour, scene::Interpolation::Vertex));
    scene.set(face, "Cs", scene::Value::colours({ glm::vec3 { 1.0F } }));
    const scene::Handle other = square(scene, "other");
    scene.declare(other, primvar("N", scene::Type::Normal, scene::Interpolation::Constant));
    scene.set(other, "N", scene::Value::normals({ glm::vec3 { 0.0F, 0.0F, 1.0F } }));
    instanced(scene, "ball", ball, {}, glm::mat4(1.0F));
    instanced(scene, "square", face, {}, glm::mat4(1.0F));
    instanced(scene, "other", other, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(reported(prototypes, "primvar Cs of ball is left out, because a varying primvar on a quadric"));
    BOOST_TEST(reported(prototypes, "primvar Cs of square is left out, because a vertex primvar of 1 values where it needs 4"));
    BOOST_TEST(prototypes.primvars.size() == 1U);
}

// a geometry placed again from the cache keeps its primvars, where another made after it moves
// them along
BOOST_AUTO_TEST_CASE(moya_surfaces_a_cached_geometry_keeps_its_primvars_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle first = square(scene, "first");
    const scene::Handle second = square(scene, "second");
    for (const auto & [handle, value] : { std::pair { first, glm::vec3 { 0.2F, 0.4F, 0.6F } }, std::pair { second, glm::vec3 { 0.9F, 0.1F, 0.5F } } }) {
        scene.declare(handle, primvar("Cs", scene::Type::Colour, scene::Interpolation::Constant));
        scene.set(handle, "Cs", scene::Value::colours({ value }));
    }
    instanced(scene, "first", first, {}, glm::mat4(1.0F));
    instanced(scene, "second", second, {}, moved(5.0F, 0.0F, 0.0F));
    scene.commit();
    scene.apply();
    geometry::Cache cache;
    const geometry::Prototypes made = geometry::gather(scene, {}, cache);
    cache.forget(first.index);
    const geometry::Prototypes again = geometry::gather(scene, {}, cache);
    BOOST_TEST(cache.made().size() == 1U);
    for (const geometry::Prototypes * prototypes : { &made, &again }) {
        for (const geometry::Geometry & held : prototypes->geometries) {
            BOOST_TEST_REQUIRE(held.primvarCount == 1U);
            const kernel::surface::Primvar & colour = prototypes->primvars[held.primvars];
            const glm::vec3 value { prototypes->primvarValues[colour.first], prototypes->primvarValues[colour.first + 1],
                prototypes->primvarValues[colour.first + 2] };
            BOOST_TEST(glm::distance(value, held.id == first.index ? glm::vec3 { 0.2F, 0.4F, 0.6F } : glm::vec3 { 0.9F, 0.1F, 0.5F }) == 0.0F);
        }
    }
}

// a hit's material read from its chain alone is its shading point's: that of the innermost
// instance that names one, through a group the outer instance names another for, or none
BOOST_AUTO_TEST_CASE(moya_surfaces_a_hits_material_is_its_shading_points_test) {
    scene::Scene scene(scene::kinds());
    const auto matte = [&scene](const std::string & name) {
        const scene::Handle node = scene.create("shader", name);
        scene.set(node, "shader", scene::Value::string("matte"));
        scene.set(node, "language", scene::Value::string("ri"));
        const scene::Handle out = scene.create("material", name);
        scene.set(out, "surface", scene::Value::handle(node));
        return out;
    };
    const scene::Handle red = matte("red");
    const scene::Handle blue = matte("blue");
    const scene::Handle tile = square(scene, "tile");
    const scene::Handle group = scene.create("group", "group");
    const scene::Handle named = instanced(scene, "named in group", tile, group, moved(0.0F, 0.0F, 0.0F));
    scene.set(named, "material", scene::Value::handle(red));
    instanced(scene, "plain in group", tile, group, moved(3.0F, 0.0F, 0.0F));
    const scene::Handle outer = instanced(scene, "group", group, {}, glm::mat4(1.0F));
    scene.set(outer, "material", scene::Value::handle(blue));
    instanced(scene, "bare", tile, {}, moved(6.0F, 0.0F, 0.0F));
    scene.commit();
    scene.apply();

    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    std::vector<kernel::geometry::Ray> rays;
    for (const float x : { 0.0F, 3.0F, 6.0F, 9.0F }) {
        rays.push_back(towards({ x, 0.0F, 3.0F }, { x, 0.0F, 0.0F }));
    }
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    std::vector<std::uint32_t> materials;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        BOOST_TEST_CONTEXT("ray " << i) {
            const std::uint32_t material = held.materialOf(traced.nearest[i]);
            BOOST_TEST(material == held.at(traced.nearest[i], rays[i]).material);
            materials.push_back(material);
        }
    }
    // the named tile takes red, the plain one the group's blue, and the bare one and a miss none
    BOOST_TEST(materials[0] != kernel::surface::kNoMaterial);
    BOOST_TEST(materials[1] != kernel::surface::kNoMaterial);
    BOOST_TEST(materials[0] != materials[1]);
    BOOST_TEST(materials[2] == kernel::surface::kNoMaterial);
    BOOST_TEST(materials[3] == kernel::surface::kNoMaterial);
}

// a hit that met nothing, or names an instance the surfaces do not hold, is no shading point
BOOST_AUTO_TEST_CASE(moya_surfaces_a_hit_of_nothing_is_no_shading_point_test) {
    scene::Scene scene(scene::kinds());
    instanced(scene, "square", square(scene, "square"), {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice device;
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    const kernel::geometry::Ray ray = towards({ 0.0F, 0.0F, 3.0F }, glm::vec3 { 0.0F });
    BOOST_TEST(!held.at(kernel::geometry::Hit {}, ray).found());
    kernel::geometry::Hit stranger;
    stranger.distance = 3.0F;
    stranger.primitive = 0;
    stranger.depth = 1;
    stranger.instances[0] = 999;
    BOOST_TEST(!held.at(stranger, ray).found());
}

};  // namespace

};  // namespace v3d::moya::tracing
