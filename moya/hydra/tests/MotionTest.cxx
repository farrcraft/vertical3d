/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <string>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::stageOf;

/**
 * A quad and a distant light under an Xform that moves two units along x from frame 0 to frame 1.
 * A camera's shutter is open from 0 to 1, and settings turn motion blur off.
 **/
const char * const kMoving = R"(def Xform "Mover" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (2, 0, 0) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "quad" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
    }
    def DistantLight "sun" {
    }
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
def RenderSettings "still" {
    rel camera = </camera>
    uniform bool disableMotionBlur = 1
}
)";

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// a transformation is sampled over the camera's shutter at the times the stage gives, in frames
// from the frame, and holds the frame's alone with no camera or with motion blur turned off
BOOST_AUTO_TEST_CASE(hydra_a_moving_transformation_is_sampled_over_the_shutter_test) {
    Host host(stageOf(kMoving), 4, 2);
    host.at(0.0);
    std::string described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");

    host.choose("", "/camera");
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");
    holds(described, "distantLight \"/Mover/sun\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");

    // half a frame on, the shutter is sampled at its ends and at the stage's sample between them
    host.at(0.5);
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"",
        "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1] @ 0.5 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");

    host.at(0.0);
    host.choose("/still", "");
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
    holds(described, "distantLight \"/Mover/sun\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
}

// a mesh's points and a point cloud's widths are sampled over the shutter. Points that do not
// move hold one value, and points whose number changes hold the frame's alone
BOOST_AUTO_TEST_CASE(hydra_deforming_geometry_is_sampled_over_the_shutter_test) {
    Host host(stageOf(R"(def Mesh "sheet" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 0), (1, 0, 0), (1, 1, 0)], 1: [(0, 0, 1), (1, 0, 1), (1, 1, 1)] }
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Points "dots" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths.timeSamples = { 0: [1, 2], 1: [3, 4] }
}
def Mesh "growing" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 0), (1, 0, 0), (1, 1, 0)], 1: [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)] }
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "mesh \"/sheet\"", "P point[3] @ 0 = (0, 0, 0) (1, 0, 0) (1, 1, 0) @ 1 = (0, 0, 1) (1, 0, 1) (1, 1, 1)");
    holds(described, "points \"/dots\"", "P point[2] = (0, 0, 0) (1, 0, 0)");
    holds(described, "points \"/dots\"", "width float[2] @ 0 = 1 2 @ 1 = 3 4");
    holds(described, "mesh \"/growing\"", "P point[3] = (0, 0, 0) (1, 0, 0) (1, 1, 0)");
}

// a point instancer's instances move as its positions do, and by its velocities, which move an
// instance in a second as far as they say: here a frame's way in a twenty-fourth
BOOST_AUTO_TEST_CASE(hydra_a_moving_instancer_is_sampled_over_the_shutter_test) {
    Host host(stageOf(R"(def PointInstancer "PI" {
    rel prototypes = [</PI/Protos/A>]
    int[] protoIndices = [0, 0]
    point3f[] positions.timeSamples = { 0: [(0, 0, 0), (5, 0, 0)], 1: [(1, 0, 0), (5, 0, 0)] }
    def Scope "Protos" {
        def Sphere "A" {
        }
    }
}
def PointInstancer "Fast" {
    rel prototypes = [</Fast/Protos/A>]
    int[] protoIndices = [0]
    point3f[] positions.timeSamples = { 0: [(0, 0, 0)] }
    vector3f[] velocities.timeSamples = { 0: [(24, 0, 0)] }
    def Scope "Protos" {
        def Sphere "A" {
        }
    }
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 0.5
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "instance \"/PI[0]\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 5 0 0 1]");
    holds(described, "instance \"/Fast[0]\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 0.5 = [1 0 0 0 0 1 0 0 0 0 1 0 0.5 0 0 1]");
}

// a camera moves over its own shutter, looking down +z at each time
BOOST_AUTO_TEST_CASE(hydra_a_moving_camera_is_sampled_over_its_shutter_test) {
    Host host(stageOf(R"(def Camera "camera" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (0, 0, 4) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    double shutter:open = 0
    double shutter:close = 1
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "camera \"/camera\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 -1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 -1 0 0 0 4 1]");
    holds(described, "camera \"/camera\"", "shutter float[2] = 0 1");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
