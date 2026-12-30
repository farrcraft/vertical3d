/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/figure/Look.h>
#include <api/interchange/figure/Part.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Looks.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdShade/input.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "Validate.h"

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::test::colour;
using v3d::interchange::test::Inputs;
using v3d::interchange::test::number;
using v3d::interchange::test::same;
using v3d::material::Material;
using v3d::material::test::required;

Material material(const std::string& name, const Inputs& inputs) {
    Material made = Material::make(name);
    required(made.surface).inputs = inputs;
    return made;
}

/**
 * Two parts of a figure, each a triangle. The one in front lights nothing and wears a blended
 * material. Each material has a preview of another colour.
 **/
Scene parts() {
    Scene scene;
    scene.materials = { material("Plain", { { "base_color", colour(1.0F, 0.0F, 0.0F, "lin_rec709_scene") } }),
        material("Glow", { { "transmission_weight", number(1.0F) } }) };
    const Inputs blue { { "base_color", colour(0.0F, 0.0F, 1.0F, "lin_rec709_scene") }, { "transmission_depth", number(2.0F) } };
    scene.looks = { { .material = 1, .blended = true, .preview = material("Glow", blue) },
        { .material = 0, .preview = material("Plain", { { "base_color", colour(0.0F, 1.0F, 0.0F, "lin_rec709_scene") } }) } };
    for (std::size_t each = 0; each < 2; each++) {
        Mesh mesh;
        mesh.name = each == 0 ? "back" : "front";
        mesh.points = { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) };
        mesh.counts = { 3 };
        mesh.indices = { 0, 1, 2 };
        mesh.slots = { { .name = "slot", .material = each } };
        mesh.faceSlots = { 0 };
        Node node;
        node.name = mesh.name;
        node.mesh = each;
        node.part = v3d::interchange::figure::Part { .figure = 7, .order = static_cast<int>(each) + 2, .lightless = each == 1 };
        scene.meshes.push_back(mesh);
        scene.nodes.push_back(node);
    }
    return scene;
}

BOOST_AUTO_TEST_SUITE(interchange_usd_figure_test)

/**
 * A part of a figure has moya's numbers as whole numbers that hold for the whole of its mesh. The
 * network of a blended material is marked for moya, and the preview is the look's own.
 **/
BOOST_AUTO_TEST_CASE(usd_a_part_of_a_figure_is_marked_for_moya_test) {
    boost::filesystem::create_directories("written");
    const auto notes = v3d::interchange::usd::write(parts(), "written/parts.usda", 1.0, { .materialx = V3D_MATERIALX_LIBRARIES });
    BOOST_REQUIRE(notes.has_value());
    BOOST_CHECK(notes->empty());
    v3d::interchange::usd::test::validate("written/parts.usda");
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/parts.usda");
    BOOST_REQUIRE(stage);

    const auto mark = [&stage](const std::string& prim, const std::string& name) {
        const pxr::UsdGeomPrimvar found = pxr::UsdGeomPrimvarsAPI(stage->GetPrimAtPath(pxr::SdfPath("/root/" + prim))).GetPrimvar(pxr::TfToken("moya:" + name));
        int value = -1;
        return found && found.GetInterpolation() == pxr::UsdGeomTokens->constant && found.Get(&value) ? value : -1;
    };
    BOOST_CHECK_EQUAL(mark("back", "figure"), 7);
    BOOST_CHECK_EQUAL(mark("back", "order"), 2);
    BOOST_CHECK_EQUAL(mark("back", "lightless"), -1);
    BOOST_CHECK_EQUAL(mark("front", "figure"), 7);
    BOOST_CHECK_EQUAL(mark("front", "order"), 3);
    BOOST_CHECK_EQUAL(mark("front", "lightless"), 1);

    const auto surface = [&stage](const std::string& name, const std::string& context) {
        const pxr::UsdShadeMaterial made(stage->GetPrimAtPath(pxr::SdfPath("/root/mtl/" + name)));
        return made.ComputeSurfaceSource(pxr::TfToken(context));
    };
    const auto blended = [&surface](const std::string& name) {
        bool value = false;
        const pxr::UsdShadeInput input = surface(name, "mtlx").GetInput(pxr::TfToken("moya:blend"));
        return input && input.Get(&value) && value;
    };
    BOOST_CHECK(blended("Glow"));
    BOOST_CHECK(!blended("Plain"));
    const auto diffuse = [&surface](const std::string& name) {
        pxr::GfVec3f value(0.0F);
        surface(name, "").GetInput(pxr::TfToken("diffuseColor")).Get(&value);
        return value;
    };
    BOOST_CHECK(diffuse("Glow") == pxr::GfVec3f(0.0F, 0.0F, 1.0F));
    BOOST_CHECK(diffuse("Plain") == pxr::GfVec3f(0.0F, 1.0F, 0.0F));
}

/**
 * A stage read back has the materials without moya's mark, which is no input of theirs, and a note
 * says so.
 **/
BOOST_AUTO_TEST_CASE(usd_moyas_own_inputs_are_not_read_test) {
    boost::filesystem::create_directories("written");
    BOOST_REQUIRE(v3d::interchange::usd::write(parts(), "written/marked.usda", 1.0, { .materialx = V3D_MATERIALX_LIBRARIES }).has_value());
    const v3d::interchange::Read read = v3d::interchange::usd::read("written/marked.usda", V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read.has_value());
    const Material& glow = v3d::interchange::test::materialNamed(*read, "Glow");
    BOOST_CHECK_EQUAL(required(glow.surface).inputs.size(), 1U);
    BOOST_CHECK(std::ranges::any_of(read->notes, [](const std::string& note) { return note.contains("Glow's input moya:blend is moya's own"); }));
}

/** The lengths of a preview are scaled with those of the material it stands for. **/
BOOST_AUTO_TEST_CASE(usd_a_preview_is_scaled_test) {
    Scene scene = parts();
    v3d::interchange::rescale(&scene, 10.0F);
    BOOST_CHECK(same(required(scene.looks.front().preview.surface).inputs.at("transmission_depth"), number(20.0F)));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
