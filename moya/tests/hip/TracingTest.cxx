/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/HipDevice.h>
#include <moya/libmoya/device/HipTraversal.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Hits.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "../Tracing.h"
#include "Filtered.h"
#include "Hip.h"

namespace v3d::moya::tracing::hip {
namespace {

namespace accel = v3d::moya::accel;
namespace device = v3d::moya::device;
namespace film = v3d::moya::film;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;
typedef v3d::moya::device::CpuDevice CpuDevice;

/** How a list of rays traced through the GPU's hierarchy compares with the other traversals. **/
struct Compared {
    /** The rays the GPU's hierarchy answers otherwise than the CPU's hierarchy. **/
    std::size_t cpu { 0 };

    /** The rays it answers otherwise than the GPU's brute-force traversal. **/
    std::size_t brute { 0 };

    /** The rays the CPU's hierarchy finds a hit on. **/
    std::size_t hits { 0 };
};

/** What tracing rays through the GPU's hierarchy with a filter gave. **/
struct Refused {
    std::vector<kernel::geometry::Hit> nearest;
    std::vector<std::uint32_t> any;
    std::vector<std::uint32_t> nearestAsked;
    std::vector<std::uint32_t> anyAsked;
};

/**
 * A scene the assembler gathers on the CPU, and HIP RT's traversal of it, built at each update
 * from the one before, as a render session builds it.
 **/
class Kept {
 public:
    /** What HIP RT built at an update, rather than kept. **/
    struct Built {
        std::uint32_t geometries { 0 };
        std::uint32_t scenes { 0 };

        bool operator==(const Built &) const = default;
    };

    Kept() : gpu_(opened(host_)), assembler_(host_, config_, {}) {
    }

    /** Brings the traversal up to the scene, keeping what it may of the one before. **/
    Built update(const scene::Scene & scene) {
        assembler_.update(scene);
        std::optional<view::Tracing> earlier = std::exchange(tracing_, std::nullopt);
        if (earlier) {
            const device::Earlier kept { .traversal = &earlier->traversal(), .rebuilt = assembler_.builtGeometries() };
            tracing_.emplace(*gpu_, assembler_.prototypes(), assembler_.assembly(), kept);
        } else {
            tracing_.emplace(*gpu_, assembler_.prototypes(), assembler_.assembly());
        }
        const auto & traversal = dynamic_cast<const device::HipTraversal &>(tracing_->traversal());
        return Built { .geometries = traversal.builtGeometries(), .scenes = traversal.builtScenes() };
    }

    /**
     * Traces rays through the kept traversal and through the CPU's hierarchy of the scene gathered
     * afresh, and counts the rays they answer otherwise.
     *
     * @param hits given the rays the CPU's hierarchy finds a hit on
     **/
    std::size_t apart(const scene::Scene & scene, const std::vector<kernel::geometry::Ray> & rays, std::size_t & hits) {
        const view::Traced want = view::trace(host_, geometry::gather(scene, {}), rays, view::Tracer::Hierarchy).value();
        const view::Traced got = view::trace(*gpu_, *tracing_, rays).value();
        std::size_t out = 0;
        hits = 0;
        for (std::size_t i = 0; i < rays.size(); ++i) {
            hits += want.nearest[i].found() ? 1U : 0U;
            if (!agrees(want.nearest[i], got.nearest[i]) || want.any[i] != got.any[i]) {
                ++out;
            }
        }
        return out;
    }

