/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <array>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "ConstantColours.h"

namespace v3d::moya::tracing::cases::constant {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/** How many standard errors two pictures may lie apart. **/
constexpr float kAllowed = 5.0F;

/** The samples each pixel takes. **/
constexpr std::int32_t kSamples = 256;

/** The colour of the left panel, then of the right. **/
constexpr std::array<glm::vec3, 2> kColours { glm::vec3 { 0.8F, 0.1F, 0.1F }, glm::vec3 { 0.1F, 0.6F, 0.2F } };

/** The corners of a panel whose left edge lies at x. **/
std::vector<glm::vec3> cornersAt(float x) {
    return { { x, -0.4F, 0.0F }, { x, 0.4F, 0.0F }, { x + 0.6F, 0.4F, 0.0F }, { x + 0.6F, -0.4F, 0.0F } };
}

/** A material of RI's constant surface in a colour. **/
scene::Handle emitting(scene::Scene & made, const std::string & name, const glm::vec3 & colour) {
    const scene::Handle surface = made.create("shader", name);
    made.set(surface, "shader", scene::Value::string("constant"));
    made.set(surface, "language", scene::Value::string("ri"));
    made.declare(surface, scene::Declaration { .name = "Cs", .type = scene::Type::Colour, .fallback = scene::Value::colour(glm::vec3 { 1.0F }) });
    made.set(surface, "Cs", scene::Value::colour(colour));
    const scene::Handle out = made.create("material", name);
    made.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/** Places a mesh of a quadrilateral for each four points, seen from both sides, and gives it. **/
scene::Handle placed(scene::Scene & made, const std::string & name, const std::vector<glm::vec3> & points, const scene::Handle & material) {
    const scene::Handle out = made.create("mesh", name);
    std::vector<std::int32_t> indices(points.size());
    std::iota(indices.begin(), indices.end(), 0);
    made.set(out, "P", scene::Value::points(points));
    made.set(out, "vertices", scene::Value::integers(std::vector<std::int32_t>(points.size() / 4U, 4)));
    made.set(out, "indices", scene::Value::integers(indices));
    const scene::Handle instance = instanced(made, name, out, {}, glm::mat4(1.0F));
    made.set(instance, "doubleSided", scene::Value::integer(1));
    made.set(instance, "material", scene::Value::handle(material));
    return out;
}

/**
 * The scene's picture by a strategy of sampling lights. The panels take their colours from their
 * geometry's Cs, or from a material each.
 **/
film::Snapshot pictured(device::Device & device, const std::string & strategy, bool given) {
    Staged staged(2, kSamples);
    scene::Scene & made = staged.made;
    made.set(staged.options, "lightSampling", scene::Value::string(strategy));
    placed(made, "floor", { { -2.0F, -2.0F, 0.5F }, { -2.0F, 2.0F, 0.5F }, { 2.0F, 2.0F, 0.5F }, { 2.0F, -2.0F, 0.5F } },
        staged.material("white", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F }) }, { "specular_weight", scene::Value::number(0.0F) } }));
    const std::vector<glm::vec3> left = cornersAt(-0.8F);
    const std::vector<glm::vec3> right = cornersAt(0.2F);
    if (given) {
        std::vector<glm::vec3> both = left;
        both.insert(both.end(), right.begin(), right.end());
        const scene::Handle mesh = placed(made, "panels", both, emitting(made, "blue", glm::vec3 { 0.1F, 0.1F, 0.9F }));
        made.declare(mesh, scene::Declaration { .name = "Cs",
            .type = scene::Type::Colour,
            .count = scene::Declaration::kAny,
            .fallback = scene::Value::colours({}),
            .interpolation = scene::Interpolation::Uniform });
        made.set(mesh, "Cs", scene::Value::colours({ kColours[0], kColours[1] }));
    } else {
        placed(made, "left", left, emitting(made, "red", kColours[0]));
        placed(made, "right", right, emitting(made, "green", kColours[1]));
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
}

};  // namespace

void renderAsMaterialsOfTheirOwn(device::Device & device) {
    for (const char * strategy : { "light", "bsdf", "mis" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const film::Snapshot given = pictured(device, strategy, true);
            alike(given, pictured(device, strategy, false));
            // the panels show their colours, and light the floor between them
            BOOST_TEST(given.at(4, 8, 0) > 2.0F * given.at(4, 8, 1));
            BOOST_TEST(given.at(12, 8, 1) > 2.0F * given.at(12, 8, 0));
            BOOST_TEST(given.at(8, 8, 1) > 0.01F);
        }
    }
}

void renderAlike(device::Device & device, device::Device & other) {
    alike(pictured(device, "mis", true), pictured(other, "mis", true));
}

};  // namespace v3d::moya::tracing::cases::constant
