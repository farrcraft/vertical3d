/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/spectrum/Acescg.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/volume/Volumes.h>
#include <moya/tests/renders/lights/Lighting.h>
#include <moya/tests/support/cases/ConstantColours.h>
#include <moya/tests/support/Tracing.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::colour;
namespace film = v3d::moya::film;
namespace geometry = v3d::moya::geometry;
namespace integrate = v3d::moya::integrate;
namespace kernel = v3d::moya::kernel;
namespace light = v3d::moya::light;
namespace scene = v3d::moya::scene;
namespace volume = v3d::moya::volume;
typedef v3d::moya::device::CpuDevice CpuDevice;

using lighting::Built;
using lighting::black;
using lighting::flipped;
using lighting::glowing;
using lighting::kSide;
using lighting::litPlane;
using lighting::plane;
using lighting::rendered;
using lighting::square;
using lighting::viewed;

/** The colours of square()'s three triangles: white, black and twice white. **/
constexpr std::array<glm::vec3, 3> kFanColours { glm::vec3 { 1.0F }, glm::vec3 { 0.0F }, glm::vec3 { 2.0F } };

/**
 * A white plane under a black square of a half side at a height, which a mesh light makes emit.
 * The camera looks through the square, as it looks through a rect light.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the half side, then the height
film::Snapshot underSquare(const char * strategy, float half, float height) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, strategy, 256, 0.25F);
    const scene::Handle panel = square(scene, "panel", half);
    scene.set(instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -height)), "camera", scene::Value::integer(0));
    glowing(scene, panel);
    return rendered(scene);
}

/** A white plane under a rect light of a side at a height, facing it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the height
film::Snapshot underRect(float side, float height) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, "mis", 256, 0.25F);
    const scene::Handle rect = scene.create("rectLight", "rect");
    scene.set(rect, "width", scene::Value::number(side));
    scene.set(rect, "height", scene::Value::number(side));
    scene.set(rect, "transform", scene::Value::matrix(flipped(moved(0.0F, 0.0F, -height))));
    return rendered(scene);
}

/**
 * The plane under a rect light of side 1 at a height of 0.5, rendered by the first case that asks
 * for it. The cases that compare a square of light against that rect light share this render,
 * since its samples are drawn the same on every run.
 **/
const film::Snapshot & squareRect() {
    static const film::Snapshot rect = underRect(1.0F, 0.5F);
    return rect;
}

// a mesh light of two triangles in a square gives the picture of a rect light of that square, by
// light samples alone, by BSDF samples alone and by both
BOOST_AUTO_TEST_CASE(moya_lights_a_mesh_light_square_gives_a_rect_lights_picture_test) {
    const film::Snapshot & rect = squareRect();
    const film::Estimate expected = film::mean(rect, { 0, 0 }, { kSide, kSide });
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot glowed = underSquare(strategy, 0.5F, 0.5F);
            BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
            BOOST_TEST(film::furthest(glowed, rect).sigmas < 5.0F);
        }
    }
    BOOST_TEST(expected.value > 0.1F);
}

// a mesh light emits wherever a chain of instances places its geometry. A square in a group, above
// the plane by its own instance, that two instances place either side of the middle lights it
// twice as much as one of them does, by light samples alone
BOOST_AUTO_TEST_CASE(moya_lights_a_mesh_light_instanced_twice_gives_twice_the_light_test) {
    const auto lit = [](bool both) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, "light", 128, 0.25F);
        const scene::Handle group = scene.create("group", "pair");
        const scene::Handle panel = square(scene, "panel", 0.25F);
        instanced(scene, "panel", panel, group, moved(0.0F, 0.0F, -0.5F));
        glowing(scene, panel);
        instanced(scene, "right", group, {}, moved(0.6F, 0.0F, 0.0F));
        if (both) {
            instanced(scene, "left", group, {}, moved(-0.6F, 0.0F, 0.0F));
        }
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    const film::Estimate one = lit(false);
    const film::Estimate two = lit(true);
    BOOST_TEST(one.value > 0.0F);
    BOOST_TEST(film::sigmas(two, film::Estimate { .value = 2.0F * one.value, .error = 2.0F * one.error }) < 3.0F);
}

