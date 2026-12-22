/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/slot/CutOuts.h>
#include <moya/libmoya/geometry/slot/Slots.h>
#include <moya/libmoya/geometry/slot/Worn.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Geometry.h>
#include <moya/libmoya/kernel/surface/Instance.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/tests/support/cases/FaceMaterials.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace accel = v3d::moya::accel;
namespace colour = v3d::colour;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;
typedef v3d::moya::device::CpuDevice CpuDevice;
typedef std::vector<std::uint32_t> Indices;

/** How many triangles tiles() makes. **/
constexpr std::size_t kTiles = 4;

/** A scene of materials named red and blue, and one of half opacity. **/
struct Painted {
    Staged staged { 1 };
    scene::Scene & made { staged.made };
    scene::Handle red;
    scene::Handle blue;
    scene::Handle veil;

    Painted() {
        red = staged.material("red", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F, 0.1F, 0.1F }) } });
        blue = staged.material("blue", { { "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.1F, 0.8F }) } });
        veil = staged.material("veil", { { "geometry_opacity", scene::Value::number(0.5F) } });
    }

    void applied() {
        made.commit();
        made.apply();
    }

    /** The place among the prototypes' materials of one of the scene's, or kNoMaterial. **/
    static std::uint32_t placeOf(const geometry::Prototypes & prototypes, const scene::Handle & material) {
        for (std::size_t i = 0; i < prototypes.materialHandles.size(); ++i) {
            if (prototypes.materialHandles[i].index == material.index) {
                return static_cast<std::uint32_t>(i);
            }
        }
        return kernel::surface::kNoMaterial;
    }
};

/** Triangles of a face each in z = 0, one above each whole x from zero, facing -z. **/
std::vector<glm::vec3> tiles() {
    std::vector<glm::vec3> out;
    for (std::size_t tile = 0; tile < kTiles; ++tile) {
        const auto x = static_cast<float>(tile);
        out.insert(out.end(), { { x - 0.4F, -0.4F, 0.0F }, { x, 0.4F, 0.0F }, { x + 0.4F, -0.4F, 0.0F } });
    }
    return out;
}

/** The material each tile's hit takes, where the tiles are moved up by a height. **/
std::vector<std::uint32_t> materialsAt(const geometry::Prototypes & prototypes, float height) {
    std::vector<kernel::geometry::Ray> rays;
    for (std::size_t tile = 0; tile < kTiles; ++tile) {
        kernel::geometry::Ray ray;
        ray.origin = glm::vec3 { static_cast<float>(tile), height, -3.0F };
        ray.direction = glm::vec3 { 0.0F, 0.0F, 1.0F };
        rays.push_back(ray);
    }
    CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, rays, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    std::vector<std::uint32_t> out;
    for (std::size_t i = 0; i < rays.size(); ++i) {
        BOOST_TEST_REQUIRE(traced.nearest[i].found());
        out.push_back(held.materialOf(traced.nearest[i]));
        BOOST_TEST(out.back() == held.at(traced.nearest[i], rays[i]).material);
    }
    return out;
}

// a hit takes its face's slot's entry in the list of the innermost instance that names any. A slot
// below zero, one past the list and one whose entry is null have no material, even inside an
// instance that lists one. An instance whose list names nothing takes the list around it
BOOST_AUTO_TEST_CASE(moya_face_materials_a_hit_takes_its_faces_entry_of_the_nearest_list_test) {
    Painted painted;
    scene::Scene & made = painted.made;
    const scene::Handle strip = mesh(made, "strip", tiles());
    made.set(strip, "slot", scene::Value::integers({ 2, 0, 1, -1 }));
    const scene::Handle rack = made.create("group", "rack");
    const scene::Handle own = instanced(made, "own", strip, rack, glm::mat4(1.0F));
    made.set(own, "material", scene::Value::handles({ painted.red, {}, painted.blue }));
    const scene::Handle plain = instanced(made, "plain", strip, rack, moved(0.0F, 1.0F, 0.0F));
    made.set(plain, "material", scene::Value::handles({ {}, {} }));
    const scene::Handle outer = instanced(made, "rack", rack, {}, glm::mat4(1.0F));
    made.set(outer, "material", scene::Value::handles({ painted.blue, painted.veil }));
    painted.applied();
    const geometry::Prototypes prototypes = geometry::gather(made, {});
    const std::uint32_t red = Painted::placeOf(prototypes, painted.red);
    const std::uint32_t blue = Painted::placeOf(prototypes, painted.blue);
    const std::uint32_t veil = Painted::placeOf(prototypes, painted.veil);
    const std::uint32_t none = kernel::surface::kNoMaterial;
    BOOST_TEST((materialsAt(prototypes, 0.0F) == Indices { blue, red, none, none }));
    BOOST_TEST((materialsAt(prototypes, 1.0F) == Indices { none, blue, veil, none }));
}

// a mesh that gives no slots has every face in slot 0, and so has one whose slots are not one for
// each face, which is reported. A removed material leaves its slot with none
BOOST_AUTO_TEST_CASE(moya_face_materials_slots_that_are_not_the_faces_are_reported_test) {
    Painted painted;
    scene::Scene & made = painted.made;
    const scene::Handle strip = mesh(made, "strip", tiles());
    const scene::Handle placed = instanced(made, "strip", strip, {}, glm::mat4(1.0F));
    made.set(placed, "material", scene::Value::handles({ painted.red, painted.blue }));
    painted.applied();
    const geometry::Prototypes bare = geometry::gather(made, {});
    BOOST_TEST(bare.geometries[0].slots == kernel::surface::kNoSlots);
    BOOST_TEST((materialsAt(bare, 0.0F) == Indices(kTiles, Painted::placeOf(bare, painted.red))));

    made.set(strip, "slot", scene::Value::integers({ 1, 1 }));
    painted.applied();
    const geometry::Prototypes uneven = geometry::gather(made, {});
    BOOST_TEST(reported(uneven, "mesh strip has a slot for some of its faces but not all"));
    BOOST_TEST((materialsAt(uneven, 0.0F) == Indices(kTiles, Painted::placeOf(uneven, painted.red))));

    made.set(strip, "slot", scene::Value::integers({ 0, 1, 0, 1 }));
    made.remove(painted.red);
    painted.applied();
    const geometry::Prototypes removed = geometry::gather(made, {});
    BOOST_TEST(removed.reports.empty());
    const std::uint32_t blue = Painted::placeOf(removed, painted.blue);
    const std::uint32_t none = kernel::surface::kNoMaterial;
    BOOST_TEST((materialsAt(removed, 0.0F) == Indices { none, blue, none, blue }));
}

// a geometry's materials are those its faces take, each once with the slots that take it. One that
// every face takes names no slots
BOOST_AUTO_TEST_CASE(moya_face_materials_a_geometry_wears_what_its_faces_take_test) {
    Painted painted;
    scene::Scene & made = painted.made;
    const scene::Handle strip = mesh(made, "strip", tiles());
    made.set(strip, "slot", scene::Value::integers({ 3, 0, 1, 5 }));
    const scene::Handle mixed = instanced(made, "mixed", strip, {}, glm::mat4(1.0F));
    made.set(mixed, "material", scene::Value::handles({ painted.red, painted.blue, painted.veil, painted.red }));
    const scene::Handle whole = mesh(made, "whole", tiles());
    made.set(whole, "slot", scene::Value::integers({ 1, 1, 0, 1 }));
    made.set(instanced(made, "whole", whole, {}, glm::mat4(1.0F)), "material", scene::Value::handles({ painted.blue, painted.blue }));
    painted.applied();
    const geometry::Prototypes prototypes = geometry::gather(made, {});
    const geometry::slot::Slots slots(prototypes);
    const std::vector<geometry::slot::Worn> worn = slots.worn(0, 0);
    BOOST_TEST_REQUIRE(worn.size() == 2U);
    BOOST_TEST(worn[0].material == Painted::placeOf(prototypes, painted.red));
    BOOST_TEST((worn[0].slots == Indices { 0, 3 }));
    BOOST_TEST((slots.taking(0, worn[0]) == std::vector<bool> { true, true, false, false }));
    BOOST_TEST(worn[1].material == Painted::placeOf(prototypes, painted.blue));
    BOOST_TEST((slots.taking(0, worn[1]) == std::vector<bool> { false, false, true, false }));
    const std::vector<geometry::slot::Worn> all = slots.worn(1, 1);
    BOOST_TEST_REQUIRE(all.size() == 1U);
    BOOST_TEST(all[0].slots.empty());
    BOOST_TEST(slots.taking(1, all[0]).empty());
    BOOST_TEST(slots.worn(0, kernel::surface::kNoInstance).empty());
}

// a mesh is built with no spatial splits only where one of its faces takes a cut-out material, not
// where its instance lists one no face takes. An outer list reaches it through a group
BOOST_AUTO_TEST_CASE(moya_face_materials_a_mesh_is_cut_out_where_a_face_takes_a_cut_out_material_test) {
    constexpr std::size_t kSlivers = 64;
    for (const auto & [slot, cut] : { std::pair { 1, true }, std::pair { 2, false } }) {
        for (const bool grouped : { false, true }) {
            BOOST_TEST_CONTEXT("slot " << slot << (grouped ? " in a group" : "")) {
                Painted painted;
                scene::Scene & made = painted.made;
                const scene::Handle strip = mesh(made, "slivers", {}, { slivers(kSlivers, 5.0F) });
                std::vector<std::int32_t> faces(kSlivers, 0);
                faces.back() = slot;
                made.set(strip, "slot", scene::Value::integers(faces));
                scene::Handle placed;
                if (grouped) {
                    const scene::Handle rack = made.create("group", "rack");
                    instanced(made, "slivers", strip, rack, glm::mat4(1.0F));
                    placed = instanced(made, "rack", rack, {}, glm::mat4(1.0F));
                } else {
                    placed = instanced(made, "slivers", strip, {}, glm::mat4(1.0F));
                }
                made.set(placed, "material", scene::Value::handles({ painted.red, painted.veil, painted.blue }));
                painted.applied();
                const geometry::Prototypes prototypes = geometry::gather(made, {});
                BOOST_TEST((geometry::slot::CutOuts(prototypes).geometries() == std::vector<bool> { cut }));
                CpuDevice device;
                const std::size_t references = accel::assemble(device, prototypes).references.size() - (grouped ? 2U : 1U);
                if (cut) {
                    BOOST_TEST(references == kSlivers);
                } else {
                    BOOST_TEST(references > kSlivers);
                }
            }
        }
    }
}

// an edit of the slots of a mesh's faces, and one of the materials an instance lists, builds no
// hierarchy and makes no geometry again, and the next hits take the new materials. An edit that
// puts a face in a cut-out slot builds that mesh's alone
BOOST_AUTO_TEST_CASE(moya_face_materials_an_edit_of_them_builds_no_hierarchy_test) {
    Painted painted;
    scene::Scene & made = painted.made;
    const scene::Handle strip = mesh(made, "strip", tiles());
    made.set(strip, "slot", scene::Value::integers({ 0, 1, 0, 1 }));
    const scene::Handle rack = made.create("group", "rack");
    const scene::Handle placed = instanced(made, "strip", strip, rack, glm::mat4(1.0F));
    made.set(placed, "material", scene::Value::handles({ painted.red, painted.blue, painted.veil }));
    instanced(made, "rack", rack, {}, glm::mat4(1.0F));
    painted.applied();
    CpuDevice device;
    const colour::Config config;
    accel::Assembler assembler(device, config, {});
    assembler.update(made);
    const std::uint32_t red = Painted::placeOf(assembler.prototypes(), painted.red);
    const std::uint32_t blue = Painted::placeOf(assembler.prototypes(), painted.blue);
    BOOST_TEST((materialsAt(assembler.prototypes(), 0.0F) == Indices { red, blue, red, blue }));

    made.set(strip, "slot", scene::Value::integers({ 1, 1, 0, 0 }));
    painted.applied();
    assembler.update(made);
    BOOST_TEST(assembler.builtGeometries().empty());
    BOOST_TEST(assembler.builtGroups().empty());
    BOOST_TEST((materialsAt(assembler.prototypes(), 0.0F) == Indices { blue, blue, red, red }));

    made.set(placed, "material", scene::Value::handles({ painted.blue, painted.red, painted.veil }));
    painted.applied();
    assembler.update(made);
    BOOST_TEST(assembler.builtGeometries().empty());
    BOOST_TEST(assembler.builtGroups().empty());
    const std::uint32_t turnedRed = Painted::placeOf(assembler.prototypes(), painted.red);
    const std::uint32_t turnedBlue = Painted::placeOf(assembler.prototypes(), painted.blue);
    BOOST_TEST((materialsAt(assembler.prototypes(), 0.0F) == Indices { turnedRed, turnedRed, turnedBlue, turnedBlue }));

    made.set(strip, "slot", scene::Value::integers({ 1, 1, 0, 2 }));
    painted.applied();
    assembler.update(made);
    BOOST_TEST((assembler.builtGeometries() == Indices { strip.index }));

    // a transformation set beside the list still builds the group again
    made.set(placed, "material", scene::Value::handle(painted.red));
    made.set(placed, "transform", scene::Value::matrix(moved(0.0F, 0.1F, 0.0F)));
    painted.applied();
    assembler.update(made);
    BOOST_TEST(!assembler.builtGroups().empty());
}

/**
 * A subdivision surface of two square faces side by side in z = 0, from x = -1 to 1, the left in
 * slot 0 and the right in slot 1.
 **/
scene::Handle twoFaces(scene::Scene & made) {
    const scene::Handle out = made.create("subdivision", "pair");
    made.set(out, "P", scene::Value::points({ { -1.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { -1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F },
        { 1.0F, 1.0F, 0.0F } }));
    made.set(out, "vertices", scene::Value::integers({ 4, 4 }));
    made.set(out, "indices", scene::Value::integers({ 0, 1, 4, 3, 1, 2, 5, 4 }));
    made.set(out, "slot", scene::Value::integers({ 0, 1 }));
    made.set(out, "scheme", scene::Value::string("bilinear"));
    made.set(out, "displacementBound", scene::Value::number(1.0F));
    return out;
}

/** A material that raises a surface along its normal by a height. **/
scene::Handle raising(scene::Scene & made, const std::string & name, float height) {
    const scene::Handle node = made.create("shader", name);
    made.set(node, "shader", scene::Value::string("ND_displacement_float"));
    const scene::Value value = scene::Value::number(height);
    made.declare(node, scene::Declaration { .name = "displacement", .type = value.type(), .fallback = value });
    made.set(node, "displacement", value);
    const scene::Handle out = made.create("material", name);
    made.set(out, "displacement", scene::Value::handle(node));
    return out;
}

// each face of a subdivision surface is displaced by the material of its own slot. The edge two
// faces share is moved as one, so no crack opens. A face that takes no displacement keeps its
// limit normals, and one that does shades with its own
BOOST_AUTO_TEST_CASE(moya_face_materials_each_face_is_displaced_by_its_slots_material_test) {
    for (const bool both : { false, true }) {
        BOOST_TEST_CONTEXT((both ? "two displacements" : "one displacement")) {
            scene::Scene made(scene::kinds());
            const scene::Handle options = made.create("options", "options");
            made.set(options, "edgeLength", scene::Value::number(0.25F));
            const scene::Handle high = raising(made, "high", 0.5F);
            const scene::Handle low = raising(made, "low", 0.25F);
            const scene::Handle placed = instanced(made, "pair", twoFaces(made), {}, glm::mat4(1.0F));
            made.set(placed, "material", scene::Value::handles({ both ? low : scene::Handle {}, high }));
            made.commit();
            made.apply();
            const geometry::Prototypes prototypes = geometry::gather(made, {});
            const geometry::Geometry & pair = prototypes.geometries.at(0);
            BOOST_TEST_REQUIRE(pair.count > 2U);
            const float left = both ? 0.25F : 0.0F;
            std::size_t apart = 0;
            for (std::uint32_t triangle = 0; triangle < pair.count; ++triangle) {
                const bool right = prototypes.faces[pair.first + triangle] == 1U;
                for (std::uint32_t corner = 0; corner < 3U; ++corner) {
                    const glm::vec3 & point = prototypes.points[pair.points.first + (triangle * 3U) + corner];
                    if (std::fabs(point.x) > 1.0e-3F) {
                        apart += std::fabs(point.z - (right ? 0.5F : left)) < 1.0e-5F ? 0U : 1U;
                    }
                }
            }
            BOOST_TEST(apart == 0U);
            // every point on the shared edge lies at one height, whichever face it was cut from
            std::vector<float> heights;
            for (const glm::vec3 & point : prototypes.points) {
                if (std::fabs(point.x) <= 1.0e-3F) {
                    heights.push_back(point.z);
                }
            }
            BOOST_TEST_REQUIRE(!heights.empty());
            for (const float height : heights) {
                BOOST_TEST(height == heights.front());
            }
            const std::uint32_t normals = both ? 0U : 1U;
            BOOST_TEST(pair.primvarCount == normals);
            for (std::uint32_t triangle = 0; normals != 0U && triangle < pair.count; ++triangle) {
                const std::size_t from = prototypes.primvars[pair.primvars].first + (static_cast<std::size_t>(triangle) * 9U);
                const glm::vec3 normal { prototypes.primvarValues[from], prototypes.primvarValues[from + 1U], prototypes.primvarValues[from + 2U] };
                BOOST_TEST(glm::length(normal) == (prototypes.faces[pair.first + triangle] == 1U ? 0.0F : 1.0F), boost::test_tools::tolerance(1.0e-5F));
            }
        }
    }
}

// a mesh whose faces take a matte, a cut-out, an emitting and no material renders as a mesh for
// each of them does
BOOST_AUTO_TEST_CASE(moya_face_materials_one_mesh_renders_as_a_mesh_for_each_material_test) {
    CpuDevice device;
    cases::faces::renderAsMeshesOfTheirOwn(device);
}

};  // namespace
};  // namespace v3d::moya::tracing
