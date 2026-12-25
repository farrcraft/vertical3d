/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/channel/Cryptomatte.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Blended.h>
#include <moya/tests/support/Figures.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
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

using blends::card;
using blends::Mode;

/** The three modes, of greys and one glow of a colour. A grey's share is exact by wavelength. **/
constexpr Mode kGlow { .adds = glm::vec3 { 0.5F, 0.3F, 0.1F }, .passes = glm::vec3 { 1.0F } };
constexpr Mode kMultiply { .adds = glm::vec3 { 0.0F }, .passes = glm::vec3 { 0.5F } };
constexpr Mode kScreen { .adds = glm::vec3 { 0.25F }, .passes = glm::vec3 { 0.75F } };

/** How near a mean of light is held to what the mode says, as a share of it. **/
constexpr float kNear = 0.01F;

/** What the cards behind a sheet send. **/
constexpr float kBehind = 0.4F;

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

/** A solid surface that reflects nothing and sends a grey. **/
scene::Handle glowing(Staged & staged, const std::string & name, float grey) {
    return staged.material(name,
        { { "base_color", scene::Value::colour(glm::vec3 { 0.0F }) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(1.0F) }, { "emission_color", scene::Value::colour(glm::vec3 { grey }) } });
}

/** A matte surface of a grey. **/
scene::Handle matte(Staged & staged, const std::string & name, float grey) {
    return staged.material(name, { { "base_color", scene::Value::colour(glm::vec3 { grey }) }, { "specular_weight", scene::Value::number(0.0F) } });
}

/** A ball about the origin with a material. **/
void ball(Staged & staged, float radius, const scene::Handle & material) {
    const scene::Handle sphere = staged.made.create("sphere", "ball");
    staged.made.set(sphere, "radius", scene::Value::number(radius));
    staged.made.set(sphere, "zmin", scene::Value::number(-radius));
    staged.made.set(sphere, "zmax", scene::Value::number(radius));
    const glm::mat4 placed = glm::rotate(moved(0.0F, 0.0F, 0.0F), glm::radians(90.0F), glm::vec3 { 1.0F, 0.0F, 0.0F });
    staged.made.set(instanced(staged.made, "ball", sphere, {}, placed), "material", scene::Value::handle(material));
}

/** A box about the origin, turned so three of its faces show, with a material. **/
void box(Staged & staged, float half, const scene::Handle & material) {
    std::vector<glm::vec3> points;
    for (std::int32_t axis = 0; axis < 3; ++axis) {
        for (const float side : { -half, half }) {
            const auto corner = [&](float across, float up) {
                glm::vec3 out { 0.0F };
                out[axis] = side;
                out[(axis + 1) % 3] = across * half;
                out[(axis + 2) % 3] = up * half;
                return out;
            };
            for (const glm::vec3 & at : { corner(-1.0F, -1.0F), corner(1.0F, -1.0F), corner(1.0F, 1.0F), corner(-1.0F, -1.0F), corner(1.0F, 1.0F), corner(-1.0F, 1.0F) }) {
                points.push_back(at);
            }
        }
    }
    const glm::mat4 turned = glm::rotate(glm::mat4(1.0F), glm::radians(40.0F), glm::normalize(glm::vec3 { 1.0F, 1.0F, 0.0F }));
    const scene::Handle placed = instanced(staged.made, "box", mesh(staged.made, "box", points), {}, turned);
    staged.made.set(placed, "material", scene::Value::handle(material));
    staged.made.set(placed, "doubleSided", scene::Value::integer(1));
}

