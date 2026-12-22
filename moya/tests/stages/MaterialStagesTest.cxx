/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/stages/Stages.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::stages::holdEach;
using v3d::moya::tracing::stages::materialsStages;
using v3d::moya::tracing::stages::volumesStages;

/**
 * The materials scenes in USD: OpenPBR surfaces, MaterialX networks, a displacement terminal, a
 * mesh whose faces take two materials, and OSL shaders named by their files.
 *
 * Fails before the change: the delegate left out a node that names its OSL file by its source
 * asset, so materials-osl's stage held neither OSL shader, nor the connection from its pattern.
 * The case holds what the delegate reads to what the RIB client reads from the same scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_materials_scenes_agree_with_their_rib_files_test) {
    holdEach(materialsStages());
}

/**
 * The volume scenes in USD: media bounded by spheres, OpenVDB grids Blender simulated and a
 * network that reads them, a medium inside glass, scattering below a surface, and a lock of hair.
 * USD has no term for the liquid's priority over the glass, nor for RI's curves facing the ray, so
 * the liquid says `primvars:moya:priority` and the lock `primvars:moya:profile`.
 *
 * Fails before the change: the delegate read neither primvar, so the liquid took no priority and
 * the lock was round.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_volume_scenes_agree_with_their_rib_files_test) {
    holdEach(volumesStages());
}

};  // namespace

namespace v3d::moya::tracing::stages {

/** The materials scenes. **/
const std::vector<Stage> & materialsStages() {
    static const std::string kResolved = "USD resolves an OSL shader's file against its layer, and RIB names the file as it is given";
    static const std::vector<Stage> stages {
        Stage { .name = "materials-furnace",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/diffuse", "Sphere 1" }, { "/metal", "Sphere 2" }, { "/glass", "Sphere 3" },
                { "/coat", "Sphere 4" }, { "/fuzz", "Sphere 5" }, { "/film", "Sphere 6" }, { "/Looks/diffuse", "material" },
                { "/Looks/metal", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/coat", "material 4" }, { "/Looks/fuzz", "material 5" },
                { "/Looks/film", "material 6" }, { "/Looks/diffuse/surface", "diffuse" }, { "/Looks/metal/surface", "metal" },
                { "/Looks/glass/surface", "glass" }, { "/Looks/coat/surface", "coat" }, { "/Looks/fuzz/surface", "fuzz" },
                { "/Looks/film/surface", "film" } } },
        Stage { .name = "materials-lobes",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/gold", "Sphere 1" },
                { "/glass", "Sphere 2" }, { "/coated", "Sphere 3" }, { "/fuzzed", "Sphere 4" }, { "/film", "Sphere 5" }, { "/Looks/floor", "material" },
                { "/Looks/gold", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/coated", "material 4" }, { "/Looks/fuzzed", "material 5" },
                { "/Looks/film", "material 6" }, { "/Looks/floor/surface", "floor" }, { "/Looks/gold/surface", "gold" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/coated/surface", "coated" }, { "/Looks/fuzzed/surface", "fuzzed" }, { "/Looks/film/surface", "film" } } },
        Stage { .name = "materials-surfaces",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/painted", "Polygon 2" },
                { "/bumped", "Sphere 1" }, { "/cut", "Polygon 3" }, { "/Looks/floor", "material" }, { "/Looks/painted", "material 2" },
                { "/Looks/bumped", "material 3" }, { "/Looks/cut", "material 4" }, { "/Looks/floor/surface", "floor" }, { "/Looks/painted/blocks", "blocks" },
                { "/Looks/painted/surface", "painted" }, { "/Looks/bumped/where", "where" }, { "/Looks/bumped/finer", "finer" },
                { "/Looks/bumped/wobble", "wobble" }, { "/Looks/bumped/tilt", "tilt" }, { "/Looks/bumped/map", "map" }, { "/Looks/bumped/bumpy", "bumpy" },
                { "/Looks/cut/st", "st" }, { "/Looks/cut/tiles", "tiles" }, { "/Looks/cut/cell", "cell" }, { "/Looks/cut/kept", "kept" },
                { "/Looks/cut/card", "card" }, { "/Looks/painted/surface.base_color", "blocks to base_color of painted" },
                { "/Looks/bumped/finer.in1", "where to in1 of finer" }, { "/Looks/bumped/wobble.position", "finer to position of wobble" },
                { "/Looks/bumped/tilt.in1", "wobble to in1 of tilt" }, { "/Looks/bumped/map.in", "tilt to in of map" },
                { "/Looks/bumped/bumpy.geometry_normal", "map to geometry_normal of bumpy" }, { "/Looks/cut/tiles.in1", "st to in1 of tiles" },
                { "/Looks/cut/cell.texcoord", "tiles to texcoord of cell" }, { "/Looks/cut/kept.value1", "cell to value1 of kept" },
                { "/Looks/cut/card.geometry_opacity", "kept to geometry_opacity of card" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"blocks\" file", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
        Stage { .name = "materials-displaced",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/cube", "SubdivisionMesh 1" },
                { "/Looks/floor", "material" }, { "/Looks/rough", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/rough/where", "where" },
                { "/Looks/rough/finer", "finer" }, { "/Looks/rough/ridged", "ridged" }, { "/Looks/rough/raise", "raise" }, { "/Looks/rough/stone", "stone" },
                { "/Looks/rough/finer.in1", "where to in1 of finer" }, { "/Looks/rough/ridged.position", "finer to position of ridged" },
                { "/Looks/rough/raise.displacement", "ridged to displacement of raise" } } },
        Stage { .name = "materials-faces",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/cube", "PointsPolygons 1" },
                { "/Looks/floor", "material" }, { "/Looks/paint", "paint" }, { "/Looks/gold", "gold" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/paint/surface", "paint" }, { "/Looks/gold/surface", "gold" } } },
        Stage { .name = "materials-network",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/gold", "Sphere 1" }, { "/painted", "Sphere 2" }, { "/Looks/gold", "material" },
                { "/Looks/painted", "material 2" }, { "/Looks/gold/surface", "gold" }, { "/Looks/gold/tint", "tint" }, { "/Looks/painted/shading", "shading" },
                { "/Looks/painted/tint", "tint 2" }, { "/Looks/gold/surface.base_color", "tint to base_color of gold" },
                { "/Looks/painted/shading.base_color", "tint to base_color of shading" } } },
        Stage { .name = "materials-osl",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/banded", "Sphere 1" }, { "/glazed", "Sphere 2" }, { "/Looks/banded", "material" },
                { "/Looks/glazed", "material 2" }, { "/Looks/banded/surface", "banded" }, { "/Looks/banded/bands", "bands" },
                { "/Looks/glazed/surface", "glazed" }, { "/Looks/banded/surface.base_color", "bands to base_color of banded" } },
            .differences = { { "shader \"bands\" shader", kResolved }, { "shader \"glazed\" shader", kResolved } } },
        Stage { .name = "osl-patterns",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/banded", "Sphere 1" },
                { "/mottled", "Sphere 2" }, { "/ringed", "Sphere 3" }, { "/Looks/floor", "material" }, { "/Looks/banded", "material 2" },
                { "/Looks/mottled", "material 3" }, { "/Looks/ringed", "material 4" }, { "/Looks/floor/squares", "squares" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/banded/bands", "bands" }, { "/Looks/banded/surface", "banded" },
                { "/Looks/mottled/mottle", "mottle" }, { "/Looks/mottled/surface", "mottled" }, { "/Looks/ringed/where", "where" },
                { "/Looks/ringed/rings", "rings" }, { "/Looks/ringed/paint", "paint" }, { "/Looks/ringed/surface", "ringed" },
                { "/Looks/floor/surface.base_color", "squares to base_color of floor" }, { "/Looks/banded/surface.base_color", "bands to base_color of banded" },
                { "/Looks/mottled/surface.base_color", "mottle to base_color of mottled" },
                { "/Looks/mottled/surface.specular_roughness", "mottle to specular_roughness of mottled" },
                { "/Looks/ringed/rings.position", "where to position of rings" }, { "/Looks/ringed/paint.mix", "rings to mix of paint" },
                { "/Looks/ringed/surface.base_color", "paint to base_color of ringed" } },
            .differences = { { "shader \"squares\" shader", kResolved }, { "shader \"bands\" shader", kResolved }, { "shader \"mottle\" shader", kResolved },
                { "shader \"rings\" shader", kResolved } } },
        Stage { .name = "osl-surfaces",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/gold", "Sphere 1" },
                { "/glass", "Sphere 2" }, { "/glazed", "Sphere 3" }, { "/sheened", "Sphere 4" }, { "/schlick", "Sphere 5" }, { "/Looks/floor", "material" },
                { "/Looks/gold", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/glazed", "material 4" }, { "/Looks/sheened", "material 5" },
                { "/Looks/schlick", "material 6" }, { "/Looks/floor/surface", "floor" }, { "/Looks/gold/surface", "gold" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/glazed/surface", "glazed" }, { "/Looks/sheened/surface", "sheened" }, { "/Looks/schlick/surface", "schlick" } },
            .differences = { { "shader \"floor\" shader", kResolved }, { "shader \"gold\" shader", kResolved }, { "shader \"glass\" shader", kResolved },
                { "shader \"glazed\" shader", kResolved }, { "shader \"sheened\" shader", kResolved }, { "shader \"schlick\" shader", kResolved } } },
    };
    return stages;
}

/** The volume scenes. **/
const std::vector<Stage> & volumesStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "volumes-chromatic",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/even", "Sphere 1" },
                { "/forward", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/even", "material 2" }, { "/Looks/forward", "material 3" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/even/medium", "even" }, { "/Looks/even/volume", "even volume" },
                { "/Looks/forward/medium", "forward" }, { "/Looks/forward/volume", "forward volume" }, { "/Looks/even/volume.vdf", "even to vdf" },
                { "/Looks/forward/volume.vdf", "forward to vdf" } } },
        Stage { .name = "volumes-fire",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor", "Polygon 1" }, { "/fire", "Volume 1" }, { "/fire/density", "density" },
                { "/fire/flame", "flame" }, { "/Looks/floor", "material" }, { "/Looks/burning", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/burning/density", "density" }, { "/Looks/burning/flame", "flame" }, { "/Looks/burning/soot", "soot" },
                { "/Looks/burning/haze", "haze" }, { "/Looks/burning/heated", "heated" }, { "/Looks/burning/kelvin", "kelvin" },
                { "/Looks/burning/hot", "hot" }, { "/Looks/burning/bright", "bright" }, { "/Looks/burning/glowing", "glowing" },
                { "/Looks/burning/smoky", "smoky" }, { "/Looks/burning/glow", "glow" }, { "/Looks/burning/fire", "fire" },
                { "/Looks/burning/soot.in2", "density to in2 of soot" }, { "/Looks/burning/haze.in2", "density to in2 of haze" },
                { "/Looks/burning/heated.in1", "flame to in1 of heated" }, { "/Looks/burning/kelvin.in1", "heated to in1 of kelvin" },
                { "/Looks/burning/hot.temperature", "kelvin to temperature of hot" }, { "/Looks/burning/bright.in1", "flame to in1 of bright" },
                { "/Looks/burning/glowing.in1", "hot to in1 of glowing" }, { "/Looks/burning/glowing.in2", "bright to in2 of glowing" },
                { "/Looks/burning/smoky.absorption", "soot to absorption of smoky" }, { "/Looks/burning/smoky.scattering", "haze to scattering of smoky" },
                { "/Looks/burning/glow.color", "glowing to color of glow" }, { "/Looks/burning/fire.vdf", "smoky to vdf of fire" },
                { "/Looks/burning/fire.edf", "glow to edf of fire" } },
            .differences = { { "openVDBAsset \"density\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" },
                { "openVDBAsset \"flame\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" } } },
        Stage { .name = "volumes-fog",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/spot", "light 1" }, { "/floor", "Polygon 1" }, { "/fog", "Sphere 1" },
                { "/Looks/floor", "material" }, { "/Looks/fog", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/fog/medium", "fog" },
                { "/Looks/fog/volume", "fog volume" }, { "/Looks/fog/volume.vdf", "fog to vdf" } } },
        Stage { .name = "volumes-glass",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/glass", "glass" }, { "/liquid", "liquid" }, { "/Looks/floor", "material" }, { "/Looks/wall", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/liquid", "material 4" }, { "/Looks/floor/surface", "floor" }, { "/Looks/wall/blocks", "blocks" },
                { "/Looks/wall/surface", "wall" }, { "/Looks/glass/surface", "glass" }, { "/Looks/liquid/surface", "water" }, { "/Looks/liquid/amber", "amber" },
                { "/Looks/liquid/volume", "amber volume" }, { "/Looks/liquid/volume.vdf", "amber to vdf" },
                { "/Looks/wall/surface.base_color", "blocks to base_color of wall" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"blocks\" file", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
        Stage { .name = "volumes-hair",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/key", "light 1" }, { "/behind", "light behind" }, { "/wall", "Polygon 1" },
                { "/lock", "Curves 1" }, { "/Looks/wall", "material" }, { "/Looks/hair", "material 2" }, { "/Looks/wall/surface", "wall" },
                { "/Looks/hair/melanin", "melanin" }, { "/Looks/hair/rough", "rough" }, { "/Looks/hair/bsdf", "hair" },
                { "/Looks/hair/surface", "hair surface" }, { "/Looks/hair/surface.bsdf", "hair to bsdf" },
                { "/Looks/hair/bsdf.absorption_coefficient", "melanin to absorption_coefficient of hair" },
                { "/Looks/hair/bsdf.roughness_R", "rough to roughness_R of hair" }, { "/Looks/hair/bsdf.roughness_TT", "rough to roughness_TT of hair" },
                { "/Looks/hair/bsdf.roughness_TRT", "rough to roughness_TRT of hair" } } },
        Stage { .name = "volumes-marble",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/behind", "light behind" }, { "/floor", "Polygon 1" },
                { "/ball", "Sphere 1" }, { "/slab", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/marble", "material 2" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/marble/surface", "marble" } } },
        Stage { .name = "volumes-skin",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/key", "light key" }, { "/behind", "light behind" }, { "/floor", "Polygon 1" },
                { "/figure/body", "Sphere 1" }, { "/figure/head", "Sphere 2" }, { "/figure/left", "Sphere 3" }, { "/figure/right", "Sphere 4" },
                { "/Looks/floor", "material" }, { "/Looks/skin", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/skin/surface", "skin" } } },
        Stage { .name = "volumes-smoke",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/smoke", "Volume 1" },
                { "/smoke/density", "density" }, { "/Looks/floor", "material" }, { "/Looks/smoke", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/smoke/density", "density" }, { "/Looks/smoke/dark", "dark" }, { "/Looks/smoke/grey", "grey" }, { "/Looks/smoke/medium", "smoke" },
                { "/Looks/smoke/volume", "smoke volume" }, { "/Looks/smoke/dark.in2", "density to in2 of dark" },
                { "/Looks/smoke/grey.in2", "density to in2 of grey" }, { "/Looks/smoke/medium.absorption", "dark to absorption of smoke" },
                { "/Looks/smoke/medium.scattering", "grey to scattering of smoke" }, { "/Looks/smoke/volume.vdf", "smoke to vdf" } },
            .differences = { { "openVDBAsset \"density\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" } } },
    };
    return stages;
}

};  // namespace v3d::moya::tracing::stages
