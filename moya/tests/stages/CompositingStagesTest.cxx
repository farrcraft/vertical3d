/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/stages/Stages.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::stages::compositingStages;
using v3d::moya::tracing::stages::holdEach;

/**
 * The compositing scenes in USD: render products of channels of the first hit by every combine,
 * light path expressions, light groups, Cryptomatte layers, a deep file, and a denoised beauty.
 * A stage's object IDs hash its prims' paths, so the case reads each ID as the RIB file names its
 * object.
 *
 * Fails before the change: the deep scene's card kept other hits in the stage than in the RIB
 * file. Whether a ray keeps a hit on a translucent surface was hashed from the instance's index
 * among every object its scene made, and the two scenes make their objects in different orders.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_compositing_scenes_agree_with_their_rib_files_test) {
    holdEach(compositingStages());
}

};  // namespace

namespace v3d::moya::tracing::stages {

/**
 * The compositing scenes. Each product is written in floats, where RIB's display writes halves
 * unless it holds a Cryptomatte layer, so that the case reads back what the film held.
 **/
const std::vector<Stage> & compositingStages() {
    static const std::string kFloats = "the stage writes its product in floats, which the case reads back, where RIB's display writes halves";
    static const std::vector<Stage> stages {
        Stage { .name = "compositing-hits",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/panel", "light panel" }, { "/room/floor", "Polygon 1" }, { "/room/wall", "Polygon 2" },
                { "/spheres/left", "Sphere 1" }, { "/spheres/right", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/mirror", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/mirror/surface", "mirror" },
                { "/Looks/glass/surface", "glass" }, { "/Render/hits", "compositing-hits.exr" } },
            .differences = { { "output \"compositing-hits.exr\" precision", kFloats } } },
        Stage { .name = "compositing-lpe",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/panel", "light panel" }, { "/room/floor", "Polygon 1" }, { "/room/wall", "Polygon 2" },
                { "/spheres/left", "Sphere 1" }, { "/spheres/right", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/mirror", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/mirror/surface", "mirror" },
                { "/Looks/glass/surface", "glass" }, { "/Render/lpe", "compositing-lpe.exr" } },
            .differences = { { "output \"compositing-lpe.exr\" precision", kFloats } } },
        Stage { .name = "compositing-groups",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/warm", "light warm" }, { "/cool", "light cool" }, { "/floor", "Polygon 1" },
                { "/wall", "Polygon 2" }, { "/ball", "Sphere 1" }, { "/Looks/floor", "material" }, { "/Looks/grey", "material 2" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/grey/surface", "grey" }, { "/Render/groups", "compositing-groups.exr" } },
            .differences = { { "output \"compositing-groups.exr\" precision", kFloats } } },
        Stage { .name = "compositing-crypto",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor/ground", "floor" }, { "/floor/wall", "floor 2" }, { "/left", "left" },
                { "/right", "right" }, { "/front", "front" }, { "/Looks/floor", "material" }, { "/Looks/red", "material 2" }, { "/Looks/blue", "material 3" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/red/surface", "red" }, { "/Looks/blue/surface", "blue" },
                { "/Render/beauty", "compositing-crypto.exr" }, { "/Render/objects", "compositing-crypto-objects.exr" },
                { "/Render/materials", "compositing-crypto-materials.exr" } },
            .differences = { { "output \"compositing-crypto.exr\" precision", kFloats } } },
        Stage { .name = "compositing-deep",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/backdrop", "wall" }, { "/pane", "pane" }, { "/veil", "card" },
                { "/Looks/grey", "material" }, { "/Looks/glass", "material 2" }, { "/Looks/red", "material 3" }, { "/Looks/grey/surface", "grey" },
                { "/Looks/glass/surface", "glass" }, { "/Looks/red/surface", "red" }, { "/Render/flat", "compositing-deep.exr" },
                { "/Render/deep", "compositing-deep-samples.exr" } },
            .differences = { { "output \"compositing-deep.exr\" precision", kFloats }, { "output \"compositing-deep-samples.exr\" precision", kFloats } } },
        Stage { .name = "compositing-denoise",
            .names = { { "/camera", "camera" }, { "/panel", "light panel" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" }, { "/ball", "Sphere 1" },
                { "/Looks/floor", "material" }, { "/Looks/grey", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/grey/surface", "grey" },
                { "/Render/denoise", "compositing-denoise.exr" } },
            .differences = { { "output \"compositing-denoise.exr\" precision", kFloats } } },
    };
    return stages;
}

};  // namespace v3d::moya::tracing::stages
