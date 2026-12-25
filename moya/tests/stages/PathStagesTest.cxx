/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/stages/Stages.h>

#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::stages::causticsStages;
using v3d::moya::tracing::stages::guidingStages;
using v3d::moya::tracing::stages::holdEach;
using v3d::moya::tracing::stages::pathsStages;

/**
 * The caustics scenes in USD: guiding and manifold next event estimation turned on by the settings
 * prim, casters marked, a sun of an angle, rippled water whose normals the mesh gives, and
 * dispersive materials. USD has no term for a caster, so the glass and the water say
 * `primvars:moya:caster`.
 *
 * Fails before the change: the RIB client read neither the options nor the caster, so only the
 * stage turned guiding and walks on and marked the glass. The delegate already read both, as it
 * reads every setting and primvar in moya's namespace.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_caustics_scenes_agree_with_their_rib_files_test) {
    holdEach(causticsStages());
}

/**
 * The guiding scenes in USD: a closed room lit through a gap, guided by the settings prim.
 *
 * Passes before the change: the stage is a fixture the change adds, and the delegate has read
 * everything it uses since earlier steps.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_guiding_scenes_agree_with_their_rib_files_test) {
    holdEach(guidingStages());
}

/**
 * The paths scenes in USD: RI's matte surface under a dome, RI's standard lights, UsdLux's lights
 * of every shape, an IES profile, light linking and mesh lights. Three hold a figure of parts in
 * one plane, one of them with blended parts and one whose parts light nothing.
 *
 * Passes before the change: the delegate has read every light the scenes use since it first read
 * lights, and reads every primvar in moya's namespace. The case holds what it reads to what the
 * RIB client reads from the same scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_paths_scenes_agree_with_their_rib_files_test) {
    holdEach(pathsStages());
}

};  // namespace

namespace v3d::moya::tracing::stages {

/** The caustics scenes. **/
const std::vector<Stage> & causticsStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "caustics-ball",
            .names = { { "/camera", "camera" }, { "/point", "light 1" }, { "/sun", "light 2" }, { "/panel", "light panel" }, { "/floor", "Polygon 1" },
                { "/glass", "glass" }, { "/crystal", "crystal" }, { "/Looks/floor", "material" }, { "/Looks/glass", "material 2" },
                { "/Looks/crystal", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/crystal/surface", "crystal" } } },
        Stage { .name = "caustics-pool",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light sun" }, { "/floor", "Polygon 1" }, { "/back", "Polygon 2" },
                { "/front", "Polygon 3" }, { "/left", "Polygon 4" }, { "/right", "Polygon 5" }, { "/water", "water" }, { "/Looks/tiles", "material" },
                { "/Looks/water", "material 2" }, { "/Looks/tiles/surface", "tiles" }, { "/Looks/water/surface", "water" } } },
        Stage { .name = "caustics-prism",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/lamp", "light lamp" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/prism", "prism" }, { "/Looks/floor", "material" }, { "/Looks/crystal", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/crystal/surface", "crystal" } } },
    };
    return stages;
}

/** The guiding scenes. **/
const std::vector<Stage> & guidingStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "guiding-room",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/back", "Polygon 1" }, { "/ceilingBack", "Polygon 2" },
                { "/ceilingFront", "Polygon 3" }, { "/ceilingLeft", "Polygon 4" }, { "/ceilingRight", "Polygon 5" }, { "/floor", "Polygon 6" },
                { "/front", "Polygon 7" }, { "/left", "Polygon 8" }, { "/right", "Polygon 9" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
    };
    return stages;
}

