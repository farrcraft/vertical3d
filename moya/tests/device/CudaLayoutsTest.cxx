/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/Placing.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/CudaLayout.h>
#include <moya/libmoya/device/gpu/CudaLayouts.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Material.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace cuda = v3d::moya::device::cuda;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
using v3d::moya::device::gpu::CudaLayout;
using v3d::moya::device::gpu::CudaLayouts;

/** Adds sample times to the prototypes, and gives where they start. **/
std::uint32_t timesOf(geometry::Prototypes & prototypes, const std::vector<float> & times) {
    const auto out = static_cast<std::uint32_t>(prototypes.times.size());
    prototypes.times.insert(prototypes.times.end(), times.begin(), times.end());
    return out;
}

/** Adds a mesh of triangles, three points each, at each of its times, and gives its index. **/
std::uint32_t meshOf(geometry::Prototypes & prototypes, const std::vector<std::vector<glm::vec3>> & samples, const std::vector<float> & times = {}) {
    const auto first = static_cast<std::uint32_t>(prototypes.points.size());
    for (const std::vector<glm::vec3> & sample : samples) {
        prototypes.points.insert(prototypes.points.end(), sample.begin(), sample.end());
    }
    const auto count = static_cast<std::uint32_t>(samples.front().size());
    geometry::Geometry out { .id = static_cast<std::uint32_t>(prototypes.geometries.size()), .count = count / 3U };
    out.points = kernel::geometry::Sampled { .first = first, .count = count, .times = times.empty() ? 0U : timesOf(prototypes, times),
        .samples = static_cast<std::uint32_t>(samples.size()) };
    prototypes.geometries.push_back(out);
    return out.id;
}

/** Adds a sphere of a radius at each of its times, and gives its index. **/
std::uint32_t sphereOf(geometry::Prototypes & prototypes, const std::vector<float> & radii, const std::vector<float> & times) {
    const auto first = static_cast<std::uint32_t>(prototypes.quadrics.size());
    for (const float radius : radii) {
        prototypes.quadrics.push_back(kernel::geometry::primitive::Quadric { .radius = radius });
    }
    geometry::Geometry out { .form = kernel::geometry::primitive::Form::Quadric, .id = static_cast<std::uint32_t>(prototypes.geometries.size()), .count = 1 };
    out.quadric = kernel::geometry::Sampled { .first = first, .count = 1, .times = timesOf(prototypes, times), .samples = static_cast<std::uint32_t>(radii.size()) };
    prototypes.geometries.push_back(out);
    return out.id;
}

/** Adds an instance of a prototype to a group, or to the world, and gives its index. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the prototype, then the group
std::uint32_t placed(geometry::Prototypes & prototypes, geometry::Prototype kind, std::uint32_t prototype, std::uint32_t group = geometry::Group::kWorld,
    const std::vector<std::uint32_t> & materials = {}) {
    const auto out = static_cast<std::uint32_t>(prototypes.instances.size());
    prototypes.instances.push_back(
        geometry::Instance { .id = out, .kind = kind, .prototype = prototype, .visibility = kernel::geometry::kEveryRay, .materials = materials });
    (group == geometry::Group::kWorld ? prototypes.world : prototypes.groups[group]).instances.push_back(out);
    return out;
}

/** Adds a group, and gives its index. **/
std::uint32_t groupOf(geometry::Prototypes & prototypes) {
    const auto out = static_cast<std::uint32_t>(prototypes.groups.size());
    prototypes.groups.push_back(geometry::Group { .id = out });
    return out;
}

/** One triangle, raised to a height. **/
std::vector<glm::vec3> triangle(float z) {
    return { glm::vec3 { 0.0F, 0.0F, z }, glm::vec3 { 1.0F, 0.0F, z }, glm::vec3 { 0.0F, 1.0F, z } };
}

/** Two triangles, one above the other. **/
std::vector<glm::vec3> stacked(float z) {
    std::vector<glm::vec3> out = triangle(z);
    const std::vector<glm::vec3> above = triangle(z + 1.0F);
    out.insert(out.end(), above.begin(), above.end());
    return out;
}

/** Prototypes whose shutter opens at 0 and closes at 1. **/
geometry::Prototypes shuttered() {
    geometry::Prototypes out;
    out.close = 1.0F;
    return out;
}

