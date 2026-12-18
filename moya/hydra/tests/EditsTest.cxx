/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::objectIn;
using hosted::stageOf;

/**
 * A wall that fills the camera's view under a moved Xform, of a material of a base colour, lit by
 * a distant light, rendered through a settings prim.
 **/
const char * const kLitWall = R"(def Camera "camera" {
    double3 xformOp:translate = (0, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def Xform "World" {
    double3 xformOp:translate = (0, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "wall" (
        prepend apiSchemas = ["MaterialBindingAPI"]
    ) {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        rel material:binding = </Paint>
    }
}
def Material "Paint" {
    token outputs:mtlx:surface.connect = </Paint/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        color3f inputs:base_color = (0.8, 0.8, 0.8)
        token outputs:out
    }
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 4
}
)";

BOOST_AUTO_TEST_SUITE(hydra_delegate)

/** An entry of what the delegate's last build rebuilt, as its render stats give it. **/
template <typename Value>
Value builtOf(Host & host, const std::string & entry) {
    const PXR_NS::VtDictionary stats = host.delegate().GetRenderStats();
    const PXR_NS::VtDictionary built = PXR_NS::VtDictionaryGet<PXR_NS::VtDictionary>(stats, "moya:built", PXR_NS::VtDefault = PXR_NS::VtDictionary());
    BOOST_REQUIRE(built.count(entry) == 1U);
    return PXR_NS::VtDictionaryGet<Value>(built, entry);
}

/** A string of the delegate's render stats, or empty. **/
std::string statOf(Host & host, const std::string & key) {
    return PXR_NS::VtDictionaryGet<std::string>(host.delegate().GetRenderStats(), key, PXR_NS::VtDefault = std::string());
}

/**
 * Checks that the render runs on the device asked for: the CPU for `cpu`, and for `gpu` a GPU, or
 * the CPU with the reason no GPU opened.
 **/
void rendersOn(Host & host, const std::string & device) {
    const std::string name = statOf(host, "moya:device");
    const std::string unopened = statOf(host, "moya:unopened");
    if (device == "cpu" || !unopened.empty()) {
        BOOST_TEST(name == "CPU", device);
    } else {
        BOOST_TEST(name != "CPU", device);
    }
    BOOST_TEST((device == "gpu" || unopened.empty()), device << ": " << unopened);
}

// an edit to a transformation, a material input, a light and a camera each rebuilds only what it
// touched, and the edited stage ends on the bytes of a fresh render, on each device
BOOST_AUTO_TEST_CASE(hydra_each_edit_rebuilds_only_what_it_touched_test) {
    for (const std::string device : { "cpu", "gpu" }) {
        const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
        Host host(stage, 4, 3);
        host.setting("moya:device", PXR_NS::VtValue(device));
        host.choose("/settings", "");
        BOOST_REQUIRE(host.converge());
        rendersOn(host, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") > 0U, device);
        BOOST_TEST(builtOf<bool>(host, "madeFilm"), device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/World")).GetAttribute(PXR_NS::TfToken("xformOp:translate")).Set(PXR_NS::GfVec3d(0.5, 0.0, 0.0));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);
        BOOST_TEST(!builtOf<bool>(host, "madeFilm"), device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/Paint/Surface")).GetAttribute(PXR_NS::TfToken("inputs:base_color")).Set(PXR_NS::GfVec3f(0.2F, 0.6F, 0.4F));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") > 0U, device);
        BOOST_TEST(builtOf<bool>(host, "madeSurfaces"), device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/sun")).GetAttribute(PXR_NS::TfToken("inputs:intensity")).Set(2.0F);
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") > 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/camera")).GetAttribute(PXR_NS::TfToken("xformOp:translate")).Set(PXR_NS::GfVec3d(0.0, 0.25, 0.0));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);
        BOOST_TEST(!builtOf<bool>(host, "tree"), device);
        BOOST_TEST(!builtOf<bool>(host, "madeSurfaces"), device);
        BOOST_TEST(!builtOf<bool>(host, "madeFilm"), device);
        rendersOn(host, device);
        const std::vector<float> edited = host.floats();

        Host fresh(stage, 4, 3);
        fresh.setting("moya:device", PXR_NS::VtValue(device));
        fresh.choose("/settings", "");
        BOOST_REQUIRE(fresh.converge());
        BOOST_TEST((edited == fresh.floats()), device);
    }
}

