/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Figures.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace film = v3d::moya::film;
namespace scene = v3d::moya::scene;

/** A surface that reflects nothing, glows with a colour and has an opacity. **/
scene::Handle glowing(Staged & staged, const std::string & name, const glm::vec3 & colour, float opacity) {
    return staged.material(name,
        { { "base_color", scene::Value::colour(glm::vec3 { 0.0F }) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(1.0F) }, { "emission_color", scene::Value::colour(colour) },
            { "geometry_opacity", scene::Value::number(opacity) } });
}

/**
 * A card with a material, square about z with a half-side, at a depth, and turned half a turn about
 * y when its back is to face the camera. It gives the card's instance.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the depth, then the half-side
scene::Handle card(Staged & staged, const std::string & name, float depth, const scene::Handle & material, bool turned = false, float half = 3.0F) {
    const std::vector<glm::vec3> points { { -half, -half, 0.0F }, { half, -half, 0.0F }, { half, half, 0.0F }, { -half, -half, 0.0F }, { half, half, 0.0F },
        { -half, half, 0.0F } };
    const glm::mat4 placed = turned ? glm::rotate(moved(0.0F, 0.0F, depth), glm::radians(180.0F), glm::vec3 { 0.0F, 1.0F, 0.0F }) : moved(0.0F, 0.0F, depth);
    const scene::Handle out = instanced(staged.made, name, mesh(staged.made, name, points), {}, placed);
    staged.made.set(out, "material", scene::Value::handle(material));
    staged.made.set(out, "doubleSided", scene::Value::integer(1));
    return out;
}

/** The mean of one channel over the picture's middle. **/
float middle(const film::Snapshot & snapshot, std::uint32_t channel) {
    double sum = 0.0;
    for (std::uint32_t y = 4; y < 12; ++y) {
        for (std::uint32_t x = 4; x < 12; ++x) {
            sum += snapshot.at(x, y, channel);
        }
    }
    return static_cast<float>(sum / 64.0);
}

