/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>

#include <algorithm>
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

/**
 * A point instancer moved along x, of a sphere's prototype and a prototype of a cube under an
 * Xform. Its second instance is turned half round z and scaled by two.
 **/
const char * const kInstancer = R"(def PointInstancer "PI" {
    double3 xformOp:translate = (100, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel prototypes = [</PI/Protos/A>, </PI/Protos/B>]
    int[] protoIndices = [0, 1, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0), (3, 0, 0)]
    quath[] orientations = [(1, 0, 0, 0), (0, 0, 0, 1), (1, 0, 0, 0)]
    float3[] scales = [(1, 1, 1), (2, 2, 2), (1, 1, 1)]
    int64[] invisibleIds = []
    def Scope "Protos" {
        def Sphere "A" {
            double3 xformOp:translate = (0, 0, 5)
            uniform token[] xformOpOrder = ["xformOp:translate"]
        }
        def Xform "B" {
            double3 xformOp:translate = (0, 7, 0)
            uniform token[] xformOpOrder = ["xformOp:translate"]
            def Cube "C" {
                double3 xformOp:translate = (0, 0, 9)
                uniform token[] xformOpOrder = ["xformOp:translate"]
            }
        }
    }
}
)";

/** A quad of flat faces under a moved Xform, with a primvar of each class and an indexed one. **/
const char * const kQuad = R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "mesh" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
        texCoord2f[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)] (interpolation = "faceVarying")
        color3f[] primvars:displayColor = [(1, 0, 0)]
        float[] primvars:id = [7] (interpolation = "uniform")
        float[] primvars:tag = [1, 2] (interpolation = "vertex")
        int[] primvars:tag:indices = [0, 1, 1, 0]
        uniform bool doubleSided = 1
    }
}
)";

BOOST_AUTO_TEST_SUITE(hydra_delegate)

/**
 * The first object of a description whose line starts with a prefix, as its line reads, or empty
 * when there is none. It finds an object named by a path OpenUSD makes up.
 **/
std::string nameIn(const std::string & description, const std::string & prefix) {
    std::size_t start = description.starts_with(prefix) ? 0 : description.find("\n" + prefix);
    if (start == std::string::npos) {
        return {};
    }
    start += description[start] == '\n' ? 1 : 0;
    return description.substr(start, description.find('\n', start) - start);
}

// a mesh of flat faces is a mesh with its primvars, by moya's names where moya names them, and an
// instance of the same name places it
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_described_with_its_primvars_test) {
    Host host(stageOf(kQuad), 4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/mesh\"") ==
        "mesh \"/World/mesh\"\n"
        "    Cs colour[1] = (1, 0, 0)\n"
        "    N normal[4] varying = (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1)\n"
        "    P point[4] = (0, 0, 0) (1, 0, 0) (1, 1, 0) (0, 1, 0)\n"
        "    id float[1] uniform = 7\n"
        "    indices integer[4] = 0 1 2 3\n"
        "    slot integer[0] =\n"
        "    st float2[4] facevarying = 0 0 1 0 1 1 0 1\n"
        "    tag float[4] vertex = 1 2 2 1\n"
        "    vertices integer[1] = 4\n");
    holds(described, "instance \"/World/mesh\"", "prototype handle = mesh \"/World/mesh\"");
    holds(described, "instance \"/World/mesh\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");
    holds(described, "instance \"/World/mesh\"", "doubleSided integer = 1");
}

/** The primvars a host's delegate logged that it left out, each as its line names it, sorted. **/
std::vector<std::string> leftOut(const Host & host) {
    const std::string lead = " has the primvar ";
    std::vector<std::string> names;
    std::istringstream lines(host.logged());
    for (std::string line; std::getline(lines, line);) {
        if (const std::size_t at = line.find(lead); at != std::string::npos) {
            const std::size_t start = at + lead.size();
            names.push_back(line.substr(start, line.find(',', start) - start));
        }
    }
    std::ranges::sort(names);
    return names;
}

