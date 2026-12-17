/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/References.h>

#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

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

/** The kinds of every light the scene can hold. **/
constexpr const char * kLightKinds[] = { "cylinderLight", "diskLight", "distantLight", "domeLight", "meshLight", "rectLight", "sphereLight" };

/**
 * Each scene renders on the CPU as its committed render. Its beauty and every channel lie within
 * kAllowed of the beauty's errors, and each Cryptomatte ID and manifest is exact. Each pixel's deep
 * samples match by their count exactly, and by their flattened picture within the errors. A scene
 * with no committed render yet, or one that differs, leaves what it rendered in data_out/.
 *
 * Passes before the change: the change adds the scenes and their renders, of what the renderer
 * already does, to hold it there.
 **/
BOOST_AUTO_TEST_CASE(moya_compositing_references_every_scene_renders_as_committed_test) {
    v3d::moya::device::CpuDevice device;
    references::compositingAsCommitted(device);
}

/**
 * Every light twice as bright fails the comparison in every scene, so the comparison sees a change
 * of light and not only a change of picture.
 *
 * Passes before the change: it checks the comparison the change adds against renders of what the
 * renderer already does.
 **/
BOOST_AUTO_TEST_CASE(moya_compositing_references_a_brighter_light_fails_the_comparison_test) {
    v3d::moya::device::CpuDevice device;
    for (const std::string & name : references::compositingScenes()) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_TEST_REQUIRE(boost::filesystem::exists(references::fileOf(name, ".exr")));
            const film::Snapshot brighter = references::rendered(device, name, [](scene::Scene & made) {
                for (const char * kind : kLightKinds) {
                    for (const scene::Handle & light : made.objects(kind)) {
                        made.set(light, "exposure", scene::Value::number(made.value(light, "exposure").floatArray().front() + 1.0F));
                    }
                }
            });
            BOOST_TEST(!references::compositingDiffers(name, brighter).empty());
        }
    }
}

};  // namespace

#endif