// with normalize, a mesh light's radiance is divided by its area in the world. A square scaled to
// twice its side gives the picture of a normalised rect light of that size
BOOST_AUTO_TEST_CASE(moya_lights_a_normalised_mesh_light_is_divided_by_its_area_in_the_world_test) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, "mis", 256, 0.25F);
    const scene::Handle panel = square(scene, "panel", 0.5F);
    scene.set(instanced(scene, "panel", panel, {}, glm::scale(moved(0.0F, 0.0F, -0.5F), glm::vec3 { 2.0F })), "camera", scene::Value::integer(0));
    scene.set(glowing(scene, panel), "normalize", scene::Value::integer(1));
    const film::Snapshot glowed = rendered(scene);

    scene::Scene other(scene::kinds());
    litPlane(other, "mis", 256, 0.25F);
    const scene::Handle rect = other.create("rectLight", "rect");
    other.set(rect, "width", scene::Value::number(2.0F));
    other.set(rect, "height", scene::Value::number(2.0F));
    other.set(rect, "normalize", scene::Value::integer(1));
    other.set(rect, "transform", scene::Value::matrix(flipped(moved(0.0F, 0.0F, -0.5F))));
    const film::Estimate expected = film::mean(rendered(other), { 0, 0 }, { kSide, kSide });
    BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
    BOOST_TEST(expected.value > 0.02F);
}

/** A material whose surface node is RI's matte, which an instance names. **/
void withMaterial(scene::Scene & scene, const scene::Handle & instance, const std::string & name) {
    const scene::Handle node = scene.create("shader", name);
    scene.set(node, "shader", scene::Value::string("matte"));
    scene.set(node, "language", scene::Value::string("ri"));
    const scene::Handle material = scene.create("material", name);
    scene.set(material, "surface", scene::Value::handle(node));
    scene.set(instance, "material", scene::Value::handle(material));
}

/**
 * A scene rendered with every material made an OpenPBR surface that reflects nothing and emits a
 * luminance in white. Each material runs no program, so its parameters are the ones set here. A
 * shaded material's emission is shaded where it is met, rather than folded into its light.
 **/
film::Snapshot renderedGlowing(scene::Scene & scene, float luminance, bool shaded = false) {
    scene.commit();
    scene.apply();
    geometry::Prototypes prototypes = geometry::gather(scene, {});
    for (kernel::surface::Material & material : prototypes.materials) {
        material.layered = 1U;
        material.program = kernel::program::Program {};
        material.surface.baseColour = glm::vec3 { 0.0F };
        material.surface.specularWeight = 0.0F;
        material.surface.emissionLuminance = luminance;
        material.emissive = shaded ? 1U : 0U;
    }
    CpuDevice device;
    return integrate::render(device, scene, prototypes, {}, colour::Config()).value();
}

