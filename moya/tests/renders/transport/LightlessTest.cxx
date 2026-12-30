/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Blended.h>
#include <moya/tests/support/Figures.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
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

/** What stands over a floor, each marked or not. **/
using Standing = std::function<void(Staged & staged, bool marked)>;

/** What a card sends. **/
constexpr glm::vec3 kPaint { 0.8F, 0.4F, 0.2F };

/** The grey paint, whose light is exact at every wavelength. **/
constexpr float kGrey = 0.5F;

/** Every way a render finds its lights. **/
constexpr const char * kStrategies[] = { "mis", "light", "bsdf" };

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

/** The most light any pixel of a picture holds in any channel. **/
float brightest(const film::Snapshot & snapshot) {
    float out = 0.0F;
    for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(Staged::kSide); ++y) {
        for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(Staged::kSide); ++x) {
            out = std::max({ out, snapshot.at(x, y, 0), snapshot.at(x, y, 1), snapshot.at(x, y, 2) });
        }
    }
    return out;
}

/** A surface that sends a colour and reflects nothing, of an opacity. **/
scene::Handle painted(Staged & staged, const std::string & name, const glm::vec3 & colour, float opacity = 1.0F) {
    return staged.material(name,
        { { "base_color", scene::Value::colour(glm::vec3 { 0.0F }) }, { "specular_weight", scene::Value::number(0.0F) },
            { "emission_luminance", scene::Value::number(1.0F) }, { "emission_color", scene::Value::colour(colour) },
            { "geometry_opacity", scene::Value::number(opacity) } });
}

/** A matte surface of a grey. **/
scene::Handle matte(Staged & staged, const std::string & name, float grey) {
    return staged.material(name, { { "base_color", scene::Value::colour(glm::vec3 { grey }) }, { "specular_weight", scene::Value::number(0.0F) } });
}

/** A white metal of a roughness. **/
scene::Handle metal(Staged & staged, float roughness) {
    return staged.material("metal",
        { { "base_metalness", scene::Value::number(1.0F) }, { "base_color", scene::Value::colour(glm::vec3 { 1.0F }) },
            { "specular_roughness", scene::Value::number(roughness) } });
}

/** A thin pane of clear glass of a roughness. **/
scene::Handle pane(Staged & staged, float roughness) {
    return staged.material("pane",
        { { "transmission_weight", scene::Value::number(1.0F) }, { "geometry_thin_walled", scene::Value::integer(1) },
            { "specular_roughness", scene::Value::number(roughness) } });
}

/** Marks an instance as one that lights nothing, or takes the mark away. **/
void mark(Staged & staged, const scene::Handle & instance, bool marked = true) {
    staged.made.set(instance, "lightless", scene::Value::integer(marked ? 1 : 0));
}

/** Hides an instance from the camera alone. **/
void aside(Staged & staged, const scene::Handle & instance) {
    staged.made.set(instance, "camera", scene::Value::integer(0));
}

/** A picture of a floor in a scene of no light, under what stands out of the camera's sight. **/
film::Snapshot under(const char * strategy, std::int32_t depth, std::int32_t samples, bool marked, const Standing & standing) {
    Staged staged(depth, samples);
    staged.made.set(staged.options, "lightSampling", scene::Value::string(strategy));
    card(staged, "floor", 0.0F, matte(staged, "white", 0.8F));
    standing(staged, marked);
    return staged.render(nullptr);
}

/** Checks that a floor is black under what is marked, and lit under the same with no mark. **/
void black(const char * strategy, std::int32_t depth, const Standing & standing) {
    BOOST_TEST(brightest(under(strategy, depth, 64, true, standing)) == 0.0F);
    BOOST_TEST(brightest(under(strategy, depth, 64, false, standing)) > 0.01F);
}

