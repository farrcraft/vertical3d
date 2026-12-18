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

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

/**
 * An RGB build carries no wavelengths, so its pictures are not the committed ones, which are
 * rendered by a spectral build. Every case here compares with them.
 **/
#ifndef MOYA_RGB

namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;
namespace references = v3d::moya::tracing::references;

/**
 * How far a twin's floats may lie from its scene's, as a share of the larger of 1 and the scene's.
 * The two draw the same samples, and differ by how MaterialX's nodes and OSL's round.
 **/
constexpr float kTwinApart = 1.0e-4F;

/**
 * The reference scenes of OSL shaders. Each has a twin, its name with -twin after it, that writes
 * every OSL shader of the scene in MaterialX.
 **/
const std::vector<std::string> & oslScenes() {
    static const std::vector<std::string> scenes {
        "osl-patterns",
        "osl-surfaces",
    };
    return scenes;
}

/**
 * Where a twin's red, green or blue first lies further than kTwinApart from its scene's render, or
 * empty.
 **/
std::string channelsDiffer(const film::Snapshot & twin, const film::Snapshot & scene) {
    const std::size_t pixels = static_cast<std::size_t>(scene.resolution.x) * scene.resolution.y;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t channel = 0; channel < 3U; ++channel) {
            const float want = scene.values[(pixel * scene.stride) + channel];
            const float got = twin.values[(pixel * twin.stride) + channel];
            if (!(std::fabs(got - want) <= kTwinApart * std::fmax(1.0F, std::fabs(want)))) {
                return "pixel " + std::to_string(pixel % scene.resolution.x) + ", " + std::to_string(pixel / scene.resolution.x) + " channel " +
                       std::to_string(channel) + " gives " + std::to_string(got) + " for " + std::to_string(want);
            }
        }
    }
    return {};
}

/**
 * Points each OSL node of a scene at a file that does not exist, which leaves the node out of its
 * material.
 **/
void leftOut(scene::Scene & scene) {
    for (const scene::Handle & node : scene.objects("shader")) {
        if (scene.value(node, "language").stringArray().front() == "osl") {
            scene.set(node, "shader", scene::Value::string("data/osl/missing.osl"));
        }
    }
}

/**
 * Each scene of OSL shaders renders on the CPU as its committed render, every pixel and the
 * picture's mean within kAllowed of it. A scene with no committed render yet, or one whose pixels
 * differ, leaves what it rendered in data_out/.
 *
 * Covers the base: 83e3b6f9 made OSL's closures moya's BSDF. Checked by scaling the albedo moya_osl
 * flattens MaterialX's diffuse and sheen closures with by 0.8, which fails osl-surfaces.
 **/
BOOST_AUTO_TEST_CASE(moya_osl_references_every_scene_renders_as_committed_test) {
    v3d::moya::device::CpuDevice device;
    references::pathsAsCommitted(device, oslScenes());
}

/**
 * Each scene's twin in MaterialX renders as the scene does: the two draw the same samples, and
 * every pixel's red, green and blue agree within kTwinApart. A twin that differs leaves what it
 * rendered in data_out/.
 *
 * Covers the base: 83e3b6f9 made OSL's closures moya's BSDF. Checked by swapping the red and blue
 * of the albedo moya_osl flattens MaterialX's diffuse and sheen closures with, which fails
 * osl-surfaces where the comparison of the first case does not.
 **/
BOOST_AUTO_TEST_CASE(moya_osl_references_each_twin_in_materialx_renders_as_its_scene_test) {
    for (const std::string & name : oslScenes()) {
        BOOST_TEST_CONTEXT(name) {
            v3d::moya::device::CpuDevice device;
            const film::Snapshot twin = references::rendered(device, name + "-twin");
            const std::string where = channelsDiffer(twin, references::rendered(device, name));
            BOOST_TEST(where.empty(), where);
            if (!where.empty()) {
                references::keepPaths(name + "-twin", twin);
            }
        }
    }
}

/**
 * A scene whose OSL shaders are left out fails the comparison, so that each scene's picture
 * depends on what its shaders compute.
 *
 * Passes before the change: the scenes and their committed renders are part of the change, and the
 * case holds that each depends on its shaders.
 **/
BOOST_AUTO_TEST_CASE(moya_osl_references_a_scene_without_its_shaders_fails_the_comparison_test) {
    for (const std::string & name : oslScenes()) {
        BOOST_TEST_CONTEXT(name) {
            v3d::moya::device::CpuDevice device;
            const film::Snapshot picture = references::rendered(device, name, leftOut);
            BOOST_TEST(!references::pathDiffers(picture, references::committed(name)).empty());
        }
    }
}

};  // namespace

#endif