/** The layout of prototypes built afresh, for tracing, with their points at their own address. **/
CudaLayout laidOut(const geometry::Prototypes & prototypes, cuda::Building building = cuda::Building::Tracing, const CudaLayout * earlier = nullptr,
    std::span<const std::uint32_t> rebuilt = {}) {
    return CudaLayouts::layout(prototypes, prototypes.points.data(), building, earlier, rebuilt);
}

/** The index among a layout's geometries of a geometry of the scene, by its index there. **/
std::uint32_t indexOf(const CudaLayout & layout, std::uint32_t geometry) {
    const auto found = std::find(layout.geometries.begin(), layout.geometries.end(), geometry);
    BOOST_REQUIRE(found != layout.geometries.end());
    return static_cast<std::uint32_t>(found - layout.geometries.begin());
}

/** The input of a geometry of the scene, by its index there. **/
const cuda::StructuresInput::Geometry & inputOf(const CudaLayout & layout, std::uint32_t geometry) {
    return layout.input.geometries[indexOf(layout, geometry)];
}

/** A rotation as an SRT key holds it. **/
glm::quat rotationOf(const cuda::StructuresInput::Srt & key) {
    return glm::quat { key.rotation[3], key.rotation[0], key.rotation[1], key.rotation[2] };
}

// samples evenly spaced over the shutter are its keys. Uneven samples lie on the coarsest grid that
// holds them, up to four keys a sample, and four keys a sample stand for those no such grid holds
BOOST_AUTO_TEST_CASE(moya_cuda_layout_keys_hold_every_sample_time_test) {
    const std::vector<float> ends { 0.0F, 1.0F };
    const std::vector<float> halves { 0.0F, 0.5F, 1.0F };
    const std::vector<float> tenths { 0.0F, 0.3F, 1.0F };
    const std::vector<float> uneven { 0.0F, 0.37F, 1.0F };
    const std::vector<float> wider { -1.0F, 2.0F };
    const std::vector<float> one { 0.5F };
    BOOST_TEST(CudaLayouts::keysOver(ends, 0.0F, 1.0F) == 2U);
    BOOST_TEST(CudaLayouts::keysOver(halves, 0.0F, 1.0F) == 3U);
    BOOST_TEST(CudaLayouts::keysOver(tenths, 0.0F, 1.0F) == 11U);
    BOOST_TEST(CudaLayouts::keysOver(uneven, 0.0F, 1.0F) == 12U);
    BOOST_TEST(CudaLayouts::keysOver(wider, 0.0F, 1.0F) == 2U);
    BOOST_TEST(CudaLayouts::keysOver(one, 0.0F, 1.0F) == 1U);
    BOOST_TEST(CudaLayouts::keysOver(halves, 0.5F, 0.5F) == 1U);
    BOOST_TEST(CudaLayouts::keyTime(0, 11, 0.0F, 1.0F) == 0.0F);
    BOOST_TEST(CudaLayouts::keyTime(10, 11, 0.0F, 1.0F) == 1.0F);
    BOOST_TEST(CudaLayouts::keyTime(3, 11, 0.0F, 1.0F) == 0.3F, boost::test_tools::tolerance(1.0e-6F));
}

// a still mesh is its points in place. A mesh that bends through a middle sample has a key at each
// sample, and its points at each key are where moya's own interpolation puts them
BOOST_AUTO_TEST_CASE(moya_cuda_layout_a_deforming_mesh_has_its_points_at_each_key_test) {
    geometry::Prototypes prototypes = shuttered();
    const std::uint32_t still = meshOf(prototypes, { stacked(0.0F) });
    const std::uint32_t bending = meshOf(prototypes, { triangle(0.0F), triangle(4.0F), triangle(2.0F) }, { 0.0F, 0.25F, 1.0F });
    placed(prototypes, geometry::Prototype::Geometry, still);
    placed(prototypes, geometry::Prototype::Geometry, bending);
    CudaLayout layout = laidOut(prototypes);

    const cuda::StructuresInput::Geometry & held = inputOf(layout, still);
    BOOST_TEST(!held.boxes);
    BOOST_TEST(held.keys == 1U);
    BOOST_TEST(held.triangles == 2U);
    BOOST_REQUIRE(held.points.size() == 1U);
    BOOST_TEST(held.points[0] == static_cast<const void *>(prototypes.points.data() + prototypes.geometries[still].points.first));

    const cuda::StructuresInput::Geometry & bends = inputOf(layout, bending);
    BOOST_TEST(bends.keys == 5U);
    BOOST_REQUIRE(layout.moving.size() == 15U);
    for (std::uint32_t key = 0; key < bends.keys; ++key) {
        const float time = CudaLayouts::keyTime(key, bends.keys, 0.0F, 1.0F);
        for (std::uint32_t point = 0; point < 3U; ++point) {
            const glm::vec3 want =
                kernel::geometry::sampleAt(prototypes.geometries[bending].points, prototypes.points.data(), prototypes.times.data(), point, time);
            BOOST_TEST(layout.moving[(key * 3U) + point].z == want.z, "key " << key);
        }
    }
    // the sample at 0.25 is the second key's
    BOOST_TEST(layout.moving[3].z == 4.0F);

    CudaLayouts::place(layout, layout.moving.data());
    const cuda::StructuresInput::Geometry & placedBends = inputOf(layout, bending);
    BOOST_REQUIRE(placedBends.points.size() == 5U);
    for (std::uint32_t key = 0; key < 5U; ++key) {
        BOOST_TEST(placedBends.points[key] == static_cast<const void *>(layout.moving.data() + (std::size_t { key } * 3U)));
    }
}

