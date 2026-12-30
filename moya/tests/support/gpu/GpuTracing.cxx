/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuTracing.h"

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Earlier.h>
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
#include <moya/tests/support/Figures.h>
#include <moya/tests/support/Tracing.h>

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

namespace v3d::moya::tracing::cases {
namespace {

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

/**
 * Traces rays through the prototypes on the GPU, through its traversal and by brute force, and on
 * the CPU through its hierarchy. A ray agrees when its nearest hits agree and its any hits are one.
 **/
Compared compared(GpuDevice & gpu, const geometry::Prototypes & prototypes, const std::vector<kernel::geometry::Ray> & rays) {
    CpuDevice host(0);
    const view::Traced want = view::trace(host, prototypes, rays, view::Tracer::Hierarchy).value();
    const view::Traced brute = view::trace(gpu, prototypes, rays, view::Tracer::BruteForce).value();
    const view::Traced got = view::trace(gpu, prototypes, rays, view::Tracer::Hierarchy).value();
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

};  // namespace

Kept::Kept(GpuDevice & gpu, Counting counting) : gpu_(gpu), counting_(std::move(counting)), assembler_(host_, config_, {}) {
}

Built Kept::update(const scene::Scene & scene) {
    assembler_.update(scene);
    std::optional<view::Tracing> earlier = std::exchange(tracing_, std::nullopt);
    if (earlier) {
        const device::Earlier kept { .traversal = &earlier->traversal(), .rebuilt = assembler_.builtGeometries() };
        tracing_.emplace(gpu_, assembler_.prototypes(), assembler_.assembly(), kept);
    } else {
        tracing_.emplace(gpu_, assembler_.prototypes(), assembler_.assembly());
    }
    return counting_(tracing_->traversal());
}

std::size_t Kept::apart(const scene::Scene & scene, const std::vector<kernel::geometry::Ray> & rays, std::size_t & hits) {
    const view::Traced want = view::trace(host_, geometry::gather(scene, {}), rays, view::Tracer::Hierarchy).value();
    const view::Traced got = view::trace(gpu_, *tracing_, rays).value();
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
    out.instances.push_back(geometry::Instance { .id = 10, .prototype = 0, .visibility = kernel::geometry::kEveryRay, .materials = { 0U } });
    out.instances.push_back(geometry::Instance { .id = 11, .prototype = 0, .transform = moved(5.0F, 0.0F, 0.0F), .visibility = kernel::geometry::kEveryRay });
    out.instances.push_back(geometry::Instance { .id = 12, .prototype = 1, .transform = moved(10.0F, 0.0F, 0.0F), .visibility = kernel::geometry::kEveryRay, .materials = { 0U } });
    out.world.instances = { 0, 1, 2 };
    out.close = 1.0F;
    return out;
}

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

void applied(scene::Scene & scene) {
    scene.commit();
    scene.apply();
}

void theHierarchyFindsTrianglesThroughNestedGroups(GpuDevice & gpu) {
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

    const Compared result = compared(gpu, prototypes, randomRays(4000, -5.0F, 35.0F, seed));
    BOOST_TEST(result.hits > 250U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

void theHierarchyFindsPointsAndQuadrics(GpuDevice & gpu) {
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

    const Compared result = compared(gpu, prototypes, randomRays(3000, -5.0F, 25.0F, seed));
    BOOST_TEST(result.hits > 500U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

void theHierarchyFindsCurves(GpuDevice & gpu) {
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

    const Compared result = compared(gpu, prototypes, randomRays(12000, -3.0F, 18.0F, seed));
    BOOST_TEST(result.hits > 100U);
    BOOST_TEST(result.cpu == 0U);
    BOOST_TEST(result.brute == 0U);
}

void theHierarchyFindsMovingGeometryAndInstances(GpuDevice & gpu, std::size_t apart) {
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

    const Compared result = compared(gpu, prototypes, randomRays(8000, -10.0F, 25.0F, seed));
    BOOST_TEST(result.hits > 100U);
    BOOST_TEST(result.cpu <= apart);
    BOOST_TEST(result.brute <= apart);
}

void theHierarchyKeepsDepthAndVisibility(GpuDevice & gpu) {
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

    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kShadowRay),
        down(10.25F, 0.25F, kernel::geometry::kIndirectRay) };
    const view::Traced traced = view::trace(gpu, prototypes, rays, view::Tracer::Hierarchy).value();
    BOOST_TEST(traced.nearest[0].depth == 2U);
    BOOST_TEST(traced.nearest[0].instances[0] == shorter.index);
    BOOST_TEST(!traced.nearest[1].found());
    BOOST_TEST(!traced.any[1]);
    BOOST_TEST(!traced.nearest[2].found());
    BOOST_TEST(traced.nearest[3].found());
    BOOST_TEST(traced.nearest[3].instances[0] == unshadowed.index);
}

void theHitViewIsTheCpus(GpuDevice & gpu) {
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
    const film::Snapshot want = view::hits(host, scene, {}, 0.5F).value();
    const film::Snapshot got = view::hits(gpu, scene, {}, 0.5F).value();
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

void aCutOutSurfaceAsksTheFilter(const Refusing & refusing) {
    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kCameraRay, 0.5F) };
    const Refused out = refusing(stacked(), rays, false);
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

void aCutOutSurfaceRefusedEverywhereIsPassedThrough(const Refusing & refusing) {
    const std::vector<kernel::geometry::Ray> rays { down(0.25F, 0.25F), down(5.25F, 0.25F), down(10.25F, 0.25F, kernel::geometry::kCameraRay, 0.5F) };
    const Refused out = refusing(stacked(), rays, true);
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

void theHierarchyMeetsFiguresByTheirOrder(GpuDevice & gpu) {
    std::uint32_t seed = 41;
    {
        scene::Scene scene(scene::kinds());
        figures::mixed(scene, seed);
        applied(scene);
        const Compared result = compared(gpu, geometry::gather(scene, {}), randomRays(8000, -10.0F, 110.0F, seed));
        BOOST_TEST(result.hits > 1000U);
        // a ray that grazes a panel's edge may round either way
        BOOST_TEST(result.cpu <= 4U);
        BOOST_TEST(result.brute <= 4U);
    }
    scene::Scene scene(scene::kinds());
    figures::placed(scene, "panel", figures::panels(200, 10.0F, seed), 1, {}, moved(0.0F, 0.0F, 5.0F));
    applied(scene);
    const Compared result = compared(gpu, geometry::gather(scene, {}), randomRays(8000, 0.0F, 10.0F, seed));
    BOOST_TEST(result.hits > 1000U);
    BOOST_TEST(result.cpu <= 4U);
    BOOST_TEST(result.brute <= 4U);
}

void aFiguresPartsAskTheFilter(const Refusing & refusing) {
    // the solid stack at x = 5 is a part of a figure, and a second placing of it lies under it in
    // the figure's order
    geometry::Prototypes prototypes = stacked();
    geometry::Instance & over = prototypes.instances[prototypes.world.instances[1]];
    over.figure = 1;
    over.order = 2;
    geometry::Instance under = over;
    under.id = 30;
    under.order = 1;
    prototypes.world.instances.push_back(static_cast<std::uint32_t>(prototypes.instances.size()));
    prototypes.instances.push_back(under);
    const std::uint32_t wanted = prototypes.instances[prototypes.world.instances[1]].id;
    const std::vector<kernel::geometry::Ray> rays { down(5.25F, 0.25F), down(0.25F, 0.25F) };

    // the filter refuses the odd primitives, so the last even one is in front
    const Refused odd = refusing(prototypes, rays, false);
    BOOST_TEST(odd.nearest[0].instances[0] == wanted);
    BOOST_TEST(odd.nearest[0].primitive == 4U);
    BOOST_TEST(odd.nearestAsked[0] >= 1U);
    BOOST_TEST(odd.any[0] == 1U);
    BOOST_TEST(odd.anyAsked[0] == 0U);
    // the cut-out stack beside it is met as it is with no figure in the scene
    BOOST_TEST(odd.nearest[1].primitive == 4U);

    // with every hit refused a ray meets no part, and one that asks for any hit still ends on one
    const Refused all = refusing(prototypes, rays, true);
    BOOST_TEST(!all.nearest[0].found());
    BOOST_TEST(all.any[0] == 1U);
}

void anEditMakesAMeshAPart(GpuDevice & gpu, const Counting & counting) {
    std::uint32_t seed = 19;
    const std::vector<kernel::geometry::Ray> rays = randomRays(2000, 0.0F, 10.0F, seed);
    scene::Scene scene(scene::kinds());
    const std::vector<figures::Panel> list = figures::panels(8, 10.0F, seed);
    const std::vector<scene::Handle> parts = figures::placed(scene, "panel", list, 0, {}, moved(0.0F, 0.0F, 5.0F));
    // apart in depth, so that with no figure the nearest is in front whichever device rounds it
    for (std::size_t i = 0; i < parts.size(); ++i) {
        scene.set(parts[i], "transform", scene::Value::matrix(moved(0.0F, 0.0F, 3.0F + (static_cast<float>(i) * 0.5F))));
    }
    applied(scene);
    Kept kept(gpu, counting);
    std::size_t hits = 0;
    kept.update(scene);
    BOOST_TEST(kept.apart(scene, rays, hits) <= 2U);
    BOOST_TEST(hits > 200U);
    for (const std::int32_t figure : { 1, 0 }) {
        for (std::size_t i = 0; i < parts.size(); ++i) {
            figures::part(scene, parts[i], figure, list[i].order);
        }
        applied(scene);
        kept.update(scene);
        BOOST_TEST(kept.apart(scene, rays, hits) <= 2U, "figure " << figure);
    }
}

void anEditRebuildsOnlyWhatItTouched(GpuDevice & gpu, const Counting & counting) {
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

    Kept kept(gpu, counting);
    std::size_t hits = 0;
    BOOST_TEST((kept.update(scene) == Built { .geometries = 3, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
    BOOST_TEST(hits > 200U);

    // nothing changed, so everything is kept
    BOOST_TEST((kept.update(scene) == Built { .geometries = 0, .scenes = 0 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // an instance the world places moves: the world's scene alone
    scene.set(alone, "transform", scene::Value::matrix(randomly(10.0F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Built { .geometries = 0, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // an instance within the group moves: the group's scene, and the world's that places it
    scene.set(held, "transform", scene::Value::matrix(randomly(3.0F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Built { .geometries = 0, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // a mesh the world places changes: its triangles, and the world's scene
    scene.set(other, "P", scene::Value::points(scattered(200, 10.0F, 0.8F, seed)));
    applied(scene);
    BOOST_TEST((kept.update(scene) == Built { .geometries = 1, .scenes = 1 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);

    // a moving mesh within the group changes: its geometry, and both scenes
    scene.set(bending, "P", { 0.0F, 1.0F }, { scene::Value::points(raised), scene::Value::points(flat) });
    applied(scene);
    BOOST_TEST((kept.update(scene) == Built { .geometries = 1, .scenes = 2 }));
    BOOST_TEST(kept.apart(scene, rays, hits) == 0U);
    BOOST_TEST(hits > 200U);
}

void aSceneOfNothingIsMissed(GpuDevice & gpu) {
    scene::Scene scene(scene::kinds());
    scene.commit();
    scene.apply();
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    const view::Traced traced = view::trace(gpu, prototypes, { down(0.0F, 0.0F) }, view::Tracer::Hierarchy).value();
    BOOST_TEST(!traced.nearest[0].found());
    BOOST_TEST(!traced.any[0]);
}

};  // namespace v3d::moya::tracing::cases
