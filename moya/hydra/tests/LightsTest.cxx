/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>

#include <cstddef>
#include <sstream>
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

BOOST_AUTO_TEST_SUITE(hydra_delegate)

/** The floats of an object's transform in a description, or none when it has none. **/
std::vector<float> matrixIn(const std::string & description, const std::string & object) {
    const std::string found = objectIn(description, object);
    const std::string line = "    transform matrix = [";
    const std::size_t start = found.find(line);
    if (start == std::string::npos) {
        return {};
    }
    std::istringstream numbers(found.substr(start + line.size(), found.find(']', start) - start - line.size()));
    std::vector<float> floats;
    float value = 0.0F;
    while (numbers >> value) {
        floats.push_back(value);
    }
    return floats;
}

// each UsdLux light is moya's light of the same name, with its parameters by moya's names
BOOST_AUTO_TEST_CASE(hydra_each_usdlux_light_is_described_test) {
    Host host(stageOf(R"(def RectLight "rect" (
    prepend apiSchemas = ["ShapingAPI"]
) {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    float inputs:intensity = 5
    float inputs:exposure = 1
    color3f inputs:color = (1, 0.5, 0.25)
    bool inputs:normalize = 1
    bool inputs:enableColorTemperature = 1
    float inputs:colorTemperature = 3000
    float inputs:width = 2
    float inputs:height = 3
    asset inputs:texture:file = @glow.exr@
    float inputs:shaping:cone:angle = 30
    float inputs:shaping:cone:softness = 0.25
    float inputs:shaping:ies:angleScale = 0.5
    string lightGroup = "key"
}
def DiskLight "disk" {
    float inputs:radius = 0.25
}
def SphereLight "sphere" {
    float inputs:radius = 2
    bool treatAsPoint = 1
}
def CylinderLight "cylinder" {
    float inputs:radius = 0.1
    float inputs:length = 4
}
def DistantLight "sun" {
    float inputs:angle = 1
}
def DomeLight "sky" {
    asset inputs:texture:file = @sky.exr@
    token inputs:texture:format = "latlong"
    bool inputs:normalize = 1
}
def DomeLight_1 "pole" {
    token poleAxis = "Z"
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string rect = "rectLight \"/rect\"";
    holds(described, rect, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");
    holds(described, rect, "intensity float = 5");
    holds(described, rect, "exposure float = 1");
    holds(described, rect, "colour colour = (1, 0.5, 0.25)");
    holds(described, rect, "normalize integer = 1");
    holds(described, rect, "enableColorTemperature integer = 1");
    holds(described, rect, "colorTemperature float = 3000");
    holds(described, rect, "width float = 2");
    holds(described, rect, "height float = 3");
    holds(described, rect, "texture string = \"glow.exr\"");
    holds(described, rect, "coneAngle float = 30");
    holds(described, rect, "coneSoftness float = 0.25");
    holds(described, rect, "iesAngleScale float = 0.5");
    holds(described, rect, "lightGroup string = \"key\"");
    holds(described, "diskLight \"/disk\"", "radius float = 0.25");
    holds(described, "sphereLight \"/sphere\"", "radius float = 2");
    holds(described, "sphereLight \"/sphere\"", "treatAsPoint integer = 1");
    holds(described, "cylinderLight \"/cylinder\"", "radius float = 0.1");
    holds(described, "cylinderLight \"/cylinder\"", "length float = 4");
    holds(described, "distantLight \"/sun\"", "angle float = 1");
    holds(described, "domeLight \"/sky\"", "texture string = \"sky.exr\"");
    holds(described, "domeLight \"/sky\"", "format string = \"latlong\"");
    // UsdLux never normalises a dome
    holds(described, "domeLight \"/sky\"", "normalize integer = 0");
    // a stage whose up axis is y turns a dome whose pole is z, so that its +y lies along z
    const std::vector<float> turned = matrixIn(described, "domeLight \"/pole\"");
    const std::vector<float> expected { 1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1 };
    BOOST_REQUIRE(turned.size() == expected.size());
    for (std::size_t at = 0; at < expected.size(); at++) {
        BOOST_TEST(turned[at] == expected[at], boost::test_tools::tolerance(1e-6F));
    }
}

// an input in moya's namespace sets the light's parameter it names, one UsdLux has no term for.
// One that names a parameter UsdLux gives, one the walk sets, none, or one of a type the parameter
// does not take, sets nothing
BOOST_AUTO_TEST_CASE(hydra_a_light_input_in_moyas_namespace_sets_its_parameter_test) {
    Host host(stageOf(R"(def DomeLight "sky" {
    int inputs:moya:camera = 0
    float inputs:moya:intensity = 7
    int inputs:moya:shadowIncludeRoot = 0
    float inputs:moya:nothing = 1
}
def DomeLight "seen" {
    string inputs:moya:camera = "off"
}
def Mesh "glow" (
    prepend apiSchemas = ["MeshLightAPI"]
) {
    int inputs:moya:camera = 1
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
)"),
        4, 2);
    const std::string described = host.describe();
    holds(described, "domeLight \"/sky\"", "camera integer = 0");
    holds(described, "domeLight \"/sky\"", "intensity float = 1");
    holds(described, "domeLight \"/sky\"", "shadowIncludeRoot integer = 1");
    holds(described, "domeLight \"/seen\"", "camera integer = 1");
    holds(described, "meshLight \"/glow\"", "camera integer = 1");
}

// a light's links name the instances in their collections, an instancer's every instance among
// them, and an edit to a collection or to a light's visibility edits the light
BOOST_AUTO_TEST_CASE(hydra_a_light_links_the_instances_its_collections_hold_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def SphereLight "key" {
    rel collection:lightLink:includes = [</a>, </PI>]
    uniform bool collection:lightLink:includeRoot = 0
    rel collection:shadowLink:excludes = [</b>]
}
def SphereLight "fill" {
    bool inputs:shadow:enable = 0
}
def SphereLight "rim" {
}
def Mesh "a" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Mesh "b" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def PointInstancer "PI" {
    rel prototypes = [</PI/P>]
    int[] protoIndices = [0, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0)]
    def Sphere "P" {
    }
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string key = "sphereLight \"/key\"";
    holds(described, key, "includeRoot integer = 0");
    holds(described, key, "instances handle[3] = instance \"/a\" instance \"/PI[0]\" instance \"/PI[1]\"");
    holds(described, key, "shadowIncludeRoot integer = 0");
    holds(described, key, "shadowInstances handle[3] = instance \"/a\" instance \"/PI[0]\" instance \"/PI[1]\"");
    holds(described, "sphereLight \"/fill\"", "includeRoot integer = 1");
    holds(described, "sphereLight \"/fill\"", "shadowIncludeRoot integer = 0");
    holds(described, "sphereLight \"/fill\"", "shadowInstances handle[0] =");
    holds(described, "sphereLight \"/rim\"", "includeRoot integer = 1");
    holds(described, "sphereLight \"/rim\"", "shadowIncludeRoot integer = 1");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/key")).GetRelationship(PXR_NS::TfToken("collection:lightLink:includes")).SetTargets({ PXR_NS::SdfPath("/b") });
    described = host.describe();
    holds(described, key, "instances handle[1] = instance \"/b\"");

    PXR_NS::UsdPrim rim = stage->GetPrimAtPath(PXR_NS::SdfPath("/rim"));
    rim.CreateAttribute(PXR_NS::TfToken("visibility"), PXR_NS::SdfValueTypeNames->Token).Set(PXR_NS::TfToken("invisible"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "sphereLight \"/rim\"").empty(), described);
    rim.GetAttribute(PXR_NS::TfToken("visibility")).Set(PXR_NS::TfToken("inherited"));
    described = host.describe();
    holds(described, "sphereLight \"/rim\"", "includeRoot integer = 1");

    stage->RemovePrim(PXR_NS::SdfPath("/key"));
    described = host.describe();
    BOOST_TEST(objectIn(described, key).empty(), described);
}

// a mesh with MeshLightAPI is a mesh light of its geometry, which goes once the schema does
BOOST_AUTO_TEST_CASE(hydra_a_mesh_light_names_its_geometry_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Mesh "panel" (
    prepend apiSchemas = ["MeshLightAPI"]
) {
    double3 xformOp:translate = (0, 0, 4)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    float inputs:intensity = 3
    color3f inputs:color = (1, 0, 0)
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string light = "meshLight \"/panel\"";
    holds(described, light, "geometry handle = mesh \"/panel\"");
    holds(described, light, "intensity float = 3");
    holds(described, light, "colour colour = (1, 0, 0)");
    holds(described, light, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 4 1]");
    // the mesh is still rendered as geometry
    holds(described, "instance \"/panel\"", "prototype handle = mesh \"/panel\"");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/panel")).RemoveAppliedSchema(PXR_NS::TfToken("MeshLightAPI"));
    described = host.describe();
    BOOST_TEST(objectIn(described, light).empty(), described);
    holds(described, "instance \"/panel\"", "prototype handle = mesh \"/panel\"");
}

// a distant light shining down -z lights a wall that faces the camera, and lights nothing once
// its link holds nothing
BOOST_AUTO_TEST_CASE(hydra_a_light_lights_the_wall_it_links_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
)");
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[pixel * 4] > 0.0F);
    }

    const PXR_NS::UsdPrim sun = stage->GetPrimAtPath(PXR_NS::SdfPath("/sun"));
    sun.CreateAttribute(PXR_NS::TfToken("collection:lightLink:includeRoot"), PXR_NS::SdfValueTypeNames->Bool, false, PXR_NS::SdfVariabilityUniform).Set(false);
    BOOST_REQUIRE(host.converge());
    values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