// a floor beside a marked card in a dark scene stays black, whether the card is opaque, half clear,
// hidden behind another or adds its light as a blended sheet. The same cards with no mark light it
BOOST_AUTO_TEST_CASE(moya_lightless_a_floor_beside_it_is_black_test) {
    const std::vector<std::pair<const char *, Standing>> cards {
        { "opaque", [](Staged & staged, bool marked) {
             const scene::Handle placed = card(staged, "card", -1.0F, painted(staged, "paint", kPaint), 1.0F);
             aside(staged, placed);
             mark(staged, placed, marked);
         } },
        { "half clear", [](Staged & staged, bool marked) {
             const scene::Handle placed = card(staged, "card", -1.0F, painted(staged, "paint", kPaint, 0.5F), 1.0F);
             aside(staged, placed);
             mark(staged, placed, marked);
         } },
        { "hidden", [](Staged & staged, bool marked) {
             // both lie in one plane, where a shadow ray starts past the part in front
             const scene::Handle behind = card(staged, "card", -1.0F, painted(staged, "paint", kPaint), 1.0F);
             const scene::Handle front = card(staged, "cover", -1.0F, painted(staged, "cover", glm::vec3 { 0.1F }), 1.0F);
             std::int32_t order = 0;
             for (const scene::Handle & part : { behind, front }) {
                 figures::part(staged.made, part, 1, order++);
                 aside(staged, part);
                 mark(staged, part, marked);
             }
         } },
        { "additive", [](Staged & staged, bool marked) {
             const scene::Handle placed = card(staged, "card", -1.0F, blends::sheet(staged, "glow", Mode { .adds = kPaint }), 1.0F);
             aside(staged, placed);
             mark(staged, placed, marked);
         } }
    };
    for (const auto & [name, standing] : cards) {
        for (const char * strategy : kStrategies) {
            BOOST_TEST_CONTEXT(name << ", " << strategy) {
                black(strategy, 3, standing);
            }
        }
    }
}

// a path that has left a matte surface gathers none by way of a mirror, glass or a sheet of paper,
// and none once it has scattered in a fog
BOOST_AUTO_TEST_CASE(moya_lightless_a_matte_path_gathers_none_by_any_way_test) {
    const auto over = [](Staged & staged, bool marked, const scene::Handle & between) {
        const scene::Handle placed = card(staged, "card", -2.0F, painted(staged, "paint", kPaint));
        aside(staged, placed);
        mark(staged, placed, marked);
        aside(staged, card(staged, "between", -1.0F, between, 4.0F));
    };
    const std::vector<std::pair<const char *, Standing>> ways {
        { "smooth glass", [&over](Staged & staged, bool marked) { over(staged, marked, pane(staged, 0.0F)); } },
        { "rough glass", [&over](Staged & staged, bool marked) { over(staged, marked, pane(staged, 0.4F)); } },
        { "paper", [&over](Staged & staged, bool marked) {
             over(staged, marked, staged.material("paper",
                 { { "subsurface_weight", scene::Value::number(1.0F) }, { "subsurface_color", scene::Value::colour(glm::vec3 { 0.8F }) },
                     { "specular_weight", scene::Value::number(0.0F) }, { "geometry_thin_walled", scene::Value::integer(1) } }));
         } },
        { "mirror", [](Staged & staged, bool marked) {
             // the card faces away from the floor, towards a mirror above it
             const scene::Handle placed = card(staged, "card", -1.0F, painted(staged, "paint", kPaint), 0.5F);
             staged.made.set(placed, "doubleSided", scene::Value::integer(0));
             aside(staged, placed);
             mark(staged, placed, marked);
             aside(staged, card(staged, "mirror", -2.0F, metal(staged, 0.0F)));
         } }
    };
    for (const auto & [name, standing] : ways) {
        BOOST_TEST_CONTEXT(name) {
            black("mis", 4, standing);
        }
    }
    // paper alone, seen by the camera with the card behind it
    const auto lantern = [](bool marked) {
        Staged staged(3, 64);
        card(staged, "paper", 0.0F, staged.material("paper",
            { { "subsurface_weight", scene::Value::number(1.0F) }, { "subsurface_color", scene::Value::colour(glm::vec3 { 0.8F }) },
                { "specular_weight", scene::Value::number(0.0F) }, { "geometry_thin_walled", scene::Value::integer(1) } }));
        mark(staged, card(staged, "card", 1.0F, painted(staged, "paint", kPaint)), marked);
        return brightest(staged.render(nullptr));
    };
    BOOST_TEST(lantern(true) == 0.0F);
    BOOST_TEST(lantern(false) > 0.1F);
    // a fog beside a card, which the camera does not see
    const auto lit = [](bool marked) {
        Staged staged(3, 64);
        staged.fog("fog", 1.0F, glm::vec3 { 0.0F }, glm::vec3 { 0.0F }, glm::vec3 { 1.0F }, 0.0F);
        const scene::Handle placed = card(staged, "card", -2.0F, painted(staged, "paint", kPaint));
        aside(staged, placed);
        mark(staged, placed, marked);
        return brightest(staged.render(nullptr));
    };
    BOOST_TEST(lit(true) == 0.0F);
    BOOST_TEST(lit(false) > 0.05F);
}

