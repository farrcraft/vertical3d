/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "FaceMaterials.h"

namespace v3d::moya::tracing::cases::faces {
namespace {

namespace film = v3d::moya::film;
namespace integrate = v3d::moya::integrate;
namespace scene = v3d::moya::scene;

/** How many standard errors two pictures may lie apart. **/
constexpr float kAllowed = 5.0F;

/** The samples each pixel takes. **/
constexpr std::int32_t kSamples = 256;

/** A quadrilateral of four corners, and the slot of its material. **/
struct Panel {
    std::vector<glm::vec3> corners;
    std::int32_t slot { 0 };
};

/** A panel facing the camera from one corner to another at a depth. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the low corner, then the high one
Panel panel(const glm::vec2 & low, const glm::vec2 & high, float depth, std::int32_t slot) {
    return Panel { .corners = { { low.x, low.y, depth }, { low.x, high.y, depth }, { high.x, high.y, depth }, { high.x, low.y, depth } }, .slot = slot };
}

/**
 * The scene's panels. The slot that no material is listed for is 7. The one that emits has its
 * corners the other way round, so it faces the floor.
 **/
std::vector<Panel> panels() {
    std::vector<Panel> out { panel({ -2.0F, -2.0F }, { 2.0F, 2.0F }, 1.0F, 0), panel({ -0.9F, -0.9F }, { -0.1F, -0.1F }, 0.0F, 1),
        panel({ 0.1F, -0.9F }, { 0.9F, -0.1F }, 0.0F, 2), panel({ -0.9F, 0.1F }, { -0.1F, 0.9F }, 0.0F, 3), panel({ 0.1F, 0.1F }, { 0.9F, 0.9F }, 0.0F, 7) };
    std::vector<glm::vec3> & lamp = out[3].corners;
    lamp = { lamp[0], lamp[3], lamp[2], lamp[1] };
    return out;
}

/** A mesh of a face for each panel. **/
scene::Handle meshOf(scene::Scene & made, const std::string & name, const std::vector<Panel> & panels) {
    std::vector<glm::vec3> points;
    std::vector<std::int32_t> indices;
    std::vector<std::int32_t> slots;
    for (const Panel & each : panels) {
        for (const glm::vec3 & corner : each.corners) {
            indices.push_back(static_cast<std::int32_t>(points.size()));
            points.push_back(corner);
        }
        slots.push_back(each.slot);
    }
    const scene::Handle out = made.create("mesh", name);
    made.set(out, "P", scene::Value::points(points));
    made.set(out, "vertices", scene::Value::integers(std::vector<std::int32_t>(panels.size(), 4)));
    made.set(out, "indices", scene::Value::integers(indices));
    made.set(out, "slot", scene::Value::integers(slots));
    return out;
}

/**
 * The scene's picture by a strategy of sampling lights. Joined, its panels are one mesh whose
 * instance lists their materials. Otherwise each is a mesh of its own, placed with its material.
 **/
film::Snapshot pictured(device::Device & device, const std::string & strategy, bool joined) {
    Staged staged(3, kSamples);
    scene::Scene & made = staged.made;
    made.set(staged.options, "lightSampling", scene::Value::string(strategy));
    const std::vector<scene::Handle> materials { staged.material("white", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F }) } }),
        staged.material("red", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F, 0.1F, 0.1F }) } }),
        staged.material("veil", { { "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.1F, 0.8F }) }, { "geometry_opacity", scene::Value::number(0.5F) } }),
        staged.material("lamp", { { "base_color", scene::Value::colour(glm::vec3 { 0.0F }) }, { "emission_luminance", scene::Value::number(4.0F) } }) };
    made.set(staged.light("domeLight", "sky", ""), "intensity", scene::Value::number(0.25F));
    const std::vector<Panel> every = panels();
    if (joined) {
        made.set(instanced(made, "panels", meshOf(made, "panels", every), {}, glm::mat4(1.0F)), "material", scene::Value::handles(materials));
    } else {
        for (std::size_t i = 0; i < every.size(); ++i) {
            const std::string name = "panel " + std::to_string(i);
            Panel alone = every[i];
            alone.slot = 0;
            const scene::Handle placed = instanced(made, name, meshOf(made, name, { alone }), {}, glm::mat4(1.0F));
            const auto slot = static_cast<std::size_t>(every[i].slot);
            if (slot < materials.size()) {
                made.set(placed, "material", scene::Value::handle(materials[slot]));
            }
        }
    }
    made.commit();
    made.apply();
    return integrate::render(device, made, {}, v3d::colour::Config()).value();
}

/** Checks that two pictures lie within the allowed number of standard errors everywhere. **/
void alike(const film::Snapshot & one, const film::Snapshot & other) {
    const film::Furthest furthest = film::furthest(one, other);
    BOOST_TEST(furthest.unmeasured == 0U);
    BOOST_TEST(furthest.sigmas < kAllowed, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away");
    const glm::uvec2 whole { Staged::kSide, Staged::kSide };
    const float apart = film::sigmas(film::mean(one, glm::uvec2 { 0U }, whole), film::mean(other, glm::uvec2 { 0U }, whole));
    BOOST_TEST(apart < kAllowed, "the mean lies " << apart << " errors away");
}

};  // namespace

void renderAsMeshesOfTheirOwn(device::Device & device) {
    for (const char * strategy : { "mis", "light", "bsdf" }) {
        BOOST_TEST_CONTEXT(strategy) {
            alike(pictured(device, strategy, true), pictured(device, strategy, false));
        }
    }
}

void renderAlike(device::Device & device, device::Device & other) {
    alike(pictured(device, "mis", true), pictured(other, "mis", true));
}

};  // namespace v3d::moya::tracing::cases::faces