// a growing sphere is a box at each key, which bounds it from the key before to the key after
BOOST_AUTO_TEST_CASE(moya_cuda_layout_boxes_bound_their_primitive_between_neighbouring_keys_test) {
    geometry::Prototypes prototypes = shuttered();
    const std::uint32_t growing = sphereOf(prototypes, { 1.0F, 1.5F, 2.0F }, { 0.0F, 0.5F, 1.0F });
    const std::uint32_t still = sphereOf(prototypes, { 3.0F }, { 0.0F });
    placed(prototypes, geometry::Prototype::Geometry, growing);
    placed(prototypes, geometry::Prototype::Geometry, still);
    const CudaLayout layout = laidOut(prototypes);

    const cuda::StructuresInput::Geometry & grows = inputOf(layout, growing);
    BOOST_TEST(grows.boxes);
    BOOST_TEST(!grows.anyHit);
    BOOST_TEST(grows.keys == 3U);
    BOOST_TEST(grows.primitives == 1U);
    BOOST_TEST(grows.points.empty());
    BOOST_REQUIRE(grows.boxed.size() == 3U);
    const auto tolerance = boost::test_tools::tolerance(1.0e-4F);
    BOOST_TEST(grows.boxed[0].upper[0] == 1.5F, tolerance);
    BOOST_TEST(grows.boxed[0].lower[0] == -1.5F, tolerance);
    BOOST_TEST(grows.boxed[1].upper[0] == 2.0F, tolerance);
    BOOST_TEST(grows.boxed[2].upper[0] == 2.0F, tolerance);
    BOOST_TEST(grows.boxed[2].upper[1] == 2.0F, tolerance);

    const cuda::StructuresInput::Geometry & holds = inputOf(layout, still);
    BOOST_TEST(holds.keys == 1U);
    BOOST_REQUIRE(holds.boxed.size() == 1U);
    BOOST_TEST(holds.boxed[0].upper[1] == 3.0F, tolerance);
}

