/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/gf/range2f.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>

#include <string>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::objectIn;
using hosted::stageOf;

/**
 * A camera under a moved Xform: an aperture of 40 by 20 moved 4 across, a focal length of 20, and
 * a shutter from -0.25 to 0.25. Hydra gives apertures and the focal length in tenths.
 **/
const char * const kCamera = R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Camera "camera" {
        float horizontalAperture = 40
        float verticalAperture = 20
        float horizontalApertureOffset = 4
        float focalLength = 20
        float fStop = 2.8
        float focusDistance = 400
        float2 clippingRange = (0.5, 500)
        double shutter:open = -0.25
        double shutter:close = 0.25
    }
}
)";

BOOST_AUTO_TEST_SUITE(hydra_delegate)

/** A framing of the whole of a resolution, with a pixel aspect. **/
PXR_NS::CameraUtilFraming whole(int width, int height, float pixelAspect = 1.0F) {
    return { PXR_NS::GfRange2f(PXR_NS::GfVec2f(0.0F), PXR_NS::GfVec2f(static_cast<float>(width), static_cast<float>(height))),
        PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), width, height), pixelAspect };
}

// a perspective camera's screen is its aperture at a distance of one, and it looks down +z
BOOST_AUTO_TEST_CASE(hydra_a_perspective_camera_is_described_test) {
    Host host(stageOf(kCamera), 4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "camera \"/World/camera\"") ==
        "camera \"/World/camera\"\n"
        "    far float = 500\n"
        "    focalDistance float = 400\n"
        "    focalLength float = 2\n"
        "    fov float = 90\n"
        "    fstop float = 2.8\n"
        "    near float = 0.5\n"
        "    projection string = \"perspective\"\n"
        "    screen float[4] = -0.8 1.2 -0.5 0.5\n"
        "    shutter float[2] = -0.25 0.25\n"
        "    transform matrix = [1 0 0 0 0 1 0 0 0 0 -1 0 1 2 3 1]\n");
    holds(described, "options \"options\"", "camera handle = camera \"/World/camera\"");
    holds(described, "options \"options\"", "resolution integer[2] = 400 200");
}

// an orthographic camera's screen is its aperture in the stage's unit, conformed to the frame by
// the pass's policy, which fits the aperture inside it unless the pass names another
BOOST_AUTO_TEST_CASE(hydra_an_orthographic_camera_is_conformed_to_the_frame_test) {
    Host host(stageOf(R"(def Camera "camera" {
    token projection = "orthographic"
    float horizontalAperture = 40
    float verticalAperture = 20
}
)"),
        4, 4);
    host.choose("", "/camera");
    host.frame(whole(200, 200));
    std::string described = host.describe();
    holds(described, "camera \"/camera\"", "projection string = \"orthographic\"");
    holds(described, "camera \"/camera\"", "screen float[4] = -2 2 -2 2");

    host.frame(whole(200, 200), PXR_NS::CameraUtilCrop);
    described = host.describe();
    holds(described, "camera \"/camera\"", "screen float[4] = -1 1 -1 1");
}

// the settings prim turns depth of field into a pinhole and motion blur into a shutter of no length
BOOST_AUTO_TEST_CASE(hydra_settings_turn_off_depth_of_field_and_motion_blur_test) {
    Host host(stageOf(std::string(kCamera) + R"(def RenderSettings "still" {
    rel camera = </World/camera>
    uniform bool disableDepthOfField = 1
    uniform bool disableMotionBlur = 1
}
)"),
        4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    std::string described = host.describe();
    holds(described, "camera \"/World/camera\"", "fstop float = 2.8");
    holds(described, "camera \"/World/camera\"", "shutter float[2] = -0.25 0.25");

    host.choose("/still", "");
    described = host.describe();
    holds(described, "camera \"/World/camera\"", "fstop float = inf");
    holds(described, "camera \"/World/camera\"", "shutter float[2] = -0.25 -0.25");
}

// the active settings prim gives the options its camera and its moya: settings, the pass its size
// and crop, the scene globals the frame, and its first product the policy a camera is conformed by
BOOST_AUTO_TEST_CASE(hydra_a_settings_prim_gives_the_options_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kCamera) + R"(def RenderSettings "settings" {
    rel camera = </World/camera>
    rel products = </product>
    int moya:samples = 64
    token moya:filter = "box"
    int moya:resolution = 3
    int moya:unknown = 3
    float moya:maxDepth = 2.5
}
def RenderProduct "product" {
    uniform token aspectRatioConformPolicy = "cropAperture"
}
)");
    Host host(stage, 4, 4);
    host.choose("/settings", "");
    host.at(7.0);
    host.frame(PXR_NS::CameraUtilFraming(PXR_NS::GfRange2f(PXR_NS::GfVec2f(0.0F), PXR_NS::GfVec2f(400.0F)),
        PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), 200, 400)));
    std::string described = host.describe();
    const std::string options = "options \"options\"";
    holds(described, options, "camera handle = camera \"/World/camera\"");
    holds(described, options, "frame integer = 7");
    holds(described, options, "resolution integer[2] = 400 400");
    holds(described, options, "crop float[4] = 0 0.5 0 1");
    holds(described, options, "samples integer = 64");
    holds(described, options, "filter string = \"box\"");
    // a setting the options do not declare, one the pass gives, and a value of the wrong type
    // change nothing
    holds(described, options, "maxDepth integer = 12");
    BOOST_TEST(described.find("unknown") == std::string::npos);
    // the aperture is twice as wide as the frame, and the product crops it
    holds(described, "camera \"/World/camera\"", "screen float[4] = -0.3 0.7 -0.5 0.5");

    // a wider pixel makes the frame the aperture's aspect, so nothing is cropped
    host.frame(whole(200, 200, 2.0F));
    described = host.describe();
    holds(described, options, "pixelAspect float = 2");
    holds(described, "camera \"/World/camera\"", "screen float[4] = -0.8 1.2 -0.5 0.5");

    // a setting no longer given goes back to its fallback
    stage->GetPrimAtPath(PXR_NS::SdfPath("/settings")).RemoveProperty(PXR_NS::TfToken("moya:samples"));
    described = host.describe();
    holds(described, options, "samples integer = 4");
}

// a camera removed from the stage removes its object, and the options look through none
BOOST_AUTO_TEST_CASE(hydra_a_camera_removed_is_removed_from_the_scene_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kCamera);
    Host host(stage, 4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    BOOST_TEST(!objectIn(host.describe(), "camera \"/World/camera\"").empty());

    stage->RemovePrim(PXR_NS::SdfPath("/World"));
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "camera \"/World/camera\"").empty(), described);
    holds(described, "options \"options\"", "camera handle = none");
}

// the camera a pass looks through is the options' camera, before the primary camera
BOOST_AUTO_TEST_CASE(hydra_the_pass_camera_is_the_options_camera_test) {
    Host host(stageOf(R"(def Camera "primary" {
}
def Camera "passes" {
}
)"),
        4, 4);
    host.choose("", "/primary");
    holds(host.describe(), "options \"options\"", "camera handle = camera \"/primary\"");
    host.look("/passes");
    holds(host.describe(), "options \"options\"", "camera handle = camera \"/passes\"");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
