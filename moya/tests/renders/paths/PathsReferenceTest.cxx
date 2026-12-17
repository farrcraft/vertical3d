/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/References.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

/**
 * An RGB build carries no wavelengths, so its pictures are not the committed ones, which are
 * rendered by a spectral build. Every case here compares with them, so an RGB build compiles none
 * of the file.
 **/
#ifndef MOYA_RGB

namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;
namespace references = v3d::moya::tracing::references;

/** The scenes made for materials, each of whose surfaces is OpenPBR's. **/
constexpr const char * kMaterialScenes[] = {
    "materials-furnace",
    "materials-lobes",
    "materials-surfaces",
    "materials-displaced",
};

/** The scenes of media, and of surfaces whose subsurface a walk scatters below. **/
constexpr const char * kMediaScenes[] = {
    "volumes-fog",
    "volumes-chromatic",
    "volumes-glass",
    "volumes-smoke",
    "volumes-fire",
    "volumes-marble",
    "volumes-skin",
};

/** The definitions of MaterialX's VDFs, and the coefficients each takes. **/
constexpr const char * kVdfs[] = { "ND_absorption_vdf", "ND_anisotropic_vdf" };
constexpr const char * kCoefficients[] = { "absorption", "scattering" };

/** The kinds of every light the scene can hold. **/
constexpr const char * kLightKinds[] = { "cylinderLight", "diskLight", "distantLight", "domeLight", "meshLight", "rectLight", "sphereLight" };

/** A scene rendered on the CPU, with a change made to it first. **/
film::Snapshot rendered(const std::string & name, const std::function<void(scene::Scene &)> & change) {
    v3d::moya::device::CpuDevice device;
    return references::rendered(device, name, change);
}

/** Whether a node declares a parameter of a name. **/
bool declares(const scene::Scene & scene, const scene::Handle & node, const std::string & name) {
    const std::vector<scene::Declaration> & declared = scene.primvars(node);
    return std::any_of(declared.begin(), declared.end(), [&](const scene::Declaration & declaration) {
        return declaration.name == name;
    });
}

/**
 * Multiplies a VDF's coefficient by four. A coefficient a connection feeds is fed through a node
 * that multiplies it, and one the node declares is set to four times its value. Any other is
 * MaterialX's default of zero, which stays zero.
 **/
void quadrupled(scene::Scene & scene, const scene::Handle & vdf, const std::string & input) {
    for (const scene::Handle & connection : scene.objects("connection")) {
        if (!(scene.value(connection, "to").handleArray().front() == vdf) || scene.value(connection, "input").stringArray().front() != input) {
            continue;
        }
        const scene::Handle times = scene.create("shader", scene.name(vdf) + " four times its " + input);
        scene.set(times, "language", scene::Value::string("materialx"));
        scene.set(times, "shader", scene::Value::string("ND_multiply_vector3FA"));
        scene.declare(times, scene::Declaration { .name = "in2", .fallback = scene::Value::number(1.0F) });
        scene.set(times, "in2", scene::Value::number(4.0F));
        const scene::Handle feeding = scene.create("connection", scene.name(vdf) + " into four times its " + input);
        scene.set(feeding, "from", scene.value(connection, "from"));
        scene.set(feeding, "output", scene.value(connection, "output"));
        scene.set(feeding, "to", scene::Value::handle(times));
        scene.set(feeding, "input", scene::Value::string("in1"));
        scene.set(connection, "from", scene::Value::handle(times));
        scene.set(connection, "output", scene::Value::string("out"));
        return;
    }
    if (!declares(scene, vdf, input)) {
        return;
    }
    const std::vector<float> & value = scene.value(vdf, input).floatArray();
    scene.set(vdf, input, scene::Value::vector(glm::vec3 { value[0], value[1], value[2] } * 2.0F));
}

// each scene renders on the CPU as its committed render, every pixel and the picture's mean
// within kAllowed of it. A scene with no committed render yet, or one whose pixels differ, leaves
// what it rendered in data_out/
BOOST_AUTO_TEST_CASE(moya_paths_references_every_scene_renders_as_committed_test) {
    v3d::moya::device::CpuDevice device;
    references::pathsAsCommitted(device);
}