/** Whether two snapshots hold the same floats, bit for bit. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

// a camera ray that passes a clear part meets the next below it, on the parts' fronts and on their
// backs. The picture is each part's colour by its opacity, laid from the highest number down
BOOST_AUTO_TEST_CASE(moya_figure_parts_show_through_the_parts_over_them_test) {
    for (const bool turned : { false, true }) {
        BOOST_TEST_CONTEXT((turned ? "their backs" : "their fronts")) {
            Staged staged(1, 256);
            const scene::Handle low = card(staged, "low", 0.0F, glowing(staged, "blue", { 0.0F, 0.0F, 1.0F }, 1.0F), turned);
            const scene::Handle high = card(staged, "high", 0.0F, glowing(staged, "red", { 1.0F, 0.0F, 0.0F }, 0.5F), turned);
            const scene::Handle mid = card(staged, "mid", 0.0F, glowing(staged, "green", { 0.0F, 1.0F, 0.0F }, 0.5F), turned);
            figures::part(staged.made, low, 1, 1);
            figures::part(staged.made, high, 1, 3);
            figures::part(staged.made, mid, 1, 2);
            // a part under a solid one never shows
            figures::part(staged.made, card(staged, "hidden", 0.0F, glowing(staged, "white", { 9.0F, 9.0F, 9.0F }, 1.0F), turned), 1, 0);
            const film::Snapshot got = staged.render(nullptr);
            BOOST_TEST(middle(got, 3) == 1.0F);

            // the same light with each part drawn apart, the higher nearer the camera
            Staged apart(1, 256);
            card(apart, "low", 0.0F, glowing(apart, "blue", { 0.0F, 0.0F, 1.0F }, 1.0F), turned);
            card(apart, "high", -0.5F, glowing(apart, "red", { 1.0F, 0.0F, 0.0F }, 0.5F), turned);
            card(apart, "mid", -0.25F, glowing(apart, "green", { 0.0F, 1.0F, 0.0F }, 0.5F), turned);
            const film::Snapshot want = apart.render(nullptr);
            for (std::uint32_t channel = 0; channel < 3; ++channel) {
                BOOST_TEST(middle(got, channel) == middle(want, channel), boost::test_tools::tolerance(0.03F));
            }
            BOOST_TEST(middle(got, 0) > middle(got, 1));
        }
    }
}

// a ray that passes every part leaves the figure and meets what lies behind it
BOOST_AUTO_TEST_CASE(moya_figure_a_ray_through_every_part_leaves_the_figure_test) {
    Staged staged(1, 256);
    for (std::int32_t i = 0; i < 3; ++i) {
        const std::string name = "part " + std::to_string(i);
        figures::part(staged.made, card(staged, name, 0.0F, glowing(staged, name, glm::vec3 { 0.0F }, 0.5F)), 1, i);
    }
    staged.light("domeLight", "sky", "");
    const film::Snapshot open = staged.render(nullptr);
    BOOST_TEST(middle(open, 3) == 0.875F, boost::test_tools::tolerance(0.02F));
    BOOST_TEST(film::mean(open, { 4, 4 }, { 12, 12 }).value == 0.125F, boost::test_tools::tolerance(0.12F));
    // a second figure behind is passed part by part too
    figures::part(staged.made, card(staged, "farther", 1.0F, glowing(staged, "farther", glm::vec3 { 0.0F }, 0.5F)), 2, 0);
    BOOST_TEST(middle(staged.render(nullptr), 3) == 0.9375F, boost::test_tools::tolerance(0.02F));
}

// parts that stand apart in the order of their numbers render the bytes they do with no figure,
// since a ray meets them in the same order
BOOST_AUTO_TEST_CASE(moya_figure_parts_apart_in_their_order_render_the_same_bytes_test) {
    const auto render = [](std::int32_t figure) {
        Staged staged(4, 16);
        const scene::Handle white = staged.material("white", { { "base_color", scene::Value::colour(glm::vec3 { 0.9F }) } });
        card(staged, "floor", 1.0F, white);
        for (std::int32_t i = 0; i < 4; ++i) {
            const std::string name = "part " + std::to_string(i);
            const scene::Handle placed = card(staged, name, static_cast<float>(i) * -0.2F, glowing(staged, name, { 0.3F, 0.1F, 0.2F }, 0.4F));
            // the floor's light reaches the parts from below, where the order runs the other way
            staged.made.set(placed, "indirect", scene::Value::integer(0));
            figures::part(staged.made, placed, figure, i);
        }
        staged.light("domeLight", "sky", "");
        return staged.render(nullptr);
    };
    BOOST_TEST(sameBytes(render(0), render(1)));
}

// a shadow ray is dimmed by each part of a figure once, whichever way its light is sampled. In a
// scene with fog, which no ray here reaches, it passes surfaces one at a time and gives the same
BOOST_AUTO_TEST_CASE(moya_figure_a_shadow_ray_passes_each_part_once_test) {
    const auto shaded = [](const std::string & strategy, bool fogged) {
        Staged staged(1, 256);
        staged.made.set(staged.options, "lightSampling", scene::Value::string(strategy));
        const scene::Handle white = staged.material("white", { { "base_color", scene::Value::colour(glm::vec3 { 1.0F }) }, { "specular_weight", scene::Value::number(0.0F) } });
        card(staged, "floor", 0.0F, white);
        for (std::int32_t i = 0; i < 2; ++i) {
            const std::string name = "part " + std::to_string(i);
            const scene::Handle placed = card(staged, name, -0.05F, glowing(staged, name, glm::vec3 { 0.0F }, 0.5F), false, 50.0F);
            staged.made.set(placed, "camera", scene::Value::integer(0));
            figures::part(staged.made, placed, 1, i);
        }
        staged.light("domeLight", "sky", "");
        if (fogged) {
            // behind the floor, where no ray goes
            staged.fog("fog", 1.0F, glm::vec3 { 0.0F, 0.0F, 10.0F }, glm::vec3 { 0.5F }, glm::vec3 { 0.5F }, 0.0F);
        }
        return staged.render(nullptr);
    };
    for (const char * strategy : { "mis", "light", "bsdf" }) {
        for (const bool fogged : { false, true }) {
            BOOST_TEST_CONTEXT(strategy << (fogged ? ", in fog" : "")) {
                const film::Snapshot snapshot = shaded(strategy, fogged);
                const film::Estimate mean = film::mean(snapshot, { 2, 2 }, { 14, 14 });
                BOOST_TEST(film::sigmas(mean, 0.25F) < 3.5F);
                BOOST_TEST(film::sigmas(mean, 0.3F) > 5.0F);
            }
        }
    }
}

// a camera inside a medium counts the parts between it and the medium's far side as it counts any
// surface, and its ray passes them in their order. Fog that no ray scatters in changes nothing
BOOST_AUTO_TEST_CASE(moya_figure_a_figure_in_fog_keeps_its_order_test) {
    const auto render = [](float absorption) {
        Staged staged(1, 256);
        figures::part(staged.made, card(staged, "low", 0.0F, glowing(staged, "blue", { 0.0F, 0.0F, 1.0F }, 1.0F)), 1, 1);
        figures::part(staged.made, card(staged, "high", 0.0F, glowing(staged, "red", { 1.0F, 0.0F, 0.0F }, 0.5F)), 1, 2);
        staged.fog("fog", 20.0F, glm::vec3 { 0.0F }, glm::vec3 { absorption }, glm::vec3 { 0.0F }, 0.0F);
        return staged.render(nullptr);
    };
    const film::Snapshot clear = render(1.0e-6F);
    BOOST_TEST(middle(clear, 3) == 1.0F, boost::test_tools::tolerance(0.01F));
    const film::Snapshot thick = render(0.1F);
    // five units of the fog keep the same share of each part's light
    const float share = std::exp(-0.5F);
    for (std::uint32_t channel : { 0U, 2U }) {
        BOOST_TEST(middle(clear, channel) > 0.2F);
        BOOST_TEST(middle(thick, channel) == middle(clear, channel) * share, boost::test_tools::tolerance(0.1F));
    }
}

};  // namespace
};  // namespace v3d::moya::tracing