/**
 * A white plane under a square of a half side at a height whose material emits a luminance, and
 * which a mesh light also makes emit where one is asked for.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the strategy, luminance and light
film::Snapshot underGlowingSquare(const char * strategy, float luminance, bool meshLight, bool shaded = false) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, strategy, 256, 0.25F);
    const scene::Handle panel = square(scene, "panel", 0.5F);
    const scene::Handle placed = instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -0.5F));
    scene.set(placed, "camera", scene::Value::integer(0));
    withMaterial(scene, placed, "emissive");
    if (meshLight) {
        glowing(scene, panel);
    }
    return renderedGlowing(scene, luminance, shaded);
}

// a square whose material emits gives the picture of a rect light of its radiance, by light samples
// alone, by BSDF samples alone and by both, as a mesh light does
BOOST_AUTO_TEST_CASE(moya_lights_an_emitting_material_gives_a_rect_lights_picture_test) {
    const film::Snapshot & rect = squareRect();
    const film::Estimate expected = film::mean(rect, { 0, 0 }, { kSide, kSide });
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot glowed = underGlowingSquare(strategy, 1.0F, false);
            BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
            BOOST_TEST(film::furthest(glowed, rect).sigmas < 5.0F);
        }
    }
}

// a square whose material's emission is shaded where it is met, rather than folded into its light,
// gives the picture of a rect light of its radiance by each strategy, as its folded emission does
BOOST_AUTO_TEST_CASE(moya_lights_a_shaded_emitting_material_gives_a_rect_lights_picture_test) {
    const film::Snapshot & rect = squareRect();
    const film::Estimate expected = film::mean(rect, { 0, 0 }, { kSide, kSide });
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot glowed = underGlowingSquare(strategy, 1.0F, false, true);
            BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
            BOOST_TEST(film::furthest(glowed, rect).sigmas < 5.0F);
        }
    }
}

/** A MaterialX node of a definition, with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the definition
scene::Handle shaderNode(scene::Scene & scene, const std::string & name, const std::string & definition,
    const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/**
 * A material of an OpenPBR surface that reflects nothing and emits at a luminance of one, which an
 * instance names. It emits white in ACEScg, or the geometry's Cs where it reads it, which varies.
 **/
void emitsWhiteOrCs(scene::Scene & scene, const scene::Handle & instance, bool readsCs) {
    const scene::Handle surface = shaderNode(scene, "emitting", "ND_open_pbr_surface_surfaceshader",
        { { "base_weight", scene::Value::number(0.0F) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(1.0F) }, { "emission_color", scene::Value::colour(glm::vec3 { 1.0F }, "ACEScg") } });
    if (readsCs) {
        const scene::Handle colour = shaderNode(scene, "Cs", "ND_geomcolor_color3", {});
        const scene::Handle link = scene.create("connection", "emission");
        scene.set(link, "from", scene::Value::handle(colour));
        scene.set(link, "output", scene::Value::string("out"));
        scene.set(link, "to", scene::Value::handle(surface));
        scene.set(link, "input", scene::Value::string("emission_color"));
    }
    const scene::Handle material = scene.create("material", "emitting");
    scene.set(material, "surface", scene::Value::handle(surface));
    scene.set(instance, "material", scene::Value::handle(material));
}

/** Gives each triangle of square() its colour of kFanColours, as a uniform Cs. **/
void fanColoured(scene::Scene & scene, const scene::Handle & geometry) {
    scene.declare(geometry, scene::Declaration { .name = "Cs",
        .type = scene::Type::Colour,
        .count = scene::Declaration::kAny,
        .fallback = scene::Value::colours({}),
        .interpolation = scene::Interpolation::Uniform });
    scene.set(geometry, "Cs", scene::Value::colours(std::vector<glm::vec3>(kFanColours.begin(), kFanColours.end())));
}

// an emission that varies over a surface is shaded where it is met. Its light draws each triangle
// by its area times the luminance its material emits there, held to a hundredth of the mean at
// least. square()'s triangles are a half, two fifths and a tenth of its area, and emit white,
// black and twice white, so the black one is drawn by that floor
BOOST_AUTO_TEST_CASE(moya_lights_a_shaded_lights_triangles_are_drawn_by_what_they_emit_test) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, "mis", 1, 0.25F);
    const scene::Handle panel = square(scene, "panel", 0.5F);
    fanColoured(scene, panel);
    emitsWhiteOrCs(scene, instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -0.5F)), true);
    scene.commit();
    scene.apply();
    const Built built(scene, 0);
    const kernel::light::Lights lights = built.lights.view();
    BOOST_TEST_REQUIRE(lights.lights.size == 1U);
    BOOST_TEST_REQUIRE(lights.lights[0].shaded);
    const std::vector<float> areas { 0.5F, 0.4F, 0.1F };
    std::vector<float> lit;
    float mean = 0.0F;
    for (std::size_t i = 0; i < areas.size(); ++i) {
        lit.push_back(kernel::spectrum::acescgToXyz(kFanColours[i]).y);
        mean += areas[i] * lit.back();
    }
    std::vector<float> weights;
    float total = 0.0F;
    for (std::size_t i = 0; i < areas.size(); ++i) {
        weights.push_back(areas[i] * std::fmax(lit[i], 0.01F * mean));
        total += weights.back();
    }
    for (std::uint32_t i = 0; i < 3U; ++i) {
        BOOST_TEST(lights.triangleChance(0, i) == weights[i] / total, boost::test_tools::tolerance(1.0e-4F));
    }
}