/** A picture of a marked card, or of one that is not, by way of what a case puts before it. **/
film::Snapshot seen(bool marked, std::int32_t samples, const std::function<void(Staged & staged, const scene::Handle & placed)> & before) {
    Staged staged(3, samples);
    // a mark leaves nothing for a light sample to find, so the other is held to the same draws
    staged.made.set(staged.options, "lightSampling", scene::Value::string("bsdf"));
    const scene::Handle placed = card(staged, "card", 0.0F, painted(staged, "paint", glm::vec3 { kGrey }));
    mark(staged, placed, marked);
    before(staged, placed);
    return staged.render(nullptr);
}

// the camera sees a marked card's own colour, straight, in a mirror, through glass and through a
// clear fog, as it sees the card with no mark. A rough mirror and rough glass show it too
BOOST_AUTO_TEST_CASE(moya_lightless_it_is_seen_straight_and_by_way_of_mirrors_and_glass_test) {
    const auto mirrored = [](float roughness) {
        return [roughness](Staged & staged, const scene::Handle & placed) {
            // behind the camera's back, so the mirror before the camera shows it
            staged.made.set(placed, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -6.0F)));
            card(staged, "mirror", 0.0F, metal(staged, roughness));
        };
    };
    const auto glazed = [](float roughness) {
        return [roughness](Staged & staged, const scene::Handle &) { card(staged, "pane", -1.0F, pane(staged, roughness)); };
    };
    const std::vector<std::pair<const char *, std::function<void(Staged &, const scene::Handle &)>>> ways {
        { "straight", [](Staged &, const scene::Handle &) {} }, { "mirror", mirrored(0.0F) }, { "rough mirror", mirrored(0.6F) },
        { "glass", glazed(0.0F) }, { "rough glass", glazed(0.5F) },
        { "fog", [](Staged & staged, const scene::Handle &) {
             staged.fog("fog", 1.0F, glm::vec3 { 0.0F, 0.0F, -2.0F }, glm::vec3 { 0.5F }, glm::vec3 { 0.0F }, 0.0F);
         } }
    };
    for (const auto & [name, before] : ways) {
        BOOST_TEST_CONTEXT(name) {
            const film::Snapshot marked = seen(true, 16, before);
            const film::Snapshot plain = seen(false, 16, before);
            BOOST_TEST(middle(marked, 1) > 0.05F);
            for (std::uint32_t channel = 0; channel < 4; ++channel) {
                BOOST_TEST(middle(marked, channel) == middle(plain, channel));
            }
        }
    }
    BOOST_TEST(middle(seen(true, 16, ways.front().second), 1) == kGrey, boost::test_tools::tolerance(1.0e-4F));
}