// a still instance holds its matrix by row. An instance that turns 170 degrees between two keys has
// keys enough that no two neighbours turn more than the limit, and all turn the same way round.
// It has a key at each of its samples, which is moya's own key there
BOOST_AUTO_TEST_CASE(moya_cuda_layout_a_turning_instance_keeps_neighbours_within_a_turn_test) {
    geometry::Prototypes prototypes = shuttered();
    const std::uint32_t mesh = meshOf(prototypes, { triangle(0.0F) });
    const std::uint32_t still = placed(prototypes, geometry::Prototype::Geometry, mesh);
    const glm::mat4 moved = glm::translate(glm::mat4(1.0F), glm::vec3 { 1.0F, 2.0F, 3.0F });
    prototypes.instances[still].transform = glm::rotate(moved, 0.5F, glm::vec3 { 0.0F, 1.0F, 0.0F });
    const std::uint32_t turning = placed(prototypes, geometry::Prototype::Geometry, mesh);
    const glm::vec3 up { 0.0F, 0.0F, 1.0F };
    for (const auto & [time, angle] : { std::pair { 0.0F, 0.0F }, std::pair { 0.3F, 10.0F }, std::pair { 1.0F, 180.0F } }) {
        prototypes.instances[turning].keys.push_back(kernel::geometry::Key { .time = time,
            .translation = glm::vec3 { time, 0.0F, 0.0F },
            .rotation = glm::angleAxis(glm::radians(angle), up),
            .scale = glm::mat3(1.0F) });
    }
    prototypes.instances[turning].transform = kernel::geometry::compose(prototypes.instances[turning].keys.front());
    const CudaLayout layout = laidOut(prototypes);

    BOOST_REQUIRE(layout.input.scenes.size() == 1U);
    const std::vector<cuda::StructuresInput::Instance> & instances = layout.input.scenes[0].instances;
    BOOST_REQUIRE(instances.size() == 2U);
    BOOST_TEST(instances[0].srts == 0U);
    const glm::mat4 & transform = prototypes.instances[still].transform;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            BOOST_TEST(instances[0].matrix[(row * 4) + column] == transform[column][row], "row " << row << ", column " << column);
        }
    }

    const cuda::StructuresInput::Instance & turns = instances[1];
    // the samples need eleven keys, and the turn of 170 degrees across seven needs twice as many
    BOOST_TEST(turns.srts == 21U);
    BOOST_REQUIRE(layout.input.srts.size() == turns.srt + turns.srts);
    for (std::uint32_t key = 1; key < turns.srts; ++key) {
        const glm::quat before = rotationOf(layout.input.srts[turns.srt + key - 1U]);
        const glm::quat after = rotationOf(layout.input.srts[turns.srt + key]);
        BOOST_TEST(glm::dot(before, after) >= 0.0F, "key " << key);
        const float turn = glm::degrees(2.0F * std::acos(std::min(1.0F, glm::dot(before, after))));
        BOOST_TEST(turn <= CudaLayouts::kTurn + 1.0e-3F, "key " << key);
    }
    const auto tolerance = boost::test_tools::tolerance(1.0e-5F);
    for (std::uint32_t key = 0; key < turns.srts; ++key) {
        const float time = CudaLayouts::keyTime(key, turns.srts, 0.0F, 1.0F);
        const kernel::geometry::Key want = kernel::geometry::keyAt(prototypes.instances[turning].keys.data(), 3U, time);
        const cuda::StructuresInput::Srt & got = layout.input.srts[turns.srt + key];
        BOOST_TEST(got.translation[0] == want.translation.x, tolerance);
        BOOST_TEST(std::fabs(glm::dot(rotationOf(got), want.rotation)) == 1.0F, tolerance);
        BOOST_TEST(got.scale[2] == 1.0F);
    }
    // the sample at 0.3 is the seventh key's, which turns 10 degrees
    BOOST_TEST(std::fabs(glm::dot(rotationOf(layout.input.srts[turns.srt + 6U]), glm::angleAxis(glm::radians(10.0F), up))) == 1.0F, tolerance);
}

// a mesh a cut-out chain reaches runs the any-hit program, and one only solid chains reach does
// not. An instance that names a solid material turns it off, and each instance's cut is read from
// the placings by its ID
BOOST_AUTO_TEST_CASE(moya_cuda_layout_cut_out_chains_run_any_hit_test) {
    geometry::Prototypes prototypes = shuttered();
    kernel::surface::Material cut;
    cut.boundary = 1;
    prototypes.materials.push_back(cut);
    prototypes.materials.push_back(kernel::surface::Material {});
    const std::uint32_t cutMesh = meshOf(prototypes, { triangle(0.0F) });
    const std::uint32_t solidMesh = meshOf(prototypes, { triangle(1.0F) });
    const std::uint32_t inner = groupOf(prototypes);
    const std::uint32_t inherits = placed(prototypes, geometry::Prototype::Geometry, cutMesh, inner);
    const std::uint32_t carrier = placed(prototypes, geometry::Prototype::Group, inner, geometry::Group::kWorld, { 0U });
    const std::uint32_t solid = placed(prototypes, geometry::Prototype::Geometry, solidMesh, geometry::Group::kWorld, { 1U });
    const std::uint32_t plain = placed(prototypes, geometry::Prototype::Geometry, solidMesh);
    const CudaLayout layout = laidOut(prototypes);

    BOOST_TEST(inputOf(layout, cutMesh).anyHit);
    BOOST_TEST(!inputOf(layout, solidMesh).anyHit);
    BOOST_REQUIRE(layout.placings.size() == prototypes.instances.size());
    BOOST_TEST((layout.placings[carrier].cut == cuda::Cut::Out));
    BOOST_TEST((layout.placings[inherits].cut == cuda::Cut::Inherited));
    BOOST_TEST(layout.placings[inherits].geometry == cutMesh);
    BOOST_TEST((layout.placings[solid].cut == cuda::Cut::Solid));
    BOOST_TEST((layout.placings[plain].cut == cuda::Cut::Inherited));

    BOOST_REQUIRE(layout.input.scenes.size() == 2U);
    const cuda::StructuresInput::Scene & world = layout.input.scenes.back();
    BOOST_REQUIRE(world.instances.size() == 3U);
    BOOST_TEST(world.instances[0].scene);
    BOOST_TEST(world.instances[0].id == carrier);
    BOOST_TEST(!world.instances[0].solid);
    BOOST_TEST(world.instances[1].solid);
    BOOST_TEST(!world.instances[2].solid);
    BOOST_TEST(world.instances[2].mask == kernel::geometry::kEveryRay);
}