/**
 * A white plane under square() of a half side at a height, which camera rays do not see. Its
 * material emits by kFanColours, or, for its twin, a square that holds only the triangles that
 * emit, of the colour each holds, emits it as a constant colour of its own.
 **/
film::Snapshot underFannedSquare(const char * strategy, bool twin) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, strategy, 256, 0.25F);
    const glm::mat4 place = moved(0.0F, 0.0F, -0.5F);
    if (!twin) {
        const scene::Handle panel = square(scene, "panel", 0.5F);
        fanColoured(scene, panel);
        const scene::Handle placed = instanced(scene, "panel", panel, {}, place);
        scene.set(placed, "camera", scene::Value::integer(0));
        emitsWhiteOrCs(scene, placed, true);
        return rendered(scene);
    }
    const glm::vec3 lowLeft { -0.5F, -0.5F, 0.0F };
    const glm::vec3 lowRight { 0.5F, -0.5F, 0.0F };
    const glm::vec3 highLeft { -0.5F, 0.5F, 0.0F };
    const glm::vec3 fanned { -0.3F, 0.5F, 0.0F };
    const scene::Handle white = mesh(scene, "white", { lowLeft, lowRight, fanned });
    const scene::Handle doubled = mesh(scene, "doubled", { lowLeft, fanned, highLeft });
    const scene::Handle once = instanced(scene, "white", white, {}, place);
    const scene::Handle twice = instanced(scene, "doubled", doubled, {}, place);
    scene.set(once, "camera", scene::Value::integer(0));
    scene.set(twice, "camera", scene::Value::integer(0));
    emitsWhiteOrCs(scene, once, false);
    const scene::Handle surface = shaderNode(scene, "doubled", "ND_open_pbr_surface_surfaceshader",
        { { "base_weight", scene::Value::number(0.0F) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(2.0F) }, { "emission_color", scene::Value::colour(glm::vec3 { 1.0F }, "ACEScg") } });
    const scene::Handle material = scene.create("material", "doubled");
    scene.set(material, "surface", scene::Value::handle(surface));
    scene.set(twice, "material", scene::Value::handle(material));
    return rendered(scene);
}

// RI's constant surface emits the colour its geometry gives each face, and lights the scene by it
BOOST_AUTO_TEST_CASE(moya_lights_a_constant_surface_emits_its_geometrys_colour_test) {
    CpuDevice device;
    cases::constant::renderAsMaterialsOfTheirOwn(device);
}