 private:
    CpuDevice host_ { 0 };
    boost::shared_ptr<device::HipDevice> gpu_;
    const v3d::moya::colour::Config config_;
    accel::Assembler assembler_;
    std::optional<view::Tracing> tracing_;
};

/**
 * Traces rays through the prototypes on the GPU, through HIP RT and by brute force, and on the
 * CPU through its hierarchy. A ray agrees when its nearest hits agree and its any hits are one.
 **/
Compared compared(const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays) {
    CpuDevice host(0);
    const auto gpu = opened(host);
    const view::Traced want = view::trace(host, prototypes, rays, view::Tracer::Hierarchy).value();
    const view::Traced brute = view::trace(*gpu, prototypes, rays, view::Tracer::BruteForce).value();
    const view::Traced got = view::trace(*gpu, prototypes, rays, view::Tracer::Hierarchy).value();
    Compared out;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        out.hits += want.nearest[i].found() ? 1U : 0U;
        if (!agrees(want.nearest[i], got.nearest[i]) || want.any[i] != got.any[i]) {
            ++out.cpu;
        }
        if (!agrees(brute.nearest[i], got.nearest[i]) || brute.any[i] != got.any[i]) {
            ++out.brute;
        }
    }
    return out;
}

/**
 * Rays from random points around a cube toward random points inside it, at times through the
 * shutter.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cube's low corner, then its high one
std::vector<kernel::geometry::Ray> randomRays(std::size_t count, float low, float high, std::uint32_t & seed) {
    const std::vector<float> times { 0.0F, 0.2F, 0.45F, 0.7F, 1.0F };
    std::vector<kernel::geometry::Ray> out;
    out.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        kernel::geometry::Ray ray;
        const float side = high - low;
        ray.origin = (glm::vec3 { next(seed), next(seed), next(seed) } * (3.0F * side)) + (low - side);
        ray.direction = ((glm::vec3 { next(seed), next(seed), next(seed) } * side) + low) - ray.origin;
        ray.time = times[i % times.size()];
        out.push_back(ray);
    }
    return out;
}

/** A ray down -z from z = 50 through a point, of a kind and at a time. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - x, then y
kernel::geometry::Ray down(float x, float y, std::uint32_t kind = kernel::geometry::kCameraRay, float time = 0.0F) {
    kernel::geometry::Ray ray;
    ray.origin = glm::vec3 { x, y, 50.0F };
    ray.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
    ray.kind = kind;
    ray.time = time;
    return ray;
}

/** A quadric whose dimension grows over the shutter, a part of a turn around. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scene's own names for each
scene::Handle movingQuadric(scene::Scene & scene, const std::string & kind, const std::string & dimension, float from, float to) {
    const scene::Handle out = scene.create(kind, kind);
    scene.set(out, dimension, { 0.0F, 1.0F }, { scene::Value::number(from), scene::Value::number(to) });
    scene.set(out, "thetamax", scene::Value::number(300.0F));
    return out;
}

// scattered triangles placed through groups within groups, turned, scaled and mirrored, are hit
// on the GPU's hierarchy as on the CPU's and as by brute force
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_triangles_through_nested_groups_test) {
    std::uint32_t seed = 7;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    const scene::Handle cloud = mesh(scene, "cloud", scattered(300, 10.0F, 0.6F, seed));
    const scene::Handle inner = scene.create("group", "inner");
    const scene::Handle outer = scene.create("group", "outer");
    instanced(scene, "in inner", cloud, inner, randomly(3.0F, seed));
    instanced(scene, "mirrored in inner", cloud, inner, glm::scale(randomly(3.0F, seed), glm::vec3 { -1.0F, 1.0F, 1.0F }));
    instanced(scene, "inner in outer", inner, outer, randomly(5.0F, seed));
    instanced(scene, "loose in outer", cloud, outer, randomly(5.0F, seed));
    for (int copy = 0; copy < 3; ++copy) {
        instanced(scene, "outer " + std::to_string(copy), outer, {}, randomly(20.0F, seed));
    }
    instanced(scene, "alone", cloud, {}, glm::mat4(1.0F));
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(prototypes.reports.empty());

    const Compared result = compared(prototypes, randomRays(4000, -5.0F, 35.0F, seed));
    BOOST_TEST(result.hits > 250U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

// moving quadrics and moving points, round and flat, still and on moving instances, are hit by
// moya's own tests inside HIP RT's boxes as on the CPU
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_points_and_quadrics_test) {
    std::uint32_t seed = 41;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    std::vector<scene::Handle> shapes { movingQuadric(scene, "sphere", "radius", 1.0F, 2.0F), movingQuadric(scene, "cone", "height", 1.0F, 3.0F),
        movingQuadric(scene, "cylinder", "zmax", 1.0F, 2.5F), movingQuadric(scene, "paraboloid", "rmax", 1.0F, 1.5F),
        movingQuadric(scene, "disk", "radius", 0.5F, 1.5F), movingQuadric(scene, "torus", "minorRadius", 0.2F, 0.5F) };
    const scene::Handle hyperboloid = scene.create("hyperboloid", "hyperboloid");
    scene.set(hyperboloid, "point2", scene::Value::point(glm::vec3 { 0.3F, 1.2F, 1.5F }));
    shapes.push_back(hyperboloid);
    for (const char * profile : { "round", "flat" }) {
        const scene::Handle points = scene.create("points", std::string("cloud ") + profile);
        std::vector<glm::vec3> start;
        std::vector<glm::vec3> finish;
        std::vector<float> widths;
        for (int point = 0; point < 60; ++point) {
            start.push_back(glm::vec3 { next(seed), next(seed), next(seed) } * 10.0F);
            finish.push_back(start.back() + ((glm::vec3 { next(seed), next(seed), next(seed) } - 0.5F) * 3.0F));
            widths.push_back(0.2F + next(seed));
        }
        scene.set(points, "P", { 0.0F, 1.0F }, { scene::Value::points(start), scene::Value::points(finish) });
        scene.set(points, "width", scene::Value::floats(widths));
        scene.set(points, "profile", scene::Value::string(profile));
        shapes.push_back(points);
    }
    std::uint32_t count = 0;
    for (const scene::Handle & shape : shapes) {
        for (int copy = 0; copy < 3; ++copy) {
            const glm::mat4 place = randomly(15.0F, seed);
            const std::string name = "copy " + std::to_string(count++);
            if (copy == 2) {
                instanced(scene, name, shape, {}, { 0.0F, 1.0F }, { place, glm::translate(place, glm::vec3 { 2.0F, 0.0F, 1.0F }) });
            } else {
                instanced(scene, name, shape, {}, {}, { place });
            }
        }
    }
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(prototypes.reports.empty());

    const Compared result = compared(prototypes, randomRays(3000, -5.0F, 25.0F, seed));
    BOOST_TEST(result.hits > 500U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

// curves, linear and cubic, round and flat, whose points and widths move at their own times, are
// hit by moya's own tests inside HIP RT's boxes as on the CPU
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_curves_test) {
    std::uint32_t seed = 23;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    std::uint32_t count = 0;
    for (const char * profile : { "round", "flat" }) {
        for (const bool cubic : { false, true }) {
            const std::int32_t each = cubic ? 4 : 2;
            std::vector<glm::vec3> start;
            std::vector<glm::vec3> finish;
            std::vector<float> widths;
            for (int curve = 0; curve < 12; ++curve) {
                const glm::vec3 base = glm::vec3 { next(seed), next(seed), next(seed) } * 10.0F;
                for (std::int32_t vertex = 0; vertex < each; ++vertex) {
                    const glm::vec3 at = base + (glm::vec3 { next(seed), next(seed), next(seed) } * 3.0F);
                    start.push_back(at);
                    finish.push_back(at + ((glm::vec3 { next(seed), next(seed), next(seed) } - 0.5F) * 1.5F));
                    widths.push_back(0.05F + (0.3F * next(seed)));
                }
            }
            const scene::Handle hair = scene.create("curves", "hair " + std::to_string(count));
            scene.set(hair, "P", { 0.0F, 1.0F }, { scene::Value::points(start), scene::Value::points(finish) });
            scene.set(hair, "vertices", scene::Value::integers(std::vector<std::int32_t>(12, each)));
            scene.set(hair, "type", scene::Value::string(cubic ? "cubic" : "linear"));
            scene.set(hair, "basis", scene::Value::string("bezier"));
            scene.set(hair, "profile", scene::Value::string(profile));
            std::vector<float> narrower = widths;
            for (float & width : narrower) {
                width *= 0.5F;
            }
            scene.set(hair, "width", { 0.0F, 0.6F }, { scene::Value::floats(widths), scene::Value::floats(narrower) });
            instanced(scene, "hair " + std::to_string(count), hair, {}, randomly(5.0F, seed));
            ++count;
        }
    }
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(prototypes.reports.empty());

    const Compared result = compared(prototypes, randomRays(12000, -3.0F, 18.0F, seed));
    BOOST_TEST(result.hits > 100U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

// a mesh that bends through a middle sample, and instances that turn, move and shear between keys
// at their own times, are hit as on the CPU through the shutter
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_finds_moving_geometry_and_instances_test) {
    std::uint32_t seed = 13;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    const std::vector<glm::vec3> flat = scattered(200, 10.0F, 0.8F, seed);
    std::vector<glm::vec3> raised = flat;
    for (glm::vec3 & point : raised) {
        point.z += 3.0F;
    }
    const scene::Handle bending = mesh(scene, "bending", { 0.0F, 0.5F, 1.0F }, { flat, raised, flat });
    const scene::Handle still = mesh(scene, "still", scattered(200, 10.0F, 0.8F, seed));
    instanced(scene, "bends", bending, {}, glm::mat4(1.0F));
    glm::mat4 sheared = randomly(5.0F, seed);
    sheared[1][0] += 0.4F;
    instanced(scene, "turns", still, {}, { 0.0F, 0.3F, 1.0F },
        { randomly(5.0F, seed), sheared, glm::rotate(randomly(5.0F, seed), glm::radians(170.0F), glm::vec3 { 0.0F, 0.0F, 1.0F }) });
    const scene::Handle group = scene.create("group", "carried");
    instanced(scene, "carried bend", bending, group, randomly(3.0F, seed));
    instanced(scene, "carrier", group, {}, { 0.2F, 0.9F }, { randomly(10.0F, seed), randomly(10.0F, seed) });
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    BOOST_TEST(prototypes.reports.empty());

    const Compared result = compared(prototypes, randomRays(8000, -10.0F, 25.0F, seed));
    BOOST_TEST(result.hits > 100U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

// a chain one deeper than a hit records is left out on the GPU as on the CPU, and the chain that
// fits is hit. An instance hidden from shadow rays is met by every other kind
BOOST_AUTO_TEST_CASE(moya_hip_the_hierarchy_keeps_depth_and_visibility_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle piece = mesh(scene, "piece", { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } });
    std::vector<scene::Handle> groups;
    groups.reserve(kernel::geometry::kInstanceDepth);
    for (std::uint32_t level = 0; level < kernel::geometry::kInstanceDepth; ++level) {
        groups.push_back(scene.create("group", "level " + std::to_string(level)));
    }
    instanced(scene, "held", piece, groups.back(), glm::mat4(1.0F));
    for (std::size_t level = 0; level + 1 < groups.size(); ++level) {
        instanced(scene, "into " + std::to_string(level + 1), groups[level + 1], groups[level], glm::mat4(1.0F));
    }
    instanced(scene, "top", groups.front(), {}, moved(5.0F, 0.0F, 0.0F));
    const scene::Handle shorter = instanced(scene, "short", groups.back(), {}, glm::mat4(1.0F));
    const scene::Handle unshadowed = instanced(scene, "unshadowed", piece, {}, moved(10.0F, 0.0F, 0.0F));
    scene.set(unshadowed, "shadow", scene::Value::integer(0));
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});

    CpuDevice host(0);
    const auto gpu = opened(host);
    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kShadowRay),
        down(10.25F, 0.25F, kernel::geometry::kIndirectRay) };
    const view::Traced traced = view::trace(*gpu, prototypes, rays, view::Tracer::Hierarchy).value();
    BOOST_TEST(traced.nearest[0].depth == 2U);
    BOOST_TEST(traced.nearest[0].instances[0] == shorter.index);
    BOOST_TEST(!traced.nearest[1].found());
    BOOST_TEST(!traced.any[1]);
    BOOST_TEST(!traced.nearest[2].found());
    BOOST_TEST(traced.nearest[3].found());
    BOOST_TEST(traced.nearest[3].instances[0] == unshadowed.index);
}

// a scene holds triangles in nested groups, a quadric and a moving instance. Its hit view at the
// middle of the shutter holds on the GPU what it holds on the CPU in every pixel
BOOST_AUTO_TEST_CASE(moya_hip_the_hit_view_is_the_cpus_test) {
    constexpr std::int32_t kWidth = 96;
    constexpr std::int32_t kHeight = 64;
    std::uint32_t seed = 29;
    scene::Scene scene(scene::kinds());
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "resolution", scene::Value::integers({ kWidth, kHeight }));
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(camera, "shutter", scene::Value::floats({ 0.0F, 1.0F }));
    scene.set(camera, "projection", scene::Value::string("perspective"));
    scene.set(camera, "transform", scene::Value::matrix(glm::mat4(1.0F)));
    const scene::Handle cloud = mesh(scene, "cloud", scattered(400, 6.0F, 1.5F, seed));
    const scene::Handle group = scene.create("group", "group");
    instanced(scene, "in group", cloud, group, randomly(1.0F, seed));
    instanced(scene, "group near", group, {}, moved(-6.0F, -4.0F, 8.0F));
    instanced(scene, "group far", group, {}, glm::scale(moved(3.0F, -4.0F, 12.0F), glm::vec3 { -1.0F, 1.0F, 1.0F }));
    instanced(scene, "sphere", movingQuadric(scene, "sphere", "radius", 1.0F, 2.0F), {}, moved(3.0F, 2.0F, 7.0F));
    instanced(scene, "moving", cloud, {}, { 0.0F, 1.0F }, { moved(-4.0F, 0.0F, 10.0F), glm::rotate(moved(-2.0F, 0.0F, 10.0F), 1.0F, glm::vec3 { 0.0F, 1.0F, 0.0F }) });
    scene.commit();
    scene.apply();

    CpuDevice host(0);
    const auto gpu = opened(host);
    const film::Snapshot want = view::hits(host, scene, {}, 0.5F).value();
    const film::Snapshot got = view::hits(*gpu, scene, {}, 0.5F).value();
    const std::uint32_t depth = want.offset(view::kDepth);
    const std::uint32_t normal = want.offset(view::kNormal);
    const std::uint32_t instance = want.offset(view::kInstance);
    const std::uint32_t face = want.offset(view::kFace);
    std::size_t covered = 0;
    std::size_t differing = 0;
    for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(kHeight); ++y) {
        for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(kWidth); ++x) {
            const bool same = want.at(x, y, instance) == got.at(x, y, instance) && want.at(x, y, face) == got.at(x, y, face);
            if (!same) {
                ++differing;
                continue;
            }
            if (want.at(x, y, instance) < 0.0F) {
                continue;
            }
            ++covered;
            const float near = want.at(x, y, depth);
            BOOST_TEST(std::fabs(got.at(x, y, depth) - near) <= 1.0e-3F * std::max(1.0F, near), "pixel " << x << ", " << y);
            for (std::uint32_t axis = 0; axis < 3; ++axis) {
                BOOST_TEST(std::fabs(got.at(x, y, normal + axis) - want.at(x, y, normal + axis)) < 1.0e-3F, "pixel " << x << ", " << y);
            }
        }
    }
    // the scene covers enough of the picture that agreeing says something
    BOOST_TEST(covered > static_cast<std::size_t>(kWidth * kHeight / 10));
    BOOST_TEST(differing == 0U);
}

/**
 * Six triangles stacked from z = 0 to z = 5, each over the corner from (0, 0) to (1, 1). The stack
 * is placed three times: cut out at the origin, and solid at x = 5. At x = 10 it is cut out as a
 * mesh of two samples alike, which HIP RT reaches through moya's own test.
 **/
geometry::Prototypes stacked() {
    geometry::Prototypes out;
    for (int level = 0; level < 6; ++level) {
        const auto z = static_cast<float>(level);
        out.points.insert(out.points.end(), { glm::vec3 { 0.0F, 0.0F, z }, glm::vec3 { 1.0F, 0.0F, z }, glm::vec3 { 0.0F, 1.0F, z } });
        out.faces.push_back(static_cast<std::uint32_t>(level));
    }
    const std::vector<glm::vec3> still = out.points;
    out.points.insert(out.points.end(), still.begin(), still.end());
    out.points.insert(out.points.end(), still.begin(), still.end());
    out.times = { 0.0F, 1.0F };
    out.geometries.push_back(geometry::Geometry { .first = 0, .count = 6, .points = { .first = 0, .count = 18 } });
    out.geometries.push_back(geometry::Geometry { .first = 0, .count = 6, .points = { .first = 18, .count = 18, .times = 0, .samples = 2 } });
    kernel::surface::Material cut;
    cut.boundary = 1;
    out.materials.push_back(cut);
    out.instances.push_back(geometry::Instance { .id = 10, .prototype = 0, .visibility = kernel::geometry::kEveryRay, .material = 0 });
    out.instances.push_back(geometry::Instance { .id = 11, .prototype = 0, .transform = moved(5.0F, 0.0F, 0.0F), .visibility = kernel::geometry::kEveryRay });
    out.instances.push_back(geometry::Instance { .id = 12, .prototype = 1, .transform = moved(10.0F, 0.0F, 0.0F), .visibility = kernel::geometry::kEveryRay, .material = 0 });
    out.world.instances = { 0, 1, 2 };
    out.close = 1.0F;
    return out;
}

/**
 * Traces rays through the prototypes on the GPU, with a filter that refuses hits on odd primitives,
 * or every hit.
 **/
Refused refused(const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays, bool all) {
    CpuDevice host(1);
    const auto gpu = opened(host);
    const device::HipTraversal traversal(*gpu, prototypes);
    const auto code = gpu->load(codeObjects(V3D_MOYA_HIP_FILTERED)).value();
    const std::vector<std::uint32_t> zeros(rays.size(), 0U);
    const auto input = device::uploaded(*gpu, rays);
    const auto nearest = gpu->allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const auto any = device::uploaded(*gpu, zeros);
    const auto nearestAsked = device::uploaded(*gpu, zeros);
    const auto anyAsked = device::uploaded(*gpu, zeros);
    const Filtered params { .traversal = *traversal.hierarchy(),
        .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .nearestAsked = device::view<std::uint32_t>(*nearestAsked),
        .anyAsked = device::view<std::uint32_t>(*anyAsked),
        .all = all ? 1U : 0U };
    gpu->launch(*code, "moya_filtered", glm::uvec2 { static_cast<std::uint32_t>(rays.size()), 1U }, params);
    Refused out { .nearest = std::vector<kernel::geometry::Hit>(rays.size()), .any = zeros, .nearestAsked = zeros, .anyAsked = zeros };
    gpu->download(*nearest, out.nearest.data(), rays.size() * sizeof(kernel::geometry::Hit));
    gpu->download(*any, out.any.data(), rays.size() * sizeof(std::uint32_t));
    gpu->download(*nearestAsked, out.nearestAsked.data(), rays.size() * sizeof(std::uint32_t));
    gpu->download(*anyAsked, out.anyAsked.data(), rays.size() * sizeof(std::uint32_t));
    return out;
}

// a ray down through a cut-out stack meets the nearest triangle the filter counts. A mesh HIP RT
// tests and a mesh moya's own test intersects agree, and the filter is never asked about the
// solid stack
BOOST_AUTO_TEST_CASE(moya_hip_a_cut_out_surface_asks_the_filter_test) {
    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kCameraRay, 0.5F) };
    const Refused out = refused(stacked(), rays, false);
    BOOST_TEST(out.nearest[0].primitive == 4U);
    BOOST_TEST(out.nearest[0].instances[0] == 10U);
    BOOST_TEST(out.nearest[0].distance == 46.0F);
    BOOST_TEST(out.nearestAsked[0] >= 2U);
    BOOST_TEST(out.nearest[1].primitive == 5U);
    BOOST_TEST(out.nearestAsked[1] == 0U);
    BOOST_TEST(out.anyAsked[1] == 0U);
    BOOST_TEST(out.nearest[2].primitive == 4U);
    BOOST_TEST(out.nearest[2].instances[0] == 12U);
    BOOST_TEST(out.nearest[2].distance == 46.0F);
    BOOST_TEST(out.nearestAsked[2] >= 2U);
    for (std::size_t i = 0; i < rays.size(); ++i) {
        BOOST_TEST(out.any[i] == 1U, "ray " << i);
    }
}

