/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/stages/Stages.h>

#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::stages::holdEach;
using v3d::moya::tracing::stages::raytraceStages;
using v3d::moya::tracing::stages::referenceStages;

/**
 * The raytrace scenes in USD: an orthographic camera, a background, and RI's constant, matte,
 * shinymetal and glass surfaces. They hold a surface read from a document on the shader search
 * path, and RI's ambient light, a dome that casts no shadow and that the camera does not see.
 *
 * Fails before the change: the camera saw the ambient light's dome, since UsdLux has no term for
 * hiding it and the delegate read no light input in moya's namespace. The checked floor shaded as
 * matte, since only an RI node read its shader's document.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_raytrace_scenes_agree_with_their_rib_files_test) {
    holdEach(raytraceStages());
}

/**
 * The reference scenes in USD: an area light, a bump, a displacement, depth of field, motion over
 * the shutter, opacity, varying normals, a background, the specification's cube and a texture.
 *
 * Passes before the change: the stages are the fixtures the change adds, and the delegate has read
 * everything they use since earlier steps. The case holds what it reads to what the RIB client
 * reads from the same scenes. The glass scene fails with its translucent quad named to sort before
 * the plane, since the quad then takes another instance's index and keeps other hits.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_reference_scenes_agree_with_their_rib_files_test) {
    holdEach(referenceStages());
}

};  // namespace

namespace v3d::moya::tracing::stages {

/** The raytrace scenes. **/
const std::vector<Stage> & raytraceStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "raytrace-lit-quad",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/quad", "Polygon 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "raytrace-spheres",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/metal", "Sphere 1" }, { "/glass", "Sphere 2" }, { "/Looks/checked", "checked" }, { "/Looks/matte", "matte" },
                { "/Looks/shinymetal", "shinymetal" }, { "/Looks/glass", "glass" }, { "/Looks/checked/surface", "checked" },
                { "/Looks/matte/surface", "matte" }, { "/Looks/shinymetal/surface", "shinymetal" }, { "/Looks/glass/surface", "glass" } } },
        Stage { .name = "raytrace-triangle",
            .names = { { "/camera", "camera" }, { "/triangle", "Polygon 1" }, { "/Looks/constant", "constant" },
                { "/Looks/constant/surface", "constant" } } },
    };
    return stages;
}

/** The reference scenes, the specification's cube and the textured quad. **/
const std::vector<Stage> & referenceStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "reference-area",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "meshLight \"/light\"", "light 1" }, { "/light", "Polygon 1" },
                { "/wall", "Polygon 2" }, { "/box/near", "Polygon 3" }, { "/box/far", "Polygon 4" }, { "/box/left", "Polygon 5" }, { "/box/right", "Polygon 6" },
                { "/box/top", "Polygon 7" }, { "/box/bottom", "Polygon 8" }, { "/Looks/constant", "constant" }, { "/Looks/constant/surface", "constant" },
                { "/Looks/wall", "matte" }, { "/Looks/wall/surface", "matte" }, { "/Looks/box", "matte 2" }, { "/Looks/box/surface", "matte 2" } } },
        Stage { .name = "reference-bump",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "Polygon 1" }, { "/Looks/bumpy", "bumpy" },
                { "/Looks/bumpy/surface", "bumpy" } } },
        Stage { .name = "reference-displaced",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "SubdivisionMesh 1" },
                { "/Looks/rippled", "material" }, { "/Looks/rippled/where", "where" }, { "/Looks/rippled/x", "x" }, { "/Looks/rippled/phase", "phase" },
                { "/Looks/rippled/wave", "wave" }, { "/Looks/rippled/ripple", "ripple" }, { "/Looks/rippled/lift", "lift" },
                { "/Looks/rippled/lifted", "lifted" }, { "/Looks/rippled/plain", "plain" }, { "/Looks/rippled/x.in", "where to in of x" },
                { "/Looks/rippled/phase.in1", "x to in1 of phase" }, { "/Looks/rippled/wave.in", "phase to in of wave" },
                { "/Looks/rippled/ripple.in1", "wave to in1 of ripple" }, { "/Looks/rippled/lift.in1", "ripple to in1 of lift" },
                { "/Looks/rippled/lifted.displacement", "lift to displacement of lifted" } } },
        Stage { .name = "reference-focus",
            .names = { { "/camera", "camera" }, { "/near", "Polygon 1" }, { "/far", "Polygon 2" }, { "/Looks/red", "constant" },
                { "/Looks/red/surface", "constant" }, { "/Looks/blue", "constant 2" }, { "/Looks/blue/surface", "constant 2" } } },
        Stage { .name = "reference-glass",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "Polygon 1" }, { "/veil", "Polygon 2" },
                { "/Looks/checked", "checked" }, { "/Looks/checked/surface", "checked" }, { "/Looks/tinted", "constant" },
                { "/Looks/tinted/surface", "constant" } } },
        Stage { .name = "reference-motion",
            .names = { { "/camera", "camera" }, { "/slide", "Polygon 1" }, { "/turn", "Polygon 2" }, { "/Looks/yellow", "constant" },
                { "/Looks/yellow/surface", "constant" }, { "/Looks/blue", "constant 2" }, { "/Looks/blue/surface", "constant 2" } } },
        Stage { .name = "reference-polygon",
            .names = { { "/camera", "camera" }, { "/quad", "Polygon 1" }, { "/Looks/constant", "constant" }, { "/Looks/constant/surface", "constant" } } },
        Stage { .name = "reference-shaded",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/left", "Polygon 1" }, { "/right", "Polygon 2" },
                { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" }, { "/Looks/plastic", "plastic" }, { "/Looks/plastic/surface", "plastic" } } },
        Stage { .name = "reference-shadow",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/floor", "Polygon 1" },
                { "/panel", "Polygon 2" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" }, { "/Looks/plastic", "plastic" },
                { "/Looks/plastic/surface", "plastic" } } },
        Stage { .name = "spec-cube",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/unitcube/far", "unitcube" }, { "/unitcube/right", "unitcube 2" },
                { "/unitcube/near", "unitcube 3" }, { "/unitcube/left", "unitcube 4" }, { "/unitcube/bottom", "unitcube 5" },
                { "/unitcube/top", "unitcube 6" }, { "/Looks/defaultsurface", "defaultsurface" }, { "/Looks/defaultsurface/surface", "defaultsurface" } } },
        Stage { .name = "textured",
            .names = { { "/camera", "camera" }, { "/ambient", "light 1" }, { "/quad", "Polygon 1" }, { "/Looks/paintedplastic", "paintedplastic" },
                { "/Looks/paintedplastic/surface", "paintedplastic" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"paintedplastic\" texturename", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
    };
    return stages;
}

};  // namespace v3d::moya::tracing::stages