// a square whose emission varies over its triangles lights the plane as its twin does, whose
// triangles each emit their colour as a constant light of their own. It does so by light samples
// alone, by BSDF samples alone and by both. A light sample shades the point it draws, and a BSDF
// sample the point it meets
BOOST_AUTO_TEST_CASE(moya_lights_a_varying_emission_lights_as_its_constant_twin_test) {
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot varying = underFannedSquare(strategy, false);
            const film::Snapshot twin = underFannedSquare(strategy, true);
            const film::Estimate expected = film::mean(twin, { 0, 0 }, { kSide, kSide });
            BOOST_TEST(expected.value > 0.1F);
            BOOST_TEST(film::sigmas(film::mean(varying, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
            BOOST_TEST(film::furthest(varying, twin).sigmas < 5.0F);
        }
    }
}

// a closured material's light is made only where its group may emit and the texture access runs
// groups. One of no groups makes no light, as on a device that runs no OSL. A layered material
// whose emission is shaded makes one
BOOST_AUTO_TEST_CASE(moya_lights_a_closured_material_makes_no_light_without_groups_test) {
    for (const bool closured : { true, false }) {
        BOOST_TEST_CONTEXT(closured) {
            scene::Scene scene(scene::kinds());
            litPlane(scene, "mis", 1, 0.25F);
            const scene::Handle panel = square(scene, "panel", 0.5F);
            withMaterial(scene, instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -0.5F)), "emissive");
            scene.commit();
            scene.apply();
            geometry::Prototypes prototypes = geometry::gather(scene, {});
            for (kernel::surface::Material & material : prototypes.materials) {
                material.layered = closured ? 0U : 1U;
                material.closured = closured ? 1U : 0U;
                material.emissive = 1U;
                material.program = kernel::program::Program {};
                material.surface.emissionLuminance = 1.0F;
            }
            const colour::Config config;
            CpuDevice device(0);
            const geometry::Surfaces surfaces(device, prototypes, config);
            const volume::Volumes volumes(device, prototypes);
            const light::Lights lights(
                device, scene, prototypes, config, light::Shading { .surfaces = surfaces.view(), .textures = {}, .volumes = volumes.view() }, 10.0F, {});
            BOOST_TEST(lights.view().lights.size == (closured ? 0U : 1U));
        }
    }
}

// a square whose material emits a luminance shows that luminance to the camera, in a black scene
BOOST_AUTO_TEST_CASE(moya_lights_an_emitting_material_shows_its_luminance_test) {
    scene::Scene scene(scene::kinds());
    viewed(scene, 16, 5.0F, glm::vec2 { 0.0F }, 0.25F);
    const scene::Handle panel = square(scene, "panel", 1.0F);
    withMaterial(scene, instanced(scene, "panel", panel, {}, flipped(moved(0.0F, 0.0F, -0.5F))), "emissive");
    const film::Estimate seen = film::mean(renderedGlowing(scene, 2.5F), { 0, 0 }, { kSide, kSide });
    BOOST_TEST(seen.value == 2.5F, boost::test_tools::tolerance(1.0e-3F));
}

/**
 * A white plane under a square of a half side whose material emits a luminance of one, with its
 * winding turned away from the plane, placed by an instance that is double-sided or not.
 **/
film::Snapshot underTurnedGlowingSquare(const char * strategy, bool doubleSided) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, strategy, 256, 0.25F);
    const scene::Handle panel = square(scene, "panel", 0.5F);
    const scene::Handle placed = instanced(scene, "panel", panel, {}, flipped(moved(0.0F, 0.0F, -0.5F)));
    scene.set(placed, "camera", scene::Value::integer(0));
    scene.set(placed, "doubleSided", scene::Value::integer(doubleSided ? 1 : 0));
    withMaterial(scene, placed, "emissive");
    return renderedGlowing(scene, 1.0F);
}

// a material on a double-sided instance emits from the face its winding turns away too. A square
// that faces away from the plane lights it as a rect light facing it does, by light samples alone,
// by BSDF samples alone and by both. On an instance that is not double-sided it lights nothing
BOOST_AUTO_TEST_CASE(moya_lights_a_double_sided_material_emits_from_both_faces_test) {
    const film::Snapshot & rect = squareRect();
    const film::Estimate expected = film::mean(rect, { 0, 0 }, { kSide, kSide });
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot glowed = underTurnedGlowingSquare(strategy, true);
            BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), expected) < 3.0F);
            BOOST_TEST(film::furthest(glowed, rect).sigmas < 5.0F);
            BOOST_TEST(film::mean(underTurnedGlowingSquare(strategy, false), { 0, 0 }, { kSide, kSide }).value == 0.0F);
        }
    }
}