// where the filter refuses every hit, a cut-out stack is passed through, and each of its
// triangles is asked about once; the solid stack is still met
BOOST_AUTO_TEST_CASE(moya_hip_a_cut_out_surface_refused_everywhere_is_passed_through_test) {
    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kCameraRay, 0.5F) };
    const Refused out = refused(stacked(), rays, true);
    BOOST_TEST(!out.nearest[0].found());
    BOOST_TEST(out.any[0] == 0U);
    BOOST_TEST(out.nearestAsked[0] == 6U);
    BOOST_TEST(out.anyAsked[0] == 6U);
    BOOST_TEST(out.nearest[1].primitive == 5U);
    BOOST_TEST(out.any[1] == 1U);
    BOOST_TEST(!out.nearest[2].found());
    BOOST_TEST(out.any[2] == 0U);
    BOOST_TEST(out.nearestAsked[2] == 6U);
    BOOST_TEST(out.anyAsked[2] == 6U);
}

/** Commits and applies the edits made to a scene. **/
void applied(scene::Scene & scene) {
    scene.commit();
    scene.apply();
}

// each edit builds again the HIP RT geometry it changed, and the scenes that place what changed.
// It keeps the rest, and the kept traversal meets every ray as the CPU's hierarchy of the edited
// scene does
BOOST_AUTO_TEST_CASE(moya_hip_an_edit_rebuilds_only_what_it_touched_test) {
    std::uint32_t seed = 23;
    scene::Scene scene(scene::kinds());
    shutter(scene);
    const std::vector<glm::vec3> flat = scattered(200, 10.0F, 0.8F, seed);
    std::vector<glm::vec3> raised = flat;
    for (glm::vec3 & point : raised) {
        point.z += 2.0F;
    }
    const scene::Handle cloud = mesh(scene, "cloud", scattered(200, 10.0F, 0.8F, seed));
    const scene::Handle other = mesh(scene, "other", scattered(200, 10.0F, 0.8F, seed));
    const scene::Handle bending = mesh(scene, "bending", { 0.0F, 1.0F }, { flat, raised });
    const scene::Handle inner = scene.create("group", "inner");
    const scene::Handle held = instanced(scene, "cloud in inner", cloud, inner, randomly(3.0F, seed));
    instanced(scene, "bending in inner", bending, inner, randomly(3.0F, seed));
    instanced(scene, "inner once", inner, {}, randomly(10.0F, seed));
    instanced(scene, "inner twice", inner, {}, randomly(10.0F, seed));
    const scene::Handle alone = instanced(scene, "alone", other, {}, randomly(10.0F, seed));
    applied(scene);
    const std::vector<kernel::geometry::Ray> rays = randomRays(4000, -10.0F, 20.0F, seed);

    Kept kept;
    std::size_t hits = 0;
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 3, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
    BOOST_TEST(hits > 200U);

    // nothing changed, so everything is kept
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 0, .scenes = 0 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // an instance the world places moves: the world's scene alone
    scene.set(alone, "transform", scene::Value::matrix(randomly(10.0F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 0, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // an instance within the group moves: the group's scene, and the world's that places it
    scene.set(held, "transform", scene::Value::matrix(randomly(3.0F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 0, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // a mesh the world places changes: its triangles, and the world's scene
    scene.set(other, "P", scene::Value::points(scattered(200, 10.0F, 0.8F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 1, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // a moving mesh within the group changes: its boxes, and both scenes
    scene.set(bending, "P", { 0.0F, 1.0F }, { scene::Value::points(raised), scene::Value::points(flat) });
    applied(scene);
    BOOST_TEST((kept.update(scene) == Kept::Built { .geometries = 1, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
    BOOST_TEST(hits > 200U);
}

// a scene that places nothing is traced on the GPU, and every ray misses
BOOST_AUTO_TEST_CASE(moya_hip_a_scene_of_nothing_is_missed_test) {
    scene::Scene scene(scene::kinds());
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    CpuDevice host(0);
    const auto gpu = opened(host);
    const view::Traced traced = view::trace(*gpu, prototypes, { down(0.0F, 0.0F) }, view::Tracer::Hierarchy).value();
    BOOST_TEST(!traced.nearest[0].found());
    BOOST_TEST(!traced.any[0]);
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