/**
 * A primvar of no value is left out unlogged: one no layer authors, one declared with no value and
 * one whose value is blocked. An authored one moya cannot hold is logged.
 *
 * Covers the base: b8f18485d has readAll() pass over a name with no primvar under it. Checked by
 * taking that test out of readAll(), which logs the normals, velocities and accelerations of each
 * prim here and fails this case.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_primvar_of_no_value_is_left_out_unlogged_test) {
    Host host(stageOf(R"(def Mesh "mesh" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    float[] primvars:declared (interpolation = "vertex")
    float[] primvars:blocked = None (interpolation = "vertex")
    quatf[] primvars:unturned
    float[] primvars:unpaired (elementSize = 2)
    quatf[] primvars:turned = [(1, 0, 0, 0)]
    float[] primvars:paired = [1, 2] (elementSize = 2)
}
def Points "points" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
}
def BasisCurves "curves" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2]
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(!objectIn(described, "mesh \"/mesh\"").empty(), described);
    BOOST_TEST(leftOut(host) == (std::vector<std::string> { "paired", "turned" }), boost::test_tools::per_element());
}

// an instancer's primvar is logged only when it has a value. OpenUSD names the velocities, the
// accelerations and the angular velocities of every point instancer
BOOST_AUTO_TEST_CASE(hydra_an_instancers_primvar_of_no_value_is_left_out_unlogged_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kInstancer);
    {
        Host host(stage, 4, 2);
        const std::string described = host.describe();
        BOOST_TEST(!objectIn(described, "instance \"/PI[0]\"").empty(), described);
        BOOST_TEST(leftOut(host) == std::vector<std::string> {}, boost::test_tools::per_element());
    }

    stage->GetPrimAtPath(PXR_NS::SdfPath("/PI")).GetAttribute(PXR_NS::TfToken("velocities")).Set(PXR_NS::VtVec3fArray(3, PXR_NS::GfVec3f(1, 0, 0)));
    Host host(stage, 4, 2);
    host.describe();
    BOOST_TEST(leftOut(host) == std::vector<std::string> { "velocities" }, boost::test_tools::per_element());
}

// a primvar in moya's namespace that has no value sets nothing and is not logged. One that is not
// constant is
BOOST_AUTO_TEST_CASE(hydra_a_primvar_of_no_value_in_moyas_namespace_is_left_out_unlogged_test) {
    Host host(stageOf(R"(def Sphere "ball" {
    int primvars:moya:priority
    int primvars:moya:camera = None
    int[] primvars:moya:figure = [1] (interpolation = "uniform")
}
)"),
        4, 2);
    const std::string described = host.describe();
    holds(described, "instance \"/ball\"", "priority integer = 0");
    holds(described, "instance \"/ball\"", "camera integer = 1");
    holds(described, "instance \"/ball\"", "figure integer = 0");
    BOOST_TEST(leftOut(host) == std::vector<std::string> { "moya:figure" }, boost::test_tools::per_element());
}

// a mesh subdivided by USD's default scheme keeps its holes and its tags, a crease sharp by edge
// is a crease of each edge, and its normals are its limit surface's
BOOST_AUTO_TEST_CASE(hydra_a_subdivision_surface_keeps_its_tags_test) {
    Host host(stageOf(R"(def Mesh "surface" {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    int[] faceVertexCounts = [4, 4]
    int[] faceVertexIndices = [0, 1, 4, 3, 1, 2, 5, 4]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)]
    int[] creaseIndices = [0, 1, 2]
    int[] creaseLengths = [3]
    float[] creaseSharpnesses = [1, 2]
    int[] cornerIndices = [5]
    float[] cornerSharpnesses = [3]
    int[] holeIndices = [1]
    token interpolateBoundary = "edgeOnly"
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/surface\"") ==
        "subdivision \"/surface\"\n"
        "    P point[6] = (0, 0, 0) (1, 0, 0) (2, 0, 0) (0, 1, 0) (1, 1, 0) (2, 1, 0)\n"
        "    boundary string = \"edges\"\n"
        "    cornerSharpness float[1] = 3\n"
        "    corners integer[1] = 5\n"
        "    creaseLengths integer[2] = 2 2\n"
        "    creaseSharpness float[2] = 1 2\n"
        "    creases integer[4] = 0 1 1 2\n"
        "    displacementBound float = 0\n"
        "    holes integer[1] = 1\n"
        "    indices integer[8] = 0 1 4 3 1 2 5 4\n"
        "    scheme string = \"catmull-clark\"\n"
        "    slot integer[0] =\n"
        "    vertices integer[2] = 4 4\n");
    holds(described, "instance \"/surface\"", "prototype handle = subdivision \"/surface\"");
}

// a left-handed mesh's faces are turned round with their face-varying primvars, and the holes of a
// mesh of flat faces are left out with their uniform and face-varying primvars
BOOST_AUTO_TEST_CASE(hydra_a_left_handed_mesh_is_turned_round_test) {
    Host host(stageOf(R"(def Mesh "mesh" {
    uniform token subdivisionScheme = "none"
    uniform token orientation = "leftHanded"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [3, 3]
    int[] faceVertexIndices = [0, 1, 2, 0, 2, 3]
    int[] holeIndices = [0]
    float[] primvars:id = [7, 8] (interpolation = "uniform")
    float[] primvars:corner = [1, 2, 3, 4, 5, 6] (interpolation = "faceVarying")
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string mesh = "mesh \"/mesh\"";
    holds(described, mesh, "vertices integer[1] = 3");
    holds(described, mesh, "indices integer[3] = 3 2 0");
    holds(described, mesh, "id float[1] uniform = 8");
    holds(described, mesh, "corner float[3] facevarying = 6 5 4");
}

// a mesh is placed while it is visible and of a purpose the active settings prim includes, which
// are default and render unless it names others
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_placed_by_its_visibility_and_purpose_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Mesh "hidden" {
    token visibility = "invisible"
}
def Mesh "rendered" {
    uniform token purpose = "render"
}
def Mesh "proxy" {
    uniform token purpose = "proxy"
}
def RenderSettings "settings" {
    uniform token[] includedPurposes = ["default", "proxy"]
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    BOOST_TEST(!objectIn(described, "subdivision \"/hidden\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/hidden\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/rendered\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/proxy\"").empty(), described);

    host.choose("/settings", "");
    stage->GetPrimAtPath(PXR_NS::SdfPath("/hidden")).GetAttribute(PXR_NS::TfToken("visibility")).Set(PXR_NS::TfToken("inherited"));
    described = host.describe();
    BOOST_TEST(!objectIn(described, "instance \"/hidden\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/rendered\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/proxy\"").empty(), described);
}

// a mesh whose scheme changes is made again as the other kind, as is one that loses a primvar, and
// a mesh removed removes its geometry and its instance
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_made_again_when_its_kind_changes_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kQuad);
    Host host(stage, 4, 2);
    BOOST_TEST(!objectIn(host.describe(), "mesh \"/World/mesh\"").empty());

    PXR_NS::UsdPrim prim = stage->GetPrimAtPath(PXR_NS::SdfPath("/World/mesh"));
    prim.GetAttribute(PXR_NS::TfToken("subdivisionScheme")).Set(PXR_NS::TfToken("loop"));
    std::string described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/mesh\"").empty(), described);
    holds(described, "subdivision \"/World/mesh\"", "scheme string = \"loop\"");
    holds(described, "instance \"/World/mesh\"", "prototype handle = subdivision \"/World/mesh\"");

    prim.RemoveProperty(PXR_NS::TfToken("primvars:id"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/World/mesh\"").find(" id ") == std::string::npos, described);
    holds(described, "subdivision \"/World/mesh\"", "st float2[4] facevarying = 0 0 1 0 1 1 0 1");

    stage->RemovePrim(PXR_NS::SdfPath("/World"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/World/mesh\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/World/mesh\"").empty(), described);
}

// a pinned catmull-rom curve gains a phantom point at each end, its vertex primvars and widths
// extended alike, and with no normals is a tube
BOOST_AUTO_TEST_CASE(hydra_pinned_curves_gain_phantom_points_test) {
    Host host(stageOf(R"(def BasisCurves "pinned" {
    uniform token type = "cubic"
    uniform token basis = "catmullRom"
    uniform token wrap = "pinned"
    int[] curveVertexCounts = [3]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    float[] widths = [1, 2, 3] (interpolation = "vertex")
    float[] primvars:tag = [5, 6, 7] (interpolation = "vertex")
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "curves \"/pinned\"") ==
        "curves \"/pinned\"\n"
        "    P point[5] = (-1, 0, 0) (0, 0, 0) (1, 0, 0) (1, 1, 0) (1, 2, 0)\n"
        "    basis string = \"catmull-rom\"\n"
        "    constantWidth float = 1\n"
        "    profile string = \"round\"\n"
        "    tag float[5] vertex = 4 5 6 7 8\n"
        "    type string = \"cubic\"\n"
        "    vertices integer[1] = 5\n"
        "    width float[5] = 0 1 2 3 4\n"
        "    wrap string = \"nonperiodic\"\n");
    holds(described, "instance \"/pinned\"", "prototype handle = curves \"/pinned\"");
}

// each basis and wrap is moya's, a width for each curve is given to its vertices, and curves with
// normals are ribbons
BOOST_AUTO_TEST_CASE(hydra_curves_keep_their_basis_and_wrap_test) {
    Host host(stageOf(R"(def BasisCurves "spline" {
    uniform token type = "cubic"
    uniform token basis = "bspline"
    uniform token wrap = "periodic"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
    float[] widths = [0.5] (interpolation = "constant")
}
def BasisCurves "lines" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2, 3]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    float[] widths = [1, 2] (interpolation = "uniform")
}
def BasisCurves "bezier" {
    uniform token type = "cubic"
    uniform token basis = "bezier"
    uniform token wrap = "pinned"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string spline = "curves \"/spline\"";
    holds(described, spline, "basis string = \"b-spline\"");
    holds(described, spline, "wrap string = \"periodic\"");
    holds(described, spline, "constantWidth float = 0.5");
    holds(described, spline, "profile string = \"flat\"");
    holds(described, spline, "N normal[4] varying = (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1)");
    const std::string lines = "curves \"/lines\"";
    holds(described, lines, "type string = \"linear\"");
    holds(described, lines, "vertices integer[2] = 2 3");
    holds(described, lines, "width float[5] = 1 1 2 2 2");
    // pinning changes no bezier curve
    const std::string bezier = "curves \"/bezier\"";
    holds(described, bezier, "basis string = \"bezier\"");
    holds(described, bezier, "wrap string = \"nonperiodic\"");
    holds(described, bezier, "vertices integer[1] = 4");
}

// points are spheres of their widths, and a width taken away goes back to its fallback
BOOST_AUTO_TEST_CASE(hydra_points_are_spheres_of_their_widths_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Points "points" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths = [1, 2]
    color3f[] primvars:displayColor = [(1, 0, 0), (0, 1, 0)] (interpolation = "vertex")
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    BOOST_TEST(objectIn(described, "points \"/points\"") ==
        "points \"/points\"\n"
        "    Cs colour[2] vertex = (1, 0, 0) (0, 1, 0)\n"
        "    P point[2] = (0, 0, 0) (1, 0, 0)\n"
        "    constantWidth float = 1\n"
        "    profile string = \"round\"\n"
        "    width float[2] = 1 2\n");
    holds(described, "instance \"/points\"", "prototype handle = points \"/points\"");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/points")).RemoveProperty(PXR_NS::TfToken("widths"));
    described = host.describe();
    holds(described, "points \"/points\"", "width float[0] =");
}

// a sphere is a quadric. A cone and a cylinder are groups of a side and a disk at each end, along
// z, and a cylinder whose radii differ has a hyperboloid's side. Cubes and capsules are the meshes
// OpenUSD makes of them, a cube's bilinear and a capsule's smooth.
BOOST_AUTO_TEST_CASE(hydra_implicit_surfaces_are_quadrics_test) {
    Host host(stageOf(R"(def Sphere "sphere" {
    double radius = 2
}
def Cone "cone" {
    uniform token axis = "X"
    double height = 4
    double radius = 1
    color3f[] primvars:displayColor = [(1, 0, 0)]
}
def Cylinder "cylinder" {
    double height = 4
    double radius = 1
}
def Cylinder_1 "frustum" {
    double radiusTop = 2
    double radiusBottom = 1
}
def Cube "cube" {
}
def Capsule "capsule" {
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "sphere \"/sphere\"") ==
        "sphere \"/sphere\"\n"
        "    radius float = 2\n"
        "    thetamax float = 360\n"
        "    zmax float = 2\n"
        "    zmin float = -2\n");
    holds(described, "instance \"/sphere\"", "prototype handle = sphere \"/sphere\"");

    // the cone along x is turned onto z, its base at z = 0
    BOOST_TEST(!objectIn(described, "group \"/cone\"").empty(), described);
    holds(described, "instance \"/cone\"", "prototype handle = group \"/cone\"");
    holds(described, "instance \"/cone\"", "transform matrix = [0 1 0 0 0 0 1 0 1 0 0 0 -2 0 0 1]");
    holds(described, "cone \"/cone.side\"", "height float = 4");
    holds(described, "cone \"/cone.side\"", "Cs colour[1] = (1, 0, 0)");
    holds(described, "instance \"/cone.side\"", "group handle = group \"/cone\"");
    holds(described, "instance \"/cone.side\"", "prototype handle = cone \"/cone.side\"");
    holds(described, "disk \"/cone.bottom\"", "height float = 0");
    holds(described, "disk \"/cone.bottom\"", "Cs colour[1] = (1, 0, 0)");
    holds(described, "instance \"/cone.bottom\"", "transform matrix = [1 0 0 0 0 -1 0 0 0 0 -1 0 0 0 0 1]");

    holds(described, "cylinder \"/cylinder.side\"", "zmin float = -2");
    holds(described, "cylinder \"/cylinder.side\"", "zmax float = 2");
    holds(described, "disk \"/cylinder.top\"", "height float = 2");
    holds(described, "instance \"/cylinder.top\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
    holds(described, "disk \"/cylinder.bottom\"", "height float = 2");
    holds(described, "instance \"/cylinder.bottom\"", "transform matrix = [1 0 0 0 0 -1 0 0 0 0 -1 0 0 0 0 1]");

    holds(described, "hyperboloid \"/frustum.side\"", "point1 point = (1, 0, -1)");
    holds(described, "hyperboloid \"/frustum.side\"", "point2 point = (2, 0, 1)");
    holds(described, "disk \"/frustum.top\"", "radius float = 2");
    holds(described, "disk \"/frustum.bottom\"", "radius float = 1");

    holds(described, "subdivision \"/cube\"", "scheme string = \"bilinear\"");
    holds(described, "subdivision \"/cube\"", "vertices integer[6] = 4 4 4 4 4 4");
    holds(described, "subdivision \"/capsule\"", "scheme string = \"catmull-clark\"");
}

// a cylinder's top, a disk its group places, fills the view of a camera looking down on it
BOOST_AUTO_TEST_CASE(hydra_a_cylinder_is_closed_by_its_ends_test) {
    Host host(stageOf(R"(def Camera "camera" {
}
def Cylinder "cylinder" {
    double height = 2
    double radius = 100
    double3 xformOp:translate = (0, 0, -10)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
)"),
        8, 6);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
    }
}

// a point instancer places each prototype's group by its positions, orientations and scales,
// after its own transform, and each prim of a prototype lies in that group from its root
BOOST_AUTO_TEST_CASE(hydra_a_point_instancer_places_its_prototypes_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kInstancer);
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string sphereGroup = nameIn(described, "group \"/PI/Protos/A/ForInstancer");
    const std::string cubeGroup = nameIn(described, "group \"/PI/Protos/B/ForInstancer");
    BOOST_REQUIRE(sphereGroup.ends_with(".prototype\""));
    BOOST_REQUIRE(cubeGroup.ends_with(".prototype\""));
    holds(described, "instance \"/PI[0]\"", "prototype handle = " + sphereGroup);
    holds(described, "instance \"/PI[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 101 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "prototype handle = " + cubeGroup);
    holds(described, "instance \"/PI[1]\"", "transform matrix = [-2 0 0 0 0 -2 0 0 0 0 2 0 102 0 0 1]");
    holds(described, "instance \"/PI[2]\"", "prototype handle = " + sphereGroup);
    holds(described, "instance \"/PI[2]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 103 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "group handle = none");

    // a prototype's prims lie in its group by their transforms from its root, not the instancer's
    const std::string sphere = nameIn(described, "instance \"/PI/Protos/A/ForInstancer");
    holds(described, sphere, "group handle = " + sphereGroup);
    holds(described, sphere, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
    const std::string cube = nameIn(described, "instance \"/PI/Protos/B/ForInstancer");
    BOOST_TEST(cube.ends_with("/C\""), cube);
    holds(described, cube, "group handle = " + cubeGroup);
    holds(described, cube, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 7 9 1]");
    BOOST_TEST(objectIn(described, "instance \"/PI/Protos/A\"").empty(), described);

    // an edit to one position sets that instance, and the others keep theirs
    stage->GetPrimAtPath(PXR_NS::SdfPath("/PI"))
        .GetAttribute(PXR_NS::TfToken("positions"))
        .Set(PXR_NS::VtVec3fArray { PXR_NS::GfVec3f(1, 0, 0), PXR_NS::GfVec3f(2, 0, 0), PXR_NS::GfVec3f(4, 0, 0) });
    described = host.describe();
    holds(described, "instance \"/PI[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 101 0 0 1]");
    holds(described, "instance \"/PI[2]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 104 0 0 1]");

    // an invisible id places no instance, and an instancer removed takes its groups with it
    stage->GetPrimAtPath(PXR_NS::SdfPath("/PI")).GetAttribute(PXR_NS::TfToken("invisibleIds")).Set(PXR_NS::VtInt64Array { 0 });
    described = host.describe();
    BOOST_TEST(objectIn(described, "instance \"/PI[0]\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/PI[2]\"").empty(), described);
    stage->RemovePrim(PXR_NS::SdfPath("/PI"));
    described = host.describe();
    BOOST_TEST(described.find("instance \"/PI") == std::string::npos, described);
    BOOST_TEST(described.find("group \"/PI") == std::string::npos, described);
}

// native instances place their prototype's group by their own transforms, each named where it
// lies in the stage
BOOST_AUTO_TEST_CASE(hydra_native_instances_place_one_prototype_test) {
    const std::string described = Host(stageOf(R"(def Xform "Proto" {
    def Sphere "S" {
        double3 xformOp:translate = (0, 0, 5)
        uniform token[] xformOpOrder = ["xformOp:translate"]
    }
}
def Xform "one" (
    instanceable = true
    references = </Proto>
) {
    double3 xformOp:translate = (1, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def Xform "two" (
    instanceable = true
    references = </Proto>
) {
    double3 xformOp:translate = (2, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
)"),
        4, 2)
                                      .describe();
    const std::string prototype = nameIn(described, "group \"/UsdNiPropagatedPrototypes/");
    BOOST_REQUIRE(!prototype.empty());
    holds(described, "instance \"/one\"", "prototype handle = " + prototype);
    holds(described, "instance \"/one\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1]");
    holds(described, "instance \"/two\"", "prototype handle = " + prototype);
    holds(described, "instance \"/two\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");
    const std::string sphere = nameIn(described, "instance \"/UsdNiPropagatedPrototypes/");
    BOOST_TEST(sphere.ends_with("/S\""), sphere);
    holds(described, sphere, "group handle = " + prototype);
    holds(described, sphere, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
    // the prototype the instances reference renders once, as itself
    holds(described, "instance \"/Proto/S\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
}

// an instancer in another's prototype places its instances in that prototype's group, from its
// own transform there
BOOST_AUTO_TEST_CASE(hydra_instancers_nest_test) {
    const std::string described = Host(stageOf(R"(def Xform "World" {
    double3 xformOp:translate = (0, 0, 1000)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def PointInstancer "Outer" {
        rel prototypes = [</World/Outer/P/Inner>]
        int[] protoIndices = [0, 0]
        point3f[] positions = [(0, 10, 0), (0, 20, 0)]
        def Scope "P" {
            def PointInstancer "Inner" {
                double3 xformOp:translate = (0, 0, 3)
                uniform token[] xformOpOrder = ["xformOp:translate"]
                rel prototypes = [</World/Outer/P/Inner/Q/S>]
                int[] protoIndices = [0, 0]
                point3f[] positions = [(1, 0, 0), (2, 0, 0)]
                def Scope "Q" {
                    def Sphere "S" {
                    }
                }
            }
        }
    }
}
)"),
        4, 2)
                                      .describe();
    const std::string outer = nameIn(described, "group \"/World/Outer/P/Inner/ForInstancer");
    BOOST_REQUIRE(!outer.empty());
    holds(described, "instance \"/World/Outer[0]\"", "prototype handle = " + outer);
    holds(described, "instance \"/World/Outer[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 10 1000 1]");
    holds(described, "instance \"/World/Outer[1]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 20 1000 1]");

    // the inner instancer's instances lie in the outer prototype's group
    const std::string inner = nameIn(described, "instance \"/World/Outer/P/Inner/ForInstancer");
    BOOST_TEST(inner.ends_with("[0]\""), inner);
    holds(described, inner, "group handle = " + outer);
    holds(described, inner, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 3 1]");
    const std::string sphere = nameIn(described, "group \"/World/Outer/P/Inner/Q/S/ForInstancer");
    holds(described, inner, "prototype handle = " + sphere);
    BOOST_TEST(described.find("instance \"/World/Outer/P/Inner[") == std::string::npos, described);
}

// a constant primvar in moya's namespace sets moya's parameter of its name: the instance's when it
// has one, and otherwise the geometry's, in place of what the prim's schema gave. One that names a
// parameter the walk sets, one that moves, one of no parameter, one that is not constant, and a
// value the parameter does not take set nothing. An edit sets the parameter again, and a primvar
// taken away gives it back to the schema or the fallback
BOOST_AUTO_TEST_CASE(hydra_a_primvar_in_moyas_namespace_sets_its_parameter_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def BasisCurves "lock" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2]
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    string primvars:moya:profile = "flat"
    int primvars:moya:priority = 2
    bool primvars:moya:camera = 0
    int primvars:moya:figure = 7
    int primvars:moya:order = -3
    int primvars:moya:lightless = 1
}
def BasisCurves "wrong" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2]
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    string primvars:moya:profile = "square"
    int[] primvars:moya:priority = [1, 2] (
        interpolation = "vertex"
    )
}
def Sphere "ball" {
    double radius = 2
    float primvars:moya:radius = 5
    int primvars:moya:doubleSided = 1
    float primvars:moya:nothing = 1
    string primvars:moya:shadow = "off"
}
def Mesh "flat" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    float primvars:moya:displacementBound = 1
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "curves \"/lock\"", "profile string = \"flat\"");
    holds(described, "instance \"/lock\"", "priority integer = 2");
    holds(described, "instance \"/lock\"", "camera integer = 0");
    holds(described, "instance \"/lock\"", "figure integer = 7");
    holds(described, "instance \"/lock\"", "order integer = -3");
    holds(described, "instance \"/lock\"", "lightless integer = 1");
    holds(described, "curves \"/wrong\"", "profile string = \"round\"");
    holds(described, "instance \"/wrong\"", "priority integer = 0");
    holds(described, "sphere \"/ball\"", "radius float = 2");
    holds(described, "instance \"/ball\"", "doubleSided integer = 0");
    holds(described, "instance \"/ball\"", "shadow integer = 1");
    BOOST_TEST(objectIn(described, "mesh \"/flat\"").find("displacementBound") == std::string::npos, described);
    // none is a primvar of the geometry
    for (const char * const object : { "curves \"/lock\"", "curves \"/wrong\"", "sphere \"/ball\"", "mesh \"/flat\"" }) {
        BOOST_TEST(objectIn(described, object).find("moya:") == std::string::npos, described);
    }

    PXR_NS::UsdPrim lock = stage->GetPrimAtPath(PXR_NS::SdfPath("/lock"));
    lock.GetAttribute(PXR_NS::TfToken("primvars:moya:priority")).Set(3);
    described = host.describe();
    holds(described, "instance \"/lock\"", "priority integer = 3");
    lock.RemoveProperty(PXR_NS::TfToken("primvars:moya:priority"));
    lock.RemoveProperty(PXR_NS::TfToken("primvars:moya:profile"));
    described = host.describe();
    holds(described, "instance \"/lock\"", "priority integer = 0");
    holds(described, "instance \"/lock\"", "camera integer = 0");
    holds(described, "curves \"/lock\"", "profile string = \"round\"");
}

// a mesh filling the camera's view covers every pixel, and with no light gives none
BOOST_AUTO_TEST_CASE(hydra_a_mesh_covers_the_picture_test) {
    Host host(stageOf(R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
)"),
        8, 6);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
