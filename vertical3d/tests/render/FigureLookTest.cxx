/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Slot.h>
#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/material/materialx/Libraries.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/render/Networks.h>
#include <vertical3d/src/scene/figure/Look.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#ifndef MOYA_RGB

namespace {

namespace figure = v3d::editor::scene::figure;
namespace moya = v3d::moya;
using Blend = v3d::animation::rig::Slot::Blend;
using figure::Paint;
using v3d::editor::test::CutOut;
using v3d::editor::test::plain;

/** How many pixels a side each paint is shown over. **/
constexpr unsigned int SIDE = 16;

/**
 * What a render shows of some paints.
 **/
struct Pictured final {
    /**
     * The colour and the alpha of one pixel.
     * @param paint which of the paints
     * @param pixel from the paint's top left
     **/
    glm::vec4 at(std::size_t paint, const glm::uvec2& pixel) const {
        const std::size_t place = ((static_cast<std::size_t>(pixel.y) * film.resolution.x) + (paint * SIDE) + pixel.x) * film.stride;
        return glm::vec4(film.values[place], film.values[place + 1], film.values[place + 2], film.values[place + 3]);
    }

    /**
     * The mean over a paint.
     **/
    glm::vec4 mean(std::size_t paint) const {
        glm::vec4 sum(0.0F);
        for (unsigned int y = 0; y < SIDE; y++) {
            for (unsigned int x = 0; x < SIDE; x++) {
                sum += at(paint, glm::uvec2(x, y));
            }
        }
        return sum / static_cast<float>(SIDE * SIDE);
    }