// a mesh that places a part of a figure runs the any-hit program, and no instance that places it
// turns that off, whatever solid material it names. The placings carry the figure and the number
BOOST_AUTO_TEST_CASE(moya_cuda_layout_a_figures_parts_run_any_hit_test) {
    geometry::Prototypes prototypes = shuttered();
    prototypes.materials.push_back(kernel::surface::Material {});
    const std::uint32_t drawn = meshOf(prototypes, { triangle(0.0F) });
    const std::uint32_t plain = meshOf(prototypes, { triangle(1.0F) });
    const std::uint32_t inner = groupOf(prototypes);
    const std::uint32_t inside = placed(prototypes, geometry::Prototype::Geometry, drawn, inner, { 0U });
    const std::uint32_t carrier = placed(prototypes, geometry::Prototype::Group, inner);
    const std::uint32_t alone = placed(prototypes, geometry::Prototype::Geometry, drawn, geometry::Group::kWorld, { 0U });
    placed(prototypes, geometry::Prototype::Geometry, plain, geometry::Group::kWorld, { 0U });
    prototypes.instances[carrier].figure = 3;
    prototypes.instances[carrier].order = -2;
    const CudaLayout layout = laidOut(prototypes);

    BOOST_TEST(inputOf(layout, drawn).anyHit);
    BOOST_TEST(!inputOf(layout, plain).anyHit);
    BOOST_TEST(layout.placings[carrier].figure == 3);
    BOOST_TEST(layout.placings[carrier].order == -2);
    BOOST_TEST(layout.placings[inside].figure == 0);
    BOOST_TEST(layout.placings[alone].figure == 0);
    BOOST_REQUIRE(layout.input.scenes.size() == 2U);
    BOOST_TEST(!layout.input.scenes.front().instances[0].solid);
    const cuda::StructuresInput::Scene & world = layout.input.scenes.back();
    BOOST_REQUIRE(world.instances.size() == 3U);
    BOOST_TEST(!world.instances[1].solid);
    BOOST_TEST(world.instances[2].solid);
}

// a mesh runs the any-hit program where one of its faces takes a cut-out material, and not where
// its instance lists one that none of them takes. The instance itself is cut out either way
BOOST_AUTO_TEST_CASE(moya_cuda_layout_a_cut_out_face_runs_any_hit_test) {
    geometry::Prototypes prototypes = shuttered();
    kernel::surface::Material cut;
    cut.boundary = 1;
    prototypes.materials.push_back(cut);
    prototypes.materials.push_back(kernel::surface::Material {});
    const std::uint32_t faced = meshOf(prototypes, { triangle(0.0F) });
    const std::uint32_t unfaced = meshOf(prototypes, { triangle(1.0F) });
    prototypes.slots = { 1U, 0U };
    prototypes.geometries[faced].slots = 0U;
    prototypes.geometries[unfaced].slots = 1U;
    const std::uint32_t first = placed(prototypes, geometry::Prototype::Geometry, faced, geometry::Group::kWorld, { 1U, 0U });
    const std::uint32_t second = placed(prototypes, geometry::Prototype::Geometry, unfaced, geometry::Group::kWorld, { 1U, 0U });
    const CudaLayout layout = laidOut(prototypes);
    BOOST_TEST(inputOf(layout, faced).anyHit);
    BOOST_TEST(!inputOf(layout, unfaced).anyHit);
    BOOST_TEST((layout.placings[first].cut == cuda::Cut::Out));
    BOOST_TEST((layout.placings[second].cut == cuda::Cut::Out));
}