#ifdef V3D_MOYA_OSL
// a GPU runs no OSL, so moya:withoutOsl names each material of materials-osl whose OSL the render
// left out, and the CPU, which runs it, names none
BOOST_AUTO_TEST_CASE(hydra_a_gpu_names_each_material_without_its_osl_test) {
    for (const std::string device : { "cpu", "gpu" }) {
        Host host(PXR_NS::UsdStage::Open(V3D_MOYA_HYDRA_MATERIALS_OSL), 4, 2);
        host.setting("moya:device", PXR_NS::VtValue(device));
        host.choose("/Render/settings", "");
        BOOST_REQUIRE(host.converge());
        rendersOn(host, device);
        const PXR_NS::VtArray<std::string> named = PXR_NS::VtDictionaryGet<PXR_NS::VtArray<std::string>>(host.delegate().GetRenderStats(), "moya:withoutOsl",
            PXR_NS::VtDefault = PXR_NS::VtArray<std::string>());
        std::vector<std::string> sorted(named.begin(), named.end());
        std::ranges::sort(sorted);
        const std::vector<std::string> want = statOf(host, "moya:device") == "CPU" ? std::vector<std::string> {} :
                                                                                     std::vector<std::string> { "/Looks/banded", "/Looks/glazed" };
        BOOST_TEST(sorted == want, boost::test_tools::per_element());
    }
}
#endif

// a setting that names another device ends the session, and the next renders the scene from
// nothing on that device, ending where a fresh render does
BOOST_AUTO_TEST_CASE(hydra_the_device_setting_moves_the_render_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "cpu");

    host.setting("moya:device", PXR_NS::VtValue(std::string("gpu")));
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "gpu");
    BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") > 0U);
    BOOST_TEST(builtOf<bool>(host, "madeFilm"));
    const std::vector<float> moved = host.floats();

    Host fresh(stage, 4, 3);
    fresh.setting("moya:device", PXR_NS::VtValue(std::string("gpu")));
    fresh.choose("/settings", "");
    BOOST_REQUIRE(fresh.converge());
    BOOST_TEST((moved == fresh.floats()));

    // a device the delegate has no name for leaves the options' device, the CPU
    host.setting("moya:device", PXR_NS::VtValue(std::string("tpu")));
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "cpu");
}

/**
 * An edit that changes nothing commits nothing, so a converged render stays converged.
 *
 * Passes before the change: the walk has set only the parameters whose values changed since it
 * first read the scene index. The case holds the rule for edits made while rendering.
 **/
BOOST_AUTO_TEST_CASE(hydra_an_edit_that_changes_nothing_commits_nothing_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    BOOST_REQUIRE(host.converge());

    // a scale of one moves nothing, though it dirties the transform
    const PXR_NS::UsdPrim world = stage->GetPrimAtPath(PXR_NS::SdfPath("/World"));
    world.CreateAttribute(PXR_NS::TfToken("xformOp:scale"), PXR_NS::SdfValueTypeNames->Double3).Set(PXR_NS::GfVec3d(1.0));
    world.GetAttribute(PXR_NS::TfToken("xformOpOrder")).Set(PXR_NS::VtTokenArray { PXR_NS::TfToken("xformOp:translate"), PXR_NS::TfToken("xformOp:scale") });
    host.execute();
    BOOST_TEST(host.pass().IsConverged());

    world.GetAttribute(PXR_NS::TfToken("xformOp:scale")).Set(PXR_NS::GfVec3d(2.0));
    host.execute();
    BOOST_TEST(!host.pass().IsConverged());
    BOOST_REQUIRE(host.converge());
}

/**
 * A removed prim removes its objects, and a prim made again under its path is made again.
 *
 * Passes before the change: the walk has kept each prim's objects by its path since it first read
 * the scene index. The case holds the rule for edits made while rendering.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_prim_made_again_under_its_path_is_made_again_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    std::string described = host.describe();
    BOOST_TEST(!objectIn(described, "mesh \"/World/wall\"").empty(), described);
    BOOST_TEST(!objectIn(described, "distantLight \"/sun\"").empty(), described);

    stage->RemovePrim(PXR_NS::SdfPath("/World/wall"));
    stage->RemovePrim(PXR_NS::SdfPath("/sun"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/wall\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/World/wall\"").empty(), described);
    BOOST_TEST(objectIn(described, "distantLight \"/sun\"").empty(), described);

    PXR_NS::UsdPrim sphere = stage->DefinePrim(PXR_NS::SdfPath("/World/wall"), PXR_NS::TfToken("Sphere"));
    sphere.CreateAttribute(PXR_NS::TfToken("radius"), PXR_NS::SdfValueTypeNames->Double).Set(2.0);
    stage->DefinePrim(PXR_NS::SdfPath("/sun"), PXR_NS::TfToken("DistantLight"))
        .CreateAttribute(PXR_NS::TfToken("inputs:intensity"), PXR_NS::SdfValueTypeNames->Float).Set(3.0F);
    described = host.describe();
    holds(described, "sphere \"/World/wall\"", "radius float = 2");
    holds(described, "instance \"/World/wall\"", "prototype handle = sphere \"/World/wall\"");
    holds(described, "distantLight \"/sun\"", "intensity float = 3");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