// a camera sees the face of a double-sided emitting square its winding turns away, and sees
// nothing from that face of one that is not double-sided
BOOST_AUTO_TEST_CASE(moya_lights_a_camera_sees_a_double_sided_material_from_behind_test) {
    for (const bool doubleSided : { true, false }) {
        BOOST_TEST_CONTEXT(doubleSided) {
            scene::Scene scene(scene::kinds());
            viewed(scene, 16, 5.0F, glm::vec2 { 0.0F }, 0.25F);
            const scene::Handle panel = square(scene, "panel", 1.0F);
            const scene::Handle placed = instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -0.5F));
            scene.set(placed, "doubleSided", scene::Value::integer(doubleSided ? 1 : 0));
            withMaterial(scene, placed, "emissive");
            const film::Estimate seen = film::mean(renderedGlowing(scene, 2.5F), { 0, 0 }, { kSide, kSide });
            BOOST_TEST(seen.value == (doubleSided ? 2.5F : 0.0F), boost::test_tools::tolerance(1.0e-3F));
        }
    }
}

// a mesh light and an emitting material on one geometry both emit, and their light adds: a square
// of both lights the plane as a rect light of their summed radiance does
BOOST_AUTO_TEST_CASE(moya_lights_a_mesh_light_and_an_emitting_material_add_test) {
    const film::Estimate alone = film::mean(squareRect(), { 0, 0 }, { kSide, kSide });
    const film::Estimate both = film::mean(underGlowingSquare("mis", 1.5F, true), { 0, 0 }, { kSide, kSide });
    BOOST_TEST(film::sigmas(both, film::Estimate { .value = 2.5F * alone.value, .error = 2.5F * alone.error }) < 3.0F);
}

// a moving mesh light lights the places it passes. A square that crosses the plane over the
// shutter lights the far end of its path, which it lights little from where it starts. Light
// samples and BSDF samples give the same light over the picture and along the path
BOOST_AUTO_TEST_CASE(moya_lights_a_moving_mesh_light_lights_the_places_it_passes_test) {
    const auto lit = [](const char * strategy, bool moves) {
        scene::Scene scene(scene::kinds());
        const scene::Handle options = viewed(scene, 256, 5.0F, glm::vec2 { 0.0F }, 1.5F);
        scene.commit();
        scene.apply();
        scene.set(scene.value(options, "camera").handleArray().front(), "shutter", scene::Value::floats({ 0.0F, 1.0F }));
        scene.set(options, "lightSampling", scene::Value::string(strategy));
        plane(scene);
        const scene::Handle panel = square(scene, "panel", 0.25F);
        const glm::mat4 start = moved(-1.0F, 0.0F, -0.3F);
        scene.set(instanced(scene, "panel", panel, {}, { 0.0F, 1.0F }, { start, moves ? moved(1.0F, 0.0F, -0.3F) : start }), "camera",
            scene::Value::integer(0));
        glowing(scene, panel);
        return rendered(scene);
    };
    const film::Snapshot light = lit("light", true);
    const film::Snapshot bsdf = lit("bsdf", true);
    BOOST_TEST(film::sigmas(film::mean(light, { 0, 0 }, { kSide, kSide }), film::mean(bsdf, { 0, 0 }, { kSide, kSide })) < 3.0F);
    // along the path alone, since BSDF samples rarely find the light from a pixel far from it
    BOOST_TEST(film::sigmas(film::mean(light, { 0, 12 }, { kSide, 20 }), film::mean(bsdf, { 0, 12 }, { kSide, 20 })) < 3.0F);
    // the far end of the path is the right sixth of the picture
    const float passed = film::mean(light, { 26, 0 }, { kSide, kSide }).value;
    BOOST_TEST(passed > 3.0F * film::mean(lit("light", false), { 26, 0 }, { kSide, kSide }).value);
}