// a group is a scene for each depth a chain places it at, and an instance a chain would hold
// deeper than a hit records is left out of that scene alone
BOOST_AUTO_TEST_CASE(moya_cuda_layout_nesting_stops_at_the_instance_depth_test) {
    geometry::Prototypes prototypes = shuttered();
    const std::uint32_t mesh = meshOf(prototypes, { triangle(0.0F) });
    std::vector<std::uint32_t> groups;
    groups.reserve(kernel::geometry::kInstanceDepth);
    for (std::uint32_t level = 0; level < kernel::geometry::kInstanceDepth; ++level) {
        groups.push_back(groupOf(prototypes));
    }
    placed(prototypes, geometry::Prototype::Geometry, mesh, groups.back());
    for (std::size_t level = 0; level + 1U < groups.size(); ++level) {
        placed(prototypes, geometry::Prototype::Group, groups[level + 1U], groups[level]);
    }
    placed(prototypes, geometry::Prototype::Group, groups.front());
    placed(prototypes, geometry::Prototype::Group, groups.back());
    const CudaLayout layout = laidOut(prototypes);

    // the deepest group is built once, at the depth the short chain places it. The long chain has
    // no room for the mesh, so it places nothing and the world leaves it out
    BOOST_TEST(layout.placed);
    BOOST_TEST(layout.input.geometries.size() == 1U);
    const std::size_t deepest = static_cast<std::size_t>(std::count_if(layout.groups.begin(), layout.groups.end(), [&](const auto & group) {
        return group.first == groups.back();
    }));
    BOOST_TEST(deepest == 1U);
    BOOST_TEST(layout.input.scenes.back().instances.size() == 1U);
    BOOST_TEST(layout.input.scenes.size() == 2U);
}

// with nothing touched, a later layout keeps every geometry and scene. A mesh built again with the
// same triangles is refit when both layouts build for updating, and built again otherwise, and
// either way the scenes that place it are built again. A moved instance builds its scene again,
// and a new shutter keeps nothing
BOOST_AUTO_TEST_CASE(moya_cuda_layout_keeps_or_refits_what_an_edit_left_test) {
    geometry::Prototypes prototypes = shuttered();
    const std::uint32_t mesh = meshOf(prototypes, { stacked(0.0F) });
    const std::uint32_t other = meshOf(prototypes, { triangle(2.0F) });
    const std::uint32_t instance = placed(prototypes, geometry::Prototype::Geometry, mesh);
    placed(prototypes, geometry::Prototype::Geometry, other);
    const CudaLayout first = laidOut(prototypes, cuda::Building::Updating);
    BOOST_TEST(inputOf(first, mesh).kept == cuda::kNew);
    BOOST_TEST(first.input.scenes.back().kept == cuda::kNew);

    const CudaLayout same = laidOut(prototypes, cuda::Building::Updating, &first);
    BOOST_TEST(inputOf(same, mesh).kept != cuda::kNew);
    BOOST_TEST(inputOf(same, other).kept != cuda::kNew);
    BOOST_TEST(same.input.scenes.back().kept != cuda::kNew);

    const std::vector<std::uint32_t> rebuilt { mesh };
    const CudaLayout refit = laidOut(prototypes, cuda::Building::Updating, &first, rebuilt);
    BOOST_TEST(inputOf(refit, mesh).kept == cuda::kNew);
    BOOST_TEST(inputOf(refit, mesh).updated == indexOf(first, mesh));
    BOOST_TEST(inputOf(refit, mesh).points.size() == 1U);
    BOOST_TEST(inputOf(refit, other).kept != cuda::kNew);
    BOOST_TEST(refit.input.scenes.back().kept == cuda::kNew);

    const CudaLayout traced = laidOut(prototypes, cuda::Building::Tracing, &first, rebuilt);
    BOOST_TEST(inputOf(traced, mesh).updated == cuda::kNew);
    BOOST_TEST(inputOf(traced, mesh).kept == cuda::kNew);

    prototypes.instances[instance].transform = glm::translate(glm::mat4(1.0F), glm::vec3 { 0.0F, 0.0F, 1.0F });
    const CudaLayout moved = laidOut(prototypes, cuda::Building::Updating, &first);
    BOOST_TEST(inputOf(moved, mesh).kept != cuda::kNew);
    BOOST_TEST(moved.input.scenes.back().kept == cuda::kNew);

    prototypes.close = 0.5F;
    const CudaLayout reshuttered = laidOut(prototypes, cuda::Building::Updating, &first);
    BOOST_TEST(inputOf(reshuttered, mesh).kept == cuda::kNew);
    BOOST_TEST(inputOf(reshuttered, mesh).updated == cuda::kNew);
    BOOST_TEST(reshuttered.input.scenes.back().kept == cuda::kNew);
}

};  // namespace
};  // namespace v3d::moya::tracing