/** The paths scenes. **/
const std::vector<Stage> & pathsStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "paths-blend",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/backdrop", "floor" },
                { "/part1", "shade" }, { "/part2", "glow" }, { "/part3", "body" }, { "/part4", "shine" }, { "/part5", "veil" },
                { "/roller", "ball" }, { "/sheet", "pane" }, { "/Looks/grey", "material" }, { "/Looks/grey/surface", "grey" },
                { "/Looks/shade", "material 2" }, { "/Looks/shade/surface", "shade" }, { "/Looks/glow", "material 3" },
                { "/Looks/glow/surface", "glow" }, { "/Looks/body", "material 4" }, { "/Looks/body/surface", "body" },
                { "/Looks/shine", "material 5" }, { "/Looks/shine/surface", "shine" }, { "/Looks/veil", "material 6" },
                { "/Looks/veil/surface", "veil_surface" }, { "/Looks/veil/sum", "veil_sum" }, { "/Looks/veil/matte", "veil_matte" },
                { "/Looks/veil/clear", "veil_clear" }, { "/Looks/veil/sum.in1", "veil_matte to in1 of veil_sum" },
                { "/Looks/veil/sum.in2", "veil_clear to in2 of veil_sum" },
                { "/Looks/veil/surface.bsdf", "veil_sum to bsdf of veil_surface" }, { "/Looks/pane", "material 7" }, { "/Looks/pane/surface", "pane" } } },
        Stage { .name = "paths-lightless",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/backdrop", "floor" }, { "/part1", "body" }, { "/part2", "glow" },
                { "/part3", "arm" }, { "/roller", "ball" }, { "/wall", "mirror" }, { "/Looks/shiny", "material" },
                { "/Looks/shiny/surface", "shiny" }, { "/Looks/body", "material 2" }, { "/Looks/body/surface", "body" },
                { "/Looks/glow", "material 3" }, { "/Looks/glow/surface", "glow" }, { "/Looks/arm", "material 4" },
                { "/Looks/arm/surface", "arm" }, { "/Looks/grey", "material 5" }, { "/Looks/grey/surface", "grey" },
                { "/Looks/silver", "material 6" }, { "/Looks/silver/surface", "silver" } } },
        Stage { .name = "paths-figure",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/backdrop", "floor" },
                { "/part1", "scarf" }, { "/part2", "head" }, { "/part3", "body" }, { "/part4", "arm" }, { "/part5", "cape" },
                { "/roller", "ball" }, { "/Looks/grey", "material" }, { "/Looks/grey/surface", "grey" },
                { "/Looks/scarf", "material 2" }, { "/Looks/scarf/surface", "scarf" }, { "/Looks/head", "material 3" },
                { "/Looks/head/surface", "head" }, { "/Looks/body", "material 4" }, { "/Looks/body/surface", "body" },
                { "/Looks/arm", "material 5" }, { "/Looks/arm/surface", "arm" }, { "/Looks/cape", "material 6" },
                { "/Looks/cape/surface", "cape" } } },
        Stage { .name = "paths-furnace",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sphere", "Sphere 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-ies",
            .names = { { "/camera", "camera" }, { "/lamp", "light lamp" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } },
            .differences = { { "sphereLight \"light lamp\" iesFile", "USD resolves the profile's path against its layer, and RIB names the file as it is given" } } },
        Stage { .name = "paths-linked",
            .names = { { "/camera", "camera" }, { "/warm", "light warm" }, { "/cool", "light cool" }, { "/floor", "Polygon 1" }, { "/left", "Sphere 1" },
                { "/right", "Sphere 2" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-mesh",
            .names = { { "/camera", "camera" }, { "meshLight \"/glow\"", "light glow" }, { "meshLight \"/area\"", "light 1" }, { "/glow", "Polygon 1" },
                { "/area", "Polygon 2" }, { "/floor", "Polygon 3" }, { "/ball", "Sphere 1" }, { "/Looks/defaultsurface", "defaultsurface" },
                { "/Looks/defaultsurface/surface", "defaultsurface" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-room",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor", "Polygon 1" }, { "/back", "Polygon 2" }, { "/left", "Polygon 3" },
                { "/right", "Polygon 4" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-shapes",
            .names = { { "/camera", "camera" }, { "/rect", "light rect" }, { "/disk", "light disk" }, { "/sphere", "light sphere" },
                { "/cylinder", "light cylinder" }, { "/floor", "Polygon 1" }, { "/ball", "Sphere 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-standard",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/spot", "light 3" }, { "/floor", "Polygon 1" },
                { "/sphere", "Sphere 1" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
    };
    return stages;
}

};  // namespace v3d::moya::tracing::stages