// a subdivision surface emits from the triangles the gather cuts it into. A bilinear quad is the
// flat square of its corners, so it gives the picture of a rect light of that square. The camera
// looks through each
BOOST_AUTO_TEST_CASE(moya_lights_a_subdivision_surface_mesh_light_emits_from_its_triangles_test) {
    scene::Scene scene(scene::kinds());
    litPlane(scene, "mis", 256, 0.25F);
    const scene::Handle cage = scene.create("subdivision", "cage");
    scene.set(cage, "scheme", scene::Value::string("bilinear"));
    scene.set(cage, "P",
        scene::Value::points({ glm::vec3 { -0.5F, -0.5F, 0.0F }, glm::vec3 { 0.5F, -0.5F, 0.0F }, glm::vec3 { 0.5F, 0.5F, 0.0F }, glm::vec3 { -0.5F, 0.5F, 0.0F } }));
    scene.set(cage, "vertices", scene::Value::integers({ 4 }));
    scene.set(cage, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    black(scene, cage);
    scene.set(instanced(scene, "cage", cage, {}, moved(0.0F, 0.0F, -0.5F)), "camera", scene::Value::integer(0));
    glowing(scene, cage);
    const film::Snapshot glowed = rendered(scene);
    const film::Snapshot & rect = squareRect();
    BOOST_TEST(film::sigmas(film::mean(glowed, { 0, 0 }, { kSide, kSide }), film::mean(rect, { 0, 0 }, { kSide, kSide })) < 3.0F);
}

// camera rays see what a mesh light emits only while its camera is 1. The square faces the camera,
// which sees its radiance of one there, and its black surface otherwise
BOOST_AUTO_TEST_CASE(moya_lights_camera_rays_see_a_mesh_light_only_when_set_test) {
    const auto seenAt = [](std::int32_t camera) {
        scene::Scene scene(scene::kinds());
        viewed(scene, 16, 5.0F, glm::vec2 { 0.0F }, 0.25F);
        const scene::Handle panel = square(scene, "panel", 1.0F);
        instanced(scene, "panel", panel, {}, flipped(glm::mat4(1.0F)));
        scene.set(glowing(scene, panel), "camera", scene::Value::integer(camera));
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    BOOST_TEST(film::sigmas(seenAt(1), 1.0F) < 3.0F);
    BOOST_TEST(seenAt(0).value == 0.0F);
}

// a mesh light emits from the side its triangles' winding faces: a square facing the plane lights
// it, and one turned away lights nothing, by any strategy. The camera looks through it
BOOST_AUTO_TEST_CASE(moya_lights_a_mesh_light_emits_from_one_side_test) {
    const auto lit = [](const char * strategy, bool away) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, strategy, 16, 0.25F);
        const scene::Handle panel = square(scene, "panel", 0.5F);
        const glm::mat4 place = moved(0.0F, 0.0F, -0.5F);
        scene.set(instanced(scene, "panel", panel, {}, away ? flipped(place) : place), "camera", scene::Value::integer(0));
        glowing(scene, panel);
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide }).value;
    };
    for (const char * strategy : { "bsdf", "light", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            BOOST_TEST(lit(strategy, false) > 0.1F);
            BOOST_TEST(lit(strategy, true) == 0.0F);
        }
    }
}

// a mesh light of a geometry with no triangles emits nothing: a sphere a mesh light names adds
// nothing to the light of a square another mesh light makes emit
BOOST_AUTO_TEST_CASE(moya_lights_a_mesh_light_of_no_triangles_emits_nothing_test) {
    const auto lit = [](bool ball) {
        scene::Scene scene(scene::kinds());
        litPlane(scene, "light", 16, 0.25F);
        const scene::Handle panel = square(scene, "panel", 0.5F);
        scene.set(instanced(scene, "panel", panel, {}, moved(0.0F, 0.0F, -0.5F)), "camera", scene::Value::integer(0));
        glowing(scene, panel);
        if (ball) {
            const scene::Handle sphere = scene.create("sphere", "ball");
            instanced(scene, "ball", sphere, {}, moved(3.0F, 0.0F, -2.0F));
            glowing(scene, sphere, "glow ball");
        }
        return film::mean(rendered(scene), { 0, 0 }, { kSide, kSide });
    };
    const film::Estimate alone = lit(false);
    BOOST_TEST(alone.value > 0.1F);
    BOOST_TEST(film::sigmas(lit(true), alone) < 3.0F);
}

};  // namespace

};  // namespace v3d::moya::tracing