    moya::film::Snapshot film;
};

/**
 * The light a displayed value stands for.
 **/
float decoded(float value) {
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

/**
 * A grey, which is the same in every space of linear light.
 **/
glm::vec4 grey(float value, float alpha = 1.0F) {
    return glm::vec4(value, value, value, alpha);
}

/**
 * A paint in a mode, as a part of a figure gives it.
 **/
Paint paint(const glm::vec4& colour, Blend blend = Blend::Normal, bool lit = false, const std::optional<Paint::Picture>& picture = std::nullopt) {
    v3d::animation::rig::Part part;
    part.colour = colour;
    part.blend = blend;
    return Paint::of(part, picture, lit);
}

/**
 * Render some paints side by side, each on a square with one image, from straight in front.
 *
 * @param behind a grey the paints of one figure lie over, or none for nothing behind them
 * @param light the strength of a light that shines straight at them
 **/
Pictured rendered(const CutOut& cut, const std::vector<Paint>& paints, const std::optional<float>& behind = std::nullopt, float light = 0.0F) {
    std::vector<Paint> all = paints;
    if (behind) {
        all.push_back(paint(grey(*behind)));
    }
    std::vector<figure::Look> looks;
    v3d::editor::scene::Materials materials;
    for (const Paint& each : all) {
        looks.push_back(figure::Look::of(each));
        materials.push_back(boost::make_shared<const v3d::material::Material>(looks.back().material));
    }
    const v3d::editor::render::Networks networks = v3d::editor::render::Networks::of(materials);
    for (const std::string& fault : networks.faults()) {
        BOOST_ERROR(fault);
    }
    const std::expected<std::string, v3d::type::Failure> text = networks.text();
    BOOST_REQUIRE(text.has_value());
    const std::string document = (cut.project / "looks.mtlx").generic_string();
    std::ofstream(document, std::ios::binary) << *text;

    std::ostringstream rib;
    rib << "version 3.03\nFormat " << (paints.size() * SIDE) << ' ' << SIDE << " 1\nPixelSamples 8 8\nPixelFilter \"box\" 1 1\n"
        << "Projection \"orthographic\"\nScreenWindow 0 " << paints.size() << " 0 1\nWorldBegin\n";
    if (light > 0.0F) {
        rib << "LightSource \"distantlight\" 1 \"intensity\" [" << light << "] \"from\" [0 0 0] \"to\" [0 0 1]\n";
    }
    rib << "Attribute \"moya\" \"int figure\" [1] \"int lightless\" [1]\n";
    for (std::size_t each = 0; each < all.size(); each++) {
        const bool under = each == paints.size();
        const std::size_t left = under ? 0 : each;
        const std::size_t right = under ? paints.size() : each + 1;
        rib << "Attribute \"moya\" \"int order\" [" << (under ? 0 : 1) << "] \"int blend\" [" << (looks[each].blended ? 1 : 0) << "]\n"
            << "Bxdf \"materialx\" \"look" << each << "\" \"string file\" [\"" << document << "\"] \"string material\" [\"" << networks.all()[each].named << "\"]\n"
            << "Polygon \"P\" [" << left << " 0 1 " << right << " 0 1 " << right << " 1 1 " << left << " 1 1] \"st\" [0 0 1 0 1 1 0 1]\n";
    }
    rib << "WorldEnd\n";
    const std::string file = (cut.project / "looks.rib").generic_string();
    std::ofstream(file, std::ios::binary) << rib.str();

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    moya::device::CpuDevice device;
    moya::scene::Scene scene(moya::scene::kinds());
    moya::ri::SceneClient client(scene, logger);
    Pictured out;
    client.frame([&]() {
        scene.apply();
        out.film = moya::integrate::render(device, scene, logger, v3d::colour::Config()).value();
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> understood = reader.read(file, &client);
    BOOST_REQUIRE_MESSAGE(understood.has_value(), (understood ? std::string() : understood.error().describe()));
    BOOST_REQUIRE_EQUAL(out.film.resolution.x, paints.size() * SIDE);
    return out;
}

/**
 * Check that a mean is a grey, within the noise of a render.
 **/
void checkGrey(const glm::vec4& mean, float wanted, float within = 0.005F) {
    for (int channel = 0; channel < 3; channel++) {
        BOOST_TEST(std::abs(mean[channel] - wanted) < within, "channel " << channel << " is " << mean[channel] << " and not " << wanted);
    }
}

BOOST_AUTO_TEST_SUITE(figure_look_test)

/**
 * MaterialX holds every node a look is made of, for each mode, lit and not, with an image and a
 * dark colour and without.
 **/
BOOST_AUTO_TEST_CASE(every_look_is_a_sound_material) {
    const auto& libraries = v3d::editor::scene::look::libraries();
    BOOST_REQUIRE(libraries.has_value());
    for (const Blend blend : { Blend::Normal, Blend::Additive, Blend::Multiply, Blend::Screen }) {
        for (const bool lit : { false, true }) {
            for (int kind = 0; kind < 4; kind++) {
                const std::optional<Paint::Picture> picture = kind == 0 ? std::nullopt : std::optional(Paint::Picture{ .file = "atlas.png", .premultiplied = kind == 2 });
                Paint made = paint(glm::vec4(0.2F, 0.4F, 0.6F, 0.5F), blend, lit, picture);
                if (kind == 3) {
                    made.dark = glm::vec3(0.1F);
                }
                const figure::Look look = figure::Look::of(made);
                BOOST_CHECK_EQUAL(look.blended, blend != Blend::Normal);
                for (const std::string& fault : v3d::material::check(look.material)) {
                    BOOST_ERROR(fault);
                }
                for (const std::string& fault : v3d::material::materialx::check(look.material, *libraries)) {
                    BOOST_ERROR(fault);
                }
            }
        }
    }
}

/**
 * A paint has one name in every run, and a paint that differs in any way has another.
 **/
BOOST_AUTO_TEST_CASE(a_look_is_named_by_its_paint) {
    const Paint first = paint(grey(0.5F), Blend::Normal, false, Paint::Picture{ .file = "folder/atlas.png" });
    BOOST_CHECK_EQUAL(first.name(), Paint(first).name());
    BOOST_CHECK(first.name().starts_with("figure_atlas_"));
    std::vector<Paint> others(6, first);
    others[0].picture = Paint::Picture{ .file = "other/atlas.png" };
    others[1].picture = Paint::Picture{ .file = "folder/atlas.png", .premultiplied = true };
    others[2].colour.a = 0.5F;
    others[3].dark = glm::vec3(0.0F);
    others[4].blend = Blend::Screen;
    others[5].lit = true;
    for (const Paint& other : others) {
        BOOST_CHECK(other.name() != first.name());
        BOOST_CHECK(other != first);
    }
}

/**
 * A soft edge has the colour of the part all the way out, whether the image is stored straight
 * or premultiplied, and has the same alpha in both.
 **/
BOOST_AUTO_TEST_CASE(a_soft_edge_has_no_dark_fringe) {
    const CutOut cut("figure_look_edge");
    const glm::vec3 colour(0.8F, 0.4F, 0.2F);
    const auto alphaOf = [](const glm::uvec2& pixel) { return static_cast<float>(std::min(pixel.x, 5U)) / 5.0F; };
    const auto stored = [](const glm::vec3& value, float alpha) { return glm::u8vec4(glm::round(glm::vec4(value, alpha) * 255.0F)); };
    cut.image("straight.png", [&](const glm::uvec2& pixel) { return stored(colour, alphaOf(pixel)); });
    cut.image("premultiplied.png", [&](const glm::uvec2& pixel) { return stored(colour * alphaOf(pixel), alphaOf(pixel)); });
    const Paint straight = paint(grey(1.0F), Blend::Normal, false, Paint::Picture{ .file = (cut.project / "straight.png").generic_string() });
    const Paint premultiplied =
        paint(grey(1.0F), Blend::Normal, false, Paint::Picture{ .file = (cut.project / "premultiplied.png").generic_string(), .premultiplied = true });
    const Pictured made = rendered(cut, { paint(glm::vec4(colour, 1.0F)), straight, premultiplied });

    const glm::vec3 wanted(made.mean(0));
    BOOST_TEST(wanted.r > wanted.b);
    std::size_t soft = 0;
    for (unsigned int x = 0; x < SIDE; x++) {
        // chance decides whether a ray passes a soft pixel, so a whole column is compared
        glm::vec4 one(0.0F);
        glm::vec4 two(0.0F);
        for (unsigned int y = 0; y < SIDE; y++) {
            one += made.at(1, glm::uvec2(x, y)) / static_cast<float>(SIDE);
            two += made.at(2, glm::uvec2(x, y)) / static_cast<float>(SIDE);
        }
        BOOST_TEST_CONTEXT("column " << x) {
            BOOST_TEST(std::abs(one.a - two.a) < 0.07F);
            for (const glm::vec4& each : { one, two }) {
                if (each.a < 0.1F) {
                    continue;
                }
                soft += each.a < 0.9F ? 1U : 0U;
                for (int channel = 0; channel < 3; channel++) {
                    BOOST_TEST(std::abs((each[channel] / each.a) - wanted[channel]) < 0.03F);
                }
            }
        }
    }
    BOOST_TEST(soft >= 6U);
}

/**
 * A slot's colour and its dark colour tint an image as they do in a view, by what is displayed.
 **/
BOOST_AUTO_TEST_CASE(an_image_is_tinted_as_it_is_displayed) {
    const CutOut cut("figure_look_tint");
    cut.image("cloth.png", plain(glm::u8vec4(204U, 102U, 51U, 255U)));
    const glm::vec3 texel(0.8F, 0.4F, 0.2F);
    const glm::vec3 light(0.5F, 1.0F, 0.25F);
    const glm::vec3 dark(0.1F, 0.0F, 0.6F);
    const Paint::Picture picture{ .file = (cut.project / "cloth.png").generic_string() };
    Paint both = paint(glm::vec4(light, 1.0F), Blend::Normal, false, picture);
    both.dark = dark;
    const Pictured made = rendered(cut, { paint(glm::vec4(texel, 1.0F)), paint(grey(1.0F), Blend::Normal, false, picture), paint(glm::vec4(texel * light, 1.0F)),
                                            paint(glm::vec4(light, 1.0F), Blend::Normal, false, picture), paint(glm::vec4(glm::mix(dark, light, texel), 1.0F)), both });
    for (const std::size_t pair : { 0U, 2U, 4U }) {
        const glm::vec4 wanted = made.mean(pair);
        const glm::vec4 found = made.mean(pair + 1U);
        BOOST_TEST_CONTEXT("pair " << pair) {
            for (int channel = 0; channel < 4; channel++) {
                BOOST_TEST(std::abs(wanted[channel] - found[channel]) < 0.004F);
            }
        }
    }
    BOOST_TEST(std::abs(made.mean(2).r - made.mean(4).r) > 0.01F);
}

/**
 * Each mode adds the light and passes the share of what is behind it that it stands for, in linear
 * light, whether its colour comes from an image or not.
 **/
BOOST_AUTO_TEST_CASE(each_mode_blends_in_linear_light) {
    const CutOut cut("figure_look_modes");
    cut.image("grey.png", plain(glm::u8vec4(153U, 153U, 153U, 255U)));
    const Paint::Picture picture{ .file = (cut.project / "grey.png").generic_string() };
    const float alpha = 0.5F;
    const float adds = decoded(0.6F) * alpha;
    const float under = decoded(0.7F);
    std::vector<Paint> paints;
    std::vector<float> wanted;
    for (const auto& [blend, share, added] : { std::tuple(Blend::Normal, 1.0F - alpha, adds), std::tuple(Blend::Additive, 1.0F, adds),
             std::tuple(Blend::Multiply, adds + 1.0F - alpha, 0.0F), std::tuple(Blend::Screen, 1.0F - adds, adds) }) {
        paints.push_back(paint(grey(0.6F, alpha), blend));
        paints.push_back(paint(grey(1.0F, alpha), blend, false, picture));
        wanted.insert(wanted.end(), 2, added + (share * under));
    }
    const Pictured made = rendered(cut, paints, 0.7F);
    for (std::size_t each = 0; each < paints.size(); each++) {
        BOOST_TEST_CONTEXT("paint " << each) {
            // chance decides whether a ray passes a part that is cut out
            checkGrey(made.mean(each), wanted[each], 0.01F);
        }
    }
}

/**
 * A lit part takes the light as a matte surface does and passes what its mode does. An additive one
 * shows its own colour in any light, and an unlit figure needs none.
 **/
BOOST_AUTO_TEST_CASE(a_lit_part_takes_the_scenes_light) {
    const CutOut cut("figure_look_lit");
    const std::vector<Paint> paints{ paint(grey(1.0F), Blend::Normal, true), paint(grey(0.6F), Blend::Normal, true), paint(grey(0.6F), Blend::Screen, true),
        paint(grey(0.6F), Blend::Additive, true), paint(grey(0.6F), Blend::Multiply, true), paint(grey(0.6F)) };
    const float colour = decoded(0.6F);
    const float under = decoded(0.7F);

    const Pictured dark = rendered(cut, paints, 0.7F);
    checkGrey(dark.mean(0), 0.0F);
    checkGrey(dark.mean(1), 0.0F);
    checkGrey(dark.mean(2), (1.0F - colour) * under, 0.02F);
    checkGrey(dark.mean(3), colour + under);
    checkGrey(dark.mean(4), colour * under);
    checkGrey(dark.mean(5), colour);

    const Pictured light = rendered(cut, paints, 0.7F, 2.0F);
    const float white = light.mean(0).r;
    BOOST_TEST(white > 0.1F);
    checkGrey(light.mean(1), colour * white);
    checkGrey(light.mean(2), (colour * white) + ((1.0F - colour) * under), 0.03F);
    checkGrey(light.mean(3), colour + under);
    checkGrey(light.mean(4), colour * under);
    checkGrey(light.mean(5), colour);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

#endif