// a floor that both reflects and scatters shows the reflection of a marked card and none of the
// light the card would throw on its base
BOOST_AUTO_TEST_CASE(moya_lightless_a_floor_shows_its_reflection_alone_test) {
    const auto floor = [](float base, bool marked) {
        Staged staged(1, 256);
        card(staged, "floor", 0.0F, staged.material("floor",
            { { "base_color", scene::Value::colour(glm::vec3 { base }) }, { "specular_roughness", scene::Value::number(0.3F) } }));
        const scene::Handle placed = card(staged, "card", -1.0F, painted(staged, "paint", glm::vec3 { kGrey }));
        aside(staged, placed);
        mark(staged, placed, marked);
        return middle(staged.render(nullptr), 1);
    };
    const float shone = floor(0.0F, true);
    BOOST_TEST(shone > 0.01F);
    BOOST_TEST(shone == floor(0.0F, false), boost::test_tools::tolerance(0.05F));
    BOOST_TEST(shone == floor(0.8F, true), boost::test_tools::tolerance(0.05F));
    BOOST_TEST(floor(0.8F, false) > 3.0F * shone);
}

// a surface that reflects over a subsurface shows a marked card in its reflection, as it does over
// a black base, and the walk below it takes none of the card's light
BOOST_AUTO_TEST_CASE(moya_lightless_a_subsurface_reflects_it_test) {
    const auto shown = [](float weight, bool marked) {
        Staged staged(2, 256);
        staged.made.set(staged.options, "lightSampling", scene::Value::string("bsdf"));
        const scene::Handle skin = card(staged, "skin", 0.0F, staged.material("skin",
            { { "base_color", scene::Value::colour(glm::vec3 { 0.0F }) }, { "specular_roughness", scene::Value::number(0.0F) },
                { "subsurface_weight", scene::Value::number(weight) }, { "subsurface_color", scene::Value::colour(glm::vec3 { 0.8F }) },
                { "subsurface_radius", scene::Value::number(0.05F) } }));
        // its front is turned to the camera, so what enters it is inside
        staged.made.set(skin, "transform", scene::Value::matrix(glm::rotate(glm::mat4(1.0F), glm::radians(180.0F), glm::vec3 { 0.0F, 1.0F, 0.0F })));
        const scene::Handle placed = card(staged, "card", -1.0F, painted(staged, "paint", glm::vec3 { kGrey }));
        aside(staged, placed);
        mark(staged, placed, marked);
        return middle(staged.render(nullptr), 1);
    };
    const float reflected = shown(0.0F, true);
    BOOST_TEST(reflected > 0.01F);
    BOOST_TEST(shown(1.0F, true) == reflected, boost::test_tools::tolerance(0.1F));
    BOOST_TEST(shown(1.0F, false) > 3.0F * reflected);
}

// a path that has left a matte surface gathers none past a blended sheet either
BOOST_AUTO_TEST_CASE(moya_lightless_a_matte_path_gathers_none_past_a_sheet_test) {
    black("mis", 4, [](Staged & staged, bool marked) {
        const scene::Handle placed = card(staged, "card", -2.0F, painted(staged, "paint", kPaint));
        aside(staged, placed);
        mark(staged, placed, marked);
        aside(staged, card(staged, "between", -1.0F, blends::sheet(staged, "tint", Mode { .passes = glm::vec3 { 0.5F } }), 4.0F));
    });
}