/** Checks the picture's middle against what a mode gives over a grey of an alpha behind it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the grey, then its alpha
void modeOver(const film::Snapshot & got, const Mode & mode, float behind, float alpha) {
    for (std::uint32_t channel = 0; channel < 3; ++channel) {
        const float want = mode.adds[static_cast<int>(channel)] + (mode.passes[static_cast<int>(channel)] * behind);
        BOOST_TEST(std::fabs(middle(got, channel) - want) <= kNear * std::fmax(want, 0.1F));
    }
    const float passed = (mode.passes.x + mode.passes.y + mode.passes.z) / 3.0F;
    BOOST_TEST(std::fabs(middle(got, 3) - (1.0F - (passed * (1.0F - alpha)))) < 1.0e-5F);
}

// each mode lies over another part of its figure, over a box and over nothing as added light and a
// share of what is behind. The alpha over nothing is one less the share that passes. A glow's is
// zero
BOOST_AUTO_TEST_CASE(moya_blend_a_mode_adds_light_and_passes_a_share_test) {
    for (const auto & [name, mode] : { std::pair { "additive", kGlow }, std::pair { "multiply", kMultiply }, std::pair { "screen", kScreen } }) {
        BOOST_TEST_CONTEXT(name << " over a part") {
            Staged staged(1, 64);
            figures::part(staged.made, card(staged, "body", 0.0F, glowing(staged, "body", kBehind)), 1, 1);
            figures::part(staged.made, card(staged, "sheet", 0.0F, blends::sheet(staged, "sheet", mode)), 1, 2);
            // a part below the solid one shows nothing
            figures::part(staged.made, card(staged, "under", 0.0F, blends::sheet(staged, "under", kGlow)), 1, 0);
            modeOver(staged.render(nullptr), mode, kBehind, 1.0F);
        }
        BOOST_TEST_CONTEXT(name << " over a box") {
            Staged staged(1, 64);
            box(staged, 0.8F, glowing(staged, "body", kBehind));
            // in front of the box's nearest corner
            card(staged, "sheet", -2.0F, blends::sheet(staged, "sheet", mode));
            modeOver(staged.render(nullptr), mode, kBehind, 1.0F);
        }
        BOOST_TEST_CONTEXT(name << " over nothing") {
            Staged staged(1, 64);
            card(staged, "sheet", 0.0F, blends::sheet(staged, "sheet", mode));
            modeOver(staged.render(nullptr), mode, 0.0F, 0.0F);
        }
    }
}

// a sheet of no light that passes everything leaves the picture as it is without it, bit for bit.
// It lies before the camera, between the lights and the floor, and in the way of bounces
BOOST_AUTO_TEST_CASE(moya_blend_a_sheet_that_passes_everything_changes_nothing_test) {
    const auto render = [](const std::string & strategy, bool fogged, bool sheeted) {
        Staged staged(3, 16);
        staged.made.set(staged.options, "lightSampling", scene::Value::string(strategy));
        card(staged, "floor", 0.0F, matte(staged, "white", 0.8F));
        ball(staged, 0.4F, matte(staged, "grey", 0.5F));
        const scene::Handle rect = staged.light("rectLight", "lamp", "");
        staged.made.set(rect, "transform", scene::Value::matrix(moved(0.5F, 0.0F, -4.0F)));
        staged.light("domeLight", "sky", "");
        if (fogged) {
            // behind the floor, where no ray goes, so shadow rays pass surfaces one at a time
            staged.fog("fog", 1.0F, glm::vec3 { 0.0F, 0.0F, 10.0F }, glm::vec3 { 0.5F }, glm::vec3 { 0.5F }, 0.0F);
        }
        // the sheets are made last, so what the scene made before them keeps its place
        const scene::Handle clear = blends::sheet(staged, "clear", Mode {});
        for (const float depth : { -1.0F, -1.5F }) {
            const scene::Handle placed = card(staged, "sheet " + std::to_string(depth), depth, clear, 0.6F);
            for (const char * ray : { "camera", "shadow", "indirect" }) {
                staged.made.set(placed, ray, scene::Value::integer(sheeted ? 1 : 0));
            }
        }
        return staged.render(nullptr);
    };
    for (const char * strategy : { "mis", "light", "bsdf" }) {
        for (const bool fogged : { false, true }) {
            BOOST_TEST_CONTEXT(strategy << (fogged ? ", in fog" : "")) {
                BOOST_TEST(sameBytes(render(strategy, fogged, true), render(strategy, fogged, false)));
            }
        }
    }
}

// a sheet's shadow is the share it passes: a glow casts none, a multiply dims the floor by its
// grey, and a tint reddens it. An unmarked sheet is glass, whose shadow is black
BOOST_AUTO_TEST_CASE(moya_blend_a_sheet_casts_a_tinted_shadow_test) {
    const auto render = [](const Mode & mode, bool marked, bool fogged) {
        Staged staged(1, 16);
        card(staged, "floor", 0.0F, matte(staged, "white", 0.8F));
        const scene::Handle placed = card(staged, "sheet", -1.0F, blends::sheet(staged, "sheet", mode, marked));
        staged.made.set(placed, "camera", scene::Value::integer(0));
        const scene::Handle sun = staged.light("distantLight", "sun", "");
        staged.made.set(sun, "angle", scene::Value::number(0.0F));
        staged.made.set(sun, "transform", scene::Value::matrix(glm::rotate(glm::mat4(1.0F), glm::radians(180.0F), glm::vec3 { 0.0F, 1.0F, 0.0F })));
        if (fogged) {
            staged.fog("fog", 1.0F, glm::vec3 { 0.0F, 0.0F, 10.0F }, glm::vec3 { 0.5F }, glm::vec3 { 0.5F }, 0.0F);
        }
        return staged.render(nullptr);
    };
    for (const bool fogged : { false, true }) {
        BOOST_TEST_CONTEXT((fogged ? "in fog" : "in the open")) {
            const film::Snapshot open = render(Mode {}, true, fogged);
            BOOST_TEST(middle(open, 0) > 0.1F);
            const film::Snapshot dimmed = render(kMultiply, true, fogged);
            const film::Snapshot part = render(Mode { .passes = glm::vec3 { 0.5F }, .opacity = 0.5F }, true, fogged);
            for (std::uint32_t channel = 0; channel < 3; ++channel) {
                BOOST_TEST(middle(dimmed, channel) == 0.5F * middle(open, channel), boost::test_tools::tolerance(1.0e-4F));
                // half of the light misses the sheet, and half of the rest passes it
                BOOST_TEST(middle(part, channel) == 0.75F * middle(open, channel), boost::test_tools::tolerance(1.0e-4F));
            }
            const film::Snapshot red = render(Mode { .passes = glm::vec3 { 0.8F, 0.4F, 0.2F } }, true, fogged);
            BOOST_TEST(middle(red, 0) == 0.8F * middle(open, 0), boost::test_tools::tolerance(0.05F));
            BOOST_TEST(middle(red, 1) == 0.4F * middle(open, 1), boost::test_tools::tolerance(0.05F));
            BOOST_TEST(middle(red, 2) == 0.2F * middle(open, 2), boost::test_tools::tolerance(0.05F));
            BOOST_TEST(middle(render(Mode {}, false, fogged), 0) == 0.0F);
        }
    }
}

// a pass is no bounce, so forty sheets show the card behind them in a render of one bounce. The
// same sheets with no mark are glass, and end each path. Sheets on one another are met one by one
BOOST_AUTO_TEST_CASE(moya_blend_a_stack_is_deeper_than_the_depth_limit_test) {
    constexpr std::int32_t kSheets = 40;
    const Mode mode { .adds = glm::vec3 { 0.01F }, .passes = glm::vec3 { 0.95F } };
    float want = kBehind;
    for (std::int32_t i = 0; i < kSheets; ++i) {
        want = 0.01F + (0.95F * want);
    }
    const auto render = [&mode](bool marked, std::int32_t figure) {
        Staged staged(1, 4);
        card(staged, "back", 1.0F, glowing(staged, "back", kBehind));
        const scene::Handle material = blends::sheet(staged, "sheet", mode, marked);
        for (std::int32_t i = 0; i < kSheets; ++i) {
            const float depth = figure != 0 ? 0.0F : -0.01F * static_cast<float>(i);
            figures::part(staged.made, card(staged, "sheet " + std::to_string(i), depth, material), figure, i);
        }
        return staged.render(nullptr);
    };
    BOOST_TEST(middle(render(true, 0), 1) == want, boost::test_tools::tolerance(0.01F));
    BOOST_TEST(middle(render(true, 1), 1) == want, boost::test_tools::tolerance(0.01F));
    BOOST_TEST(middle(render(false, 0), 1) < 0.1F * want);
}

// a sheet shows in a mirror as it shows to the camera, over what the mirror shows behind it
BOOST_AUTO_TEST_CASE(moya_blend_a_sheet_shows_in_a_mirror_test) {
    Staged staged(2, 16);
    const scene::Handle mirror = staged.material("mirror",
        { { "base_metalness", scene::Value::number(1.0F) }, { "base_color", scene::Value::colour(glm::vec3 { 1.0F }) }, { "specular_roughness", scene::Value::number(0.0F) } });
    card(staged, "mirror", 0.0F, mirror);
    const scene::Handle placed = card(staged, "sheet", -1.0F, blends::sheet(staged, "sheet", kScreen));
    staged.made.set(placed, "camera", scene::Value::integer(0));
    card(staged, "back", -8.0F, glowing(staged, "back", kBehind), 20.0F);
    modeOver(staged.render(nullptr), kScreen, kBehind, 1.0F);
}

// a surface just behind a sheet is seen through it and shades it no more than one farther off, as a
// card laid on a wall is
BOOST_AUTO_TEST_CASE(moya_blend_a_wall_just_behind_a_sheet_is_met_test) {
    Staged staged(1, 4);
    card(staged, "wall", 0.0F, glowing(staged, "wall", kBehind));
    card(staged, "sheet", -1.0e-4F, blends::sheet(staged, "sheet", kMultiply));
    modeOver(staged.render(nullptr), kMultiply, kBehind, 1.0F);
}

// a lit sheet sends back what its matte node reflects and passes the rest, whichever way its light
// is sampled. Its alpha over nothing has the mean of one less the share that passes
BOOST_AUTO_TEST_CASE(moya_blend_a_lit_sheet_reflects_and_passes_test) {
    for (const char * strategy : { "mis", "light", "bsdf" }) {
        BOOST_TEST_CONTEXT(strategy) {
            const auto render = [strategy](bool backed) {
                Staged staged(1, 256);
                staged.made.set(staged.options, "lightSampling", scene::Value::string(strategy));
                card(staged, "sheet", 0.0F, blends::lit(staged, "sheet", glm::vec3 { 0.3F }, glm::vec3 { 0.5F }));
                if (backed) {
                    // the card behind lights the sheet's back, so it is hidden from bounces
                    staged.made.set(card(staged, "back", 1.0F, blends::sheet(staged, "back", Mode { .adds = glm::vec3 { kBehind }, .passes = glm::vec3 { 0.0F } }), 3.0F),
                        "indirect", scene::Value::integer(0));
                }
                const scene::Handle sky = staged.light("domeLight", "sky", "");
                staged.made.set(sky, "camera", scene::Value::integer(0));
                return staged.render(nullptr);
            };
            const film::Snapshot backed = render(true);
            BOOST_TEST(middle(backed, 1) == 0.3F + (0.5F * kBehind), boost::test_tools::tolerance(0.03F));
            BOOST_TEST(middle(backed, 3) == 1.0F, boost::test_tools::tolerance(1.0e-5F));
            const film::Snapshot open = render(false);
            BOOST_TEST(middle(open, 1) == 0.3F, boost::test_tools::tolerance(0.03F));
            BOOST_TEST(middle(open, 3) == 0.5F, boost::test_tools::tolerance(0.02F));
        }
    }
}

/** A deep render of a wall behind a sheet of a mode, whose samples are those of its middle. **/
std::vector<film::DeepSample> deepBehind(const Mode & mode) {
    Staged staged(1, 1024);
    card(staged, "wall", 1.0F, glowing(staged, "wall", kBehind));
    card(staged, "sheet", 0.0F, blends::sheet(staged, "sheet", mode));
    const scene::Handle out = staged.made.create("output", "picture");
    staged.made.set(out, "file", scene::Value::string("blend.exr"));
    staged.made.set(out, "format", scene::Value::string("deepexr"));
    return staged.render(nullptr).deep.at((static_cast<std::size_t>(8) * Staged::kSide) + 8U);
}

// a sheet is a sample's first hit with a chance of what it hides. A glow has no mask and no depth
// of its own, and a multiply has the share it takes
BOOST_AUTO_TEST_CASE(moya_blend_a_sheet_counts_by_how_much_it_hides_test) {
    const std::vector<film::DeepSample> glow = deepBehind(kGlow);
    BOOST_TEST_REQUIRE(glow.size() == 1U);
    BOOST_TEST(glow[0].object == channel::idOf("wall"));
    BOOST_TEST(glow[0].alpha == 1.0F, boost::test_tools::tolerance(1.0e-5F));
    const std::vector<film::DeepSample> multiply = deepBehind(Mode { .passes = glm::vec3 { 0.75F } });
    BOOST_TEST_REQUIRE(multiply.size() == 2U);
    BOOST_TEST(multiply[0].object == channel::idOf("sheet"));
    BOOST_TEST(std::fabs(multiply[0].alpha - 0.25F) < 0.05F);
    BOOST_TEST(multiply[1].object == channel::idOf("wall"));
    BOOST_TEST(multiply[1].alpha == 1.0F, boost::test_tools::tolerance(1.0e-5F));
}

};  // namespace
};  // namespace v3d::moya::tracing