/**
 * The guided room agrees with its twin that is not guided: every pixel, and the picture's mean,
 * within kAllowed of their errors combined. It differs from the twin, since the field draws
 * directions once it has learned light.
 *
 * Passes before the change: the room is a fixture the change adds, and moya has guided since
 * earlier steps. Checked by giving a guided closure its own density in place of its mixture's,
 * which puts a pixel 7.7 errors from the twin.
 **/
BOOST_AUTO_TEST_CASE(moya_paths_references_the_guided_room_agrees_with_its_unguided_twin_test) {
    const film::Snapshot guided = rendered("guiding-room", {});
    const film::Snapshot unguided = rendered("guiding-room", references::option("guiding", scene::Value::integer(0)));
    BOOST_TEST(guided.values != unguided.values);
    const std::string where = references::pathDiffers(guided, unguided);
    BOOST_TEST(where.empty(), where);
}

// a light twice as bright fails the comparison in every scene, so the comparison sees a change of
// light and not only a change of picture. RI's constant surface emits its colour, and is the only
// light of a scene that has no other, so it is twice as bright too
BOOST_AUTO_TEST_CASE(moya_paths_references_a_brighter_light_fails_the_comparison_test) {
    for (const std::string & name : references::pathScenes()) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot brighter = rendered(name, [](scene::Scene & scene) {
                for (const char * kind : kLightKinds) {
                    for (const scene::Handle & light : scene.objects(kind)) {
                        scene.set(light, "exposure", scene::Value::number(scene.value(light, "exposure").floatArray().front() + 1.0F));
                    }
                }
                for (const scene::Handle & node : scene.objects("shader")) {
                    if (scene.value(node, "language").stringArray().front() != "ri" || scene.value(node, "shader").stringArray().front() != "constant") {
                        continue;
                    }
                    const scene::Value & colour = scene.value(node, "Cs");
                    const std::vector<float> & cs = colour.floatArray();
                    scene.set(node, "Cs", scene::Value::colour(glm::vec3 { cs[0], cs[1], cs[2] } * 2.0F, colour.space()));
                }
            });
            BOOST_TEST(references::apart(brighter, references::committed(name)) > references::kAllowed);
        }
    }
}

// a base of half the weight fails the comparison in every material scene, so the comparison sees
// a change of material and not only a change of light
BOOST_AUTO_TEST_CASE(moya_paths_references_a_changed_material_fails_the_comparison_test) {
    for (const char * name : kMaterialScenes) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot halved = rendered(name, [](scene::Scene & scene) {
                for (const scene::Handle & node : scene.objects("shader")) {
                    if (scene.value(node, "shader").stringArray().front() != "ND_open_pbr_surface_surfaceshader") {
                        continue;
                    }
                    scene.declare(node, scene::Declaration { .name = "base_weight", .fallback = scene::Value::number(1.0F) });
                    scene.set(node, "base_weight", scene::Value::number(0.5F));
                }
            });
            BOOST_TEST(references::apart(halved, references::committed(name)) > references::kAllowed);
        }
    }
}

// a changed medium fails the comparison in every scene of media or subsurface, so the comparison
// sees a change of medium and not only a change of light. Each VDF's coefficients are four times
// as large, and each subsurface colour a surface sets is halved
BOOST_AUTO_TEST_CASE(moya_paths_references_a_changed_medium_fails_the_comparison_test) {
    for (const char * name : kMediaScenes) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot changed = rendered(name, [](scene::Scene & scene) {
                for (const scene::Handle & node : scene.objects("shader")) {
                    const std::string & shader = scene.value(node, "shader").stringArray().front();
                    for (const char * vdf : kVdfs) {
                        if (shader != vdf) {
                            continue;
                        }
                        for (const char * input : kCoefficients) {
                            if (shader != "ND_absorption_vdf" || std::string(input) == "absorption") {
                                quadrupled(scene, node, input);
                            }
                        }
                    }
                    if (shader == "ND_open_pbr_surface_surfaceshader" && declares(scene, node, "subsurface_color")) {
                        const scene::Value & colour = scene.value(node, "subsurface_color");
                        const std::vector<float> & held = colour.floatArray();
                        scene.set(node, "subsurface_color", scene::Value::colour(glm::vec3 { held[0], held[1], held[2] } * 0.5F, colour.space()));
                    }
                }
            });
            BOOST_TEST(references::apart(changed, references::committed(name)) > references::kAllowed);
        }
    }
}

};  // namespace

#endif