// a marked card blocks the sun by its opacity, or by the share a blended sheet does not pass, and
// adds nothing to its shadow
BOOST_AUTO_TEST_CASE(moya_lightless_it_casts_its_shadow_test) {
    const auto render = [](const std::function<scene::Handle(Staged &)> & material) {
        Staged staged(2, 256);
        card(staged, "floor", 0.0F, matte(staged, "white", 0.8F));
        const scene::Handle sun = staged.light("distantLight", "sun", "");
        staged.made.set(sun, "angle", scene::Value::number(0.0F));
        staged.made.set(sun, "transform", scene::Value::matrix(glm::rotate(glm::mat4(1.0F), glm::radians(180.0F), glm::vec3 { 0.0F, 1.0F, 0.0F })));
        if (material) {
            const scene::Handle placed = card(staged, "card", -1.0F, material(staged));
            aside(staged, placed);
            mark(staged, placed);
        }
        return staged.render(nullptr);
    };
    const float open = middle(render({}), 1);
    BOOST_TEST(open > 0.1F);
    BOOST_TEST(brightest(render([](Staged & staged) { return painted(staged, "paint", kPaint); })) == 0.0F);
    BOOST_TEST(middle(render([](Staged & staged) { return painted(staged, "paint", kPaint, 0.5F); }), 1) == 0.5F * open, boost::test_tools::tolerance(0.02F));
    const Mode screen { .adds = glm::vec3 { 0.25F }, .passes = glm::vec3 { 0.75F } };
    BOOST_TEST(middle(render([&screen](Staged & staged) { return blends::sheet(staged, "screen", screen); }), 1) == 0.75F * open,
        boost::test_tools::tolerance(0.02F));
}

// an emission a program gives is seen where the card is met and lights nothing
BOOST_AUTO_TEST_CASE(moya_lightless_a_shaded_emission_is_seen_and_lights_nothing_test) {
    const auto render = [](bool marked, bool floored) {
        Staged staged(2, 64);
        const scene::Handle paint = painted(staged, "paint", kPaint);
        const scene::Handle place = blends::node(staged.made, "place", "ND_position_vector3", {});
        const scene::Handle colour = blends::node(staged.made, "colour", "ND_convert_vector3_color3", {});
        blends::connect(staged.made, place, colour, "in");
        // what was made is found once its batch is applied
        staged.made.commit();
        staged.made.apply();
        blends::connect(staged.made, colour, *staged.made.find("shader", "paint"), "emission_color");
        const scene::Handle placed = card(staged, "card", -1.0F, paint);
        mark(staged, placed, marked);
        if (floored) {
            aside(staged, placed);
            card(staged, "floor", 0.0F, matte(staged, "white", 0.8F));
        }
        return staged.render(nullptr);
    };
    const film::Snapshot marked = render(true, false);
    const film::Snapshot plain = render(false, false);
    BOOST_TEST(brightest(marked) > 0.5F);
    BOOST_TEST(marked.values == plain.values, boost::test_tools::per_element());
    BOOST_TEST(brightest(render(true, true)) == 0.0F);
    BOOST_TEST(brightest(render(false, true)) > 0.01F);
}

// a mark on an instance of a group reaches what the group places. A mesh light that names a marked
// geometry still lights the scene, since it is a light of its own
BOOST_AUTO_TEST_CASE(moya_lightless_a_mark_reaches_into_a_group_and_leaves_a_mesh_light_test) {
    const Standing grouped = [](Staged & staged, bool marked) {
        const scene::Handle group = staged.made.create("group", "group");
        const scene::Handle placed = card(staged, "card", 0.0F, painted(staged, "paint", kPaint), 1.0F);
        aside(staged, placed);
        staged.made.set(placed, "group", scene::Value::handle(group));
        mark(staged, instanced(staged.made, "group", group, {}, moved(0.0F, 0.0F, -1.0F)), marked);
    };
    black("mis", 2, grouped);
    const Standing named = [](Staged & staged, bool marked) {
        const scene::Handle placed = card(staged, "card", -1.0F, matte(staged, "black", 0.0F), 1.0F);
        aside(staged, placed);
        mark(staged, placed, marked);
        staged.made.commit();
        staged.made.apply();
        staged.made.set(staged.light("meshLight", "lamp", ""), "geometry", scene::Value::handle(*staged.made.find("mesh", "card")));
    };
    const film::Snapshot marked = under("mis", 2, 16, true, named);
    BOOST_TEST(brightest(marked) > 0.01F);
    BOOST_TEST(marked.values == under("mis", 2, 16, false, named).values, boost::test_tools::per_element());
}

};  // namespace
};  // namespace v3d::moya::tracing
