/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/tests/support/Figures.h>
#include <moya/tests/support/Tracing.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing::figures {
namespace {

namespace cpu = v3d::moya::device::cpu;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace view = v3d::moya::view;
typedef v3d::moya::device::CpuDevice CpuDevice;

geometry::Prototypes gathered(scene::Scene & scene) {
    scene.commit();
    scene.apply();
    return geometry::gather(scene, {});
}

/**
 * Checks that rays from both sides of placed panels meet the one in front at every place, through
 * each traversal. The parts are the first the scene placed, so an instance's id gives its panel.
 **/
void frontMet(const std::vector<Panel> & list, const glm::mat4 & transform, std::uint32_t seed) {
    scene::Scene scene(scene::kinds());
    const std::vector<scene::Handle> parts = placed(scene, "panel", list, 1, {}, transform);
    const geometry::Prototypes prototypes = gathered(scene);
    std::vector<kernel::geometry::Ray> rays;
    std::vector<glm::vec2> places;
    for (int i = 0; i < 1500; ++i) {
        const glm::vec2 place = glm::vec2 { next(seed), next(seed) } * 10.0F;
        const glm::vec3 at { transform * glm::vec4 { place, 0.0F, 1.0F } };
        // the panels lie across the ray at a slant, met from in front and from behind
        const glm::vec3 slant = glm::normalize(glm::vec3 { next(seed) - 0.5F, next(seed) - 0.5F, i % 2 == 0 ? 1.0F : -1.0F });
        const glm::vec3 direction { transform * glm::vec4 { slant, 0.0F } };
        kernel::geometry::Ray ray;
        ray.origin = at - (direction * 7.0F);
        ray.direction = direction;
        rays.push_back(ray);
        places.push_back(place);
    }
    eachTraversal([&](view::Tracer tracer, cpu::Isa isa) {
        CpuDevice device(0, isa);
        const view::Traced traced = view::trace(device, prototypes, rays, tracer).value();
        std::size_t wrong = 0;
        std::size_t hits = 0;
        for (std::size_t i = 0; i < rays.size(); ++i) {
            const std::size_t wanted = frontAt(list, places[i]);
            const kernel::geometry::Hit & hit = traced.nearest[i];
            const bool right = wanted == list.size() ? !hit.found() : hit.found() && hit.instances[0] == parts[wanted].index;
            wrong += right ? 0U : 1U;
            hits += hit.found() ? 1U : 0U;
            BOOST_TEST((traced.any[i] != 0U) == hit.found());
        }
        BOOST_TEST(hits > 500U);
        // a ray that grazes a panel's edge may round either way
        BOOST_TEST(wrong <= 2U, tracerName(tracer, isa) << " met the wrong part " << wrong << " times");
    });
}

// parts in one plane are met by their numbers, from both sides, far from the origin and turned, and
// in a figure of 200
BOOST_AUTO_TEST_CASE(moya_parts_a_ray_meets_the_part_in_front_from_either_side_test) {
    std::uint32_t seed = 77;
    frontMet(panels(12, 10.0F, seed), glm::mat4(1.0F), 5);
    frontMet(panels(12, 10.0F, seed), randomly(500.0F, seed), 6);
    frontMet(panels(200, 10.0F, seed), moved(3.0F, -900.0F, 40.0F), 7);
}

// each traversal at each instruction set meets what the brute-force traversal does, where figures
// cross each other and other surfaces, and are placed twice
BOOST_AUTO_TEST_CASE(moya_parts_the_hierarchy_meets_figures_as_the_oracle_does_test) {
    scene::Scene scene(scene::kinds());
    std::uint32_t seed = 41;
    mixed(scene, seed);
    const geometry::Prototypes prototypes = gathered(scene);
    std::vector<kernel::geometry::Ray> rays;
    for (int i = 0; i < 4000; ++i) {
        kernel::geometry::Ray ray;
        ray.origin = (glm::vec3 { next(seed), next(seed), next(seed) } * 160.0F) - 30.0F;
        ray.direction = (glm::vec3 { next(seed), next(seed), next(seed) } * 100.0F) - ray.origin;
        rays.push_back(ray);
    }
    CpuDevice host(0);
    const view::Traced wanted = view::trace(host, prototypes, rays, view::Tracer::BruteForce).value();
    for (const cpu::Isa isa : runnable()) {
        CpuDevice device(0, isa);
        const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
        std::size_t apart = 0;
        for (std::size_t i = 0; i < rays.size(); ++i) {
            apart += agrees(wanted.nearest[i], traced.nearest[i]) && wanted.any[i] == traced.any[i] ? 0U : 1U;
        }
        BOOST_TEST(apart <= 4U, tracerName(view::Tracer::Hierarchy, isa) << " disagrees " << apart << " times");
    }
}

// what lies in front of a part hides it, and what lies behind the figure does not show, whatever
// the numbers are
BOOST_AUTO_TEST_CASE(moya_parts_a_surface_in_front_of_a_figure_hides_it_test) {
    const Panel whole { .low = { 0.0F, 0.0F }, .high = { 10.0F, 10.0F }, .order = 0 };
    for (const float height : { 1.0F, -1.0F }) {
        scene::Scene scene(scene::kinds());
        const scene::Handle low = instanced(scene, "low", mesh(scene, "low", trianglesOf(whole)), {}, glm::mat4(1.0F));
        const scene::Handle high = instanced(scene, "high", mesh(scene, "high", trianglesOf(whole)), {}, glm::mat4(1.0F));
        part(scene, high, 4, 9);
        part(scene, low, 4, 1);
        const scene::Handle wall = instanced(scene, "wall", mesh(scene, "wall", trianglesOf(whole)), {}, moved(0.0F, 0.0F, height));
        const geometry::Prototypes prototypes = gathered(scene);
        kernel::geometry::Ray ray;
        ray.origin = { 4.0F, 5.0F, 8.0F };
        ray.direction = { 0.0F, 0.0F, -1.0F };
        eachTraversal([&](view::Tracer tracer, cpu::Isa isa) {
            CpuDevice device(0, isa);
            const kernel::geometry::Hit hit = view::trace(device, prototypes, { ray }, tracer).value().nearest.front();
            BOOST_TEST_REQUIRE(hit.found());
            BOOST_TEST(hit.instances[0] == (height > 0.0F ? wall : high).index);
        });
    }
}

// a part that folds over itself shows its later triangle
BOOST_AUTO_TEST_CASE(moya_parts_a_fold_shows_its_later_triangle_test) {
    const std::vector<glm::vec3> triangle { { 0.0F, 0.0F, 0.0F }, { 4.0F, 0.0F, 0.0F }, { 0.0F, 4.0F, 0.0F } };
    std::vector<glm::vec3> folded;
    for (int i = 0; i < 9; ++i) {
        folded.insert(folded.end(), triangle.begin(), triangle.end());
    }
    scene::Scene scene(scene::kinds());
    part(scene, instanced(scene, "fold", mesh(scene, "fold", folded), {}, moved(100.0F, 0.0F, 0.0F)), 1, 0);
    const geometry::Prototypes prototypes = gathered(scene);
    std::vector<kernel::geometry::Ray> rays(2);
    rays[0].origin = { 101.0F, 1.0F, 5.0F };
    rays[0].direction = { 0.0F, 0.0F, -1.0F };
    rays[1].origin = { 101.0F, 1.0F, -5.0F };
    rays[1].direction = { 0.0F, 0.0F, 1.0F };
    eachTraversal([&](view::Tracer tracer, cpu::Isa isa) {
        CpuDevice device(0, isa);
        for (const kernel::geometry::Hit & hit : view::trace(device, prototypes, rays, tracer).value().nearest) {
            BOOST_TEST(hit.primitive == 8U);
        }
    });
}

// parts that move over the shutter are met by their numbers at each time
BOOST_AUTO_TEST_CASE(moya_parts_moving_parts_keep_their_order_test) {
    scene::Scene scene(scene::kinds());
    shutter(scene);
    const Panel whole { .low = { 0.0F, 0.0F }, .high = { 10.0F, 10.0F }, .order = 0 };
    std::vector<scene::Handle> parts;
    for (std::int32_t i = 0; i < 5; ++i) {
        const std::string name = "part " + std::to_string(i);
        parts.push_back(instanced(scene, name, mesh(scene, name, trianglesOf(whole)), {}, { 0.0F, 1.0F },
            { moved(static_cast<float>(i), 0.0F, 0.0F), moved(static_cast<float>(i) * 0.5F, 1.0F, 0.0F) }));
        part(scene, parts.back(), 1, i == 2 ? 50 : i);
    }
    const geometry::Prototypes prototypes = gathered(scene);
    std::vector<kernel::geometry::Ray> rays;
    for (int i = 0; i < 9; ++i) {
        kernel::geometry::Ray ray;
        ray.origin = { 6.0F, 5.0F, i % 2 == 0 ? 3.0F : -3.0F };
        ray.direction = { 0.0F, 0.0F, i % 2 == 0 ? -1.0F : 1.0F };
        ray.time = static_cast<float>(i) / 8.0F;
        rays.push_back(ray);
    }
    eachTraversal([&](view::Tracer tracer, cpu::Isa isa) {
        CpuDevice device(0, isa);
        for (const kernel::geometry::Hit & hit : view::trace(device, prototypes, rays, tracer).value().nearest) {
            BOOST_TEST_REQUIRE(hit.found());
            BOOST_TEST(hit.instances[0] == parts[2].index);
        }
    });
}

};  // namespace
};  // namespace v3d::moya::tracing::figures
