/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/figure/Shown.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::scene::figure;
namespace rig = v3d::animation::rig;
using Blend = rig::Slot::Blend;

/** The slots of the figure, by their places in its setup draw order. **/
constexpr std::uint16_t BACK = 0;
constexpr std::uint16_t MASK = 1;
constexpr std::uint16_t BODY = 2;
constexpr std::uint16_t SLEEVE = 3;
constexpr std::uint16_t SPARE = 4;

/**
 * A figure with every kind of drawn part. A clip covers the body, a strip that bends between two
 * joints and a mesh linked to it. The clip keeps what is left of the line x = 0. A region behind
 * the clip is not cut. The back and the body show the same image.
 **/
rig::Rig puppet() {
    rig::Rig made;
    made.name = "Doll";
    made.joints = { { .name = "root" }, { .name = "arm", .parent = 0, .translation = glm::vec2(0.0F, 1.0F) } };
    made.images = { { .texture = "atlas.png", .min = glm::vec2(0.0F, 0.5F), .max = glm::vec2(0.5F, 1.0F) }, { .texture = "cloth.png" } };
    made.slots = { { .name = "back", .joint = 0, .names = { "back" }, .attachment = 0 }, { .name = "mask", .joint = 0, .names = { "mask" }, .attachment = 0 },
        { .name = "body", .joint = 0, .names = { "body" }, .attachment = 0 }, { .name = "sleeve", .joint = 0, .names = { "sleeve" }, .attachment = 0 },
        { .name = "spare", .joint = 0, .names = { "spare" }, .attachment = 0, .colour = glm::vec4(0.5F, 1.0F, 1.0F, 1.0F) } };
    const rig::attachment::Region region{ .size = glm::vec2(2.0F), .images = { .images = { 0 } } };
    rig::attachment::Mesh strip{ .uvs = { glm::vec2(0.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 0.0F) },
        .triangles = { 0, 1, 2, 0, 2, 3 }, .images = { .images = { 1 } } };
    strip.vertices.positions = { glm::vec2(-1.0F, 0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F, 2.0F), glm::vec2(-1.0F, 2.0F) };
    strip.vertices.influences = { { { .joint = 0, .weight = 1.0F } }, { { .joint = 0, .weight = 1.0F } }, { { .joint = 1, .weight = 1.0F } },
        { { .joint = 0, .weight = 0.5F }, { .joint = 1, .weight = 0.5F } } };
    rig::attachment::Clipping clip{ .end = SPARE };
    clip.vertices.positions = { glm::vec2(-5.0F), glm::vec2(0.0F, -5.0F), glm::vec2(0.0F, 5.0F), glm::vec2(-5.0F, 5.0F) };
    made.attachments = { region, clip, region, strip, rig::attachment::LinkedMesh{ .source = 3, .images = { .images = { 1 } } } };
    made.skins = { { .name = "default", .attachments = { { { BACK, 0 }, 0 }, { { MASK, 0 }, 1 }, { { BODY, 0 }, 2 }, { { SLEEVE, 0 }, 3 }, { { SPARE, 0 }, 4 } } } };
    return made;
}

/**
 * A figure as it is shown in a pose.
 **/
figure::Shown shown(const rig::Rig& from, const rig::Pose& pose, const glm::mat4& world = glm::mat4(1.0F)) {
    figure::Shown made{ .figure = 7, .rig = boost::make_shared<rig::Rig>(from), .order = pose.order, .world = world };
    rig::parts(from, pose, 0, &made.parts);
    return made;
}

/**
 * Finds every image in a folder.
 **/
std::optional<figure::Paint::Picture> located(const std::string& texture) {
    return figure::Paint::Picture{ .file = "folder/" + texture };
}

/**
 * The surface of a slot, which has to have one.
 **/
boost::shared_ptr<const figure::Surface> of(const figure::Surfaces::Made& surfaces, const std::string& slot) {
    const auto found = std::ranges::find_if(surfaces, [&slot](const auto& each) { return each->slot == slot; });
    BOOST_REQUIRE_MESSAGE(found != surfaces.end(), slot);
    return *found;
}

/**
 * The area of a surface's triangles.
 **/
float area(const figure::Surface& surface) {
    float sum = 0.0F;
    for (std::size_t corner = 0; corner + 2 < surface.indices.size(); corner += 3) {
        const std::array<glm::vec3, 3> at{ surface.points.at(surface.indices[corner]), surface.points.at(surface.indices[corner + 1]),
            surface.points.at(surface.indices[corner + 2]) };
        sum += glm::length(glm::cross(at[1] - at[0], at[2] - at[0])) / 2.0F;
    }
    return sum;
}

bool near(const glm::vec3& one, const glm::vec3& two) {
    return glm::distance(one, two) < 1e-5F;
}

BOOST_AUTO_TEST_SUITE(figure_surfaces_test)

/**
 * Each part that is not cut is the mesh of the part it came from, in the world, for a figure that
 * is turned and an arm that bends its strip.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_a_mesh_in_the_figures_plane) {
    rig::Rig from = puppet();
    from.skins.front().attachments.erase({ MASK, 0 });
    rig::Pose pose = rig::rest(from);
    pose.joints[1].rotation = glm::radians(40.0F);
    const glm::mat4 world = glm::rotate(glm::translate(glm::mat4(1.0F), glm::vec3(10.0F, 2.0F, -3.0F)), glm::radians(70.0F), glm::normalize(glm::vec3(1.0F, 2.0F, 0.5F)));
    const figure::Shown given = shown(from, pose, world);
    BOOST_REQUIRE_EQUAL(given.parts.size(), 4U);

    figure::Surfaces surfaces(located);
    const figure::Surfaces::Made& made = surfaces.of({ given });
    BOOST_REQUIRE_EQUAL(made.size(), given.parts.size());
    const std::vector<std::string> names{ "back", "body", "sleeve", "spare" };
    const std::vector<std::int32_t> places{ BACK, BODY, SLEEVE, SPARE };
    for (std::size_t each = 0; each < made.size(); each++) {
        const figure::Surface& surface = *made[each];
        const rig::Part& part = given.parts[each];
        BOOST_TEST_CONTEXT(names[each]) {
            BOOST_CHECK_EQUAL(surface.slot, names[each]);
            BOOST_CHECK_EQUAL(surface.owner, "Doll");
            BOOST_CHECK_EQUAL(surface.figure, 7);
            BOOST_CHECK_EQUAL(surface.order, places[each]);
            BOOST_CHECK(std::ranges::equal(surface.indices, part.indices));
            BOOST_REQUIRE_EQUAL(surface.points.size(), part.positions.size());
            BOOST_REQUIRE_EQUAL(surface.uvs.size(), part.uvs.size());
            for (std::size_t point = 0; point < part.positions.size(); point++) {
                BOOST_CHECK(near(surface.points[point], glm::vec3(world * glm::vec4(part.positions[point], 0.0F, 1.0F))));
                BOOST_CHECK(near(glm::vec3(surface.uvs[point], 0.0F), glm::vec3(part.uvs[point].x, 1.0F - part.uvs[point].y, 0.0F)));
            }
        }
    }
}

/**
 * The number of a part is its slot's place in the pose's order, so one that is not shown leaves the
 * numbers of the others alone.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_numbered_by_the_draw_order) {
    const rig::Rig from = puppet();
    rig::Pose pose = rig::rest(from);
    pose.order = { SPARE, BACK, SLEEVE, MASK, BODY };
    pose.slots[BACK].attachment = -1;
    figure::Surfaces surfaces(located);
    const figure::Surfaces::Made& made = surfaces.of({ shown(from, pose) });
    BOOST_REQUIRE_EQUAL(made.size(), 3U);
    BOOST_CHECK_EQUAL(made[0]->slot, "spare");
    BOOST_CHECK_EQUAL(made[0]->order, 0);
    BOOST_CHECK_EQUAL(made[1]->slot, "sleeve");
    BOOST_CHECK_EQUAL(made[1]->order, 2);
    BOOST_CHECK_EQUAL(made[2]->slot, "body");
    BOOST_CHECK_EQUAL(made[2]->order, 4);
}

/**
 * A clip leaves the part of each mesh on the side it keeps, with the image where it was. What is
 * drawn before the clip is whole, and a part the clip leaves nothing of has no surface.
 **/
BOOST_AUTO_TEST_CASE(a_clip_cuts_the_meshes) {
    rig::Rig from = puppet();
    for (const bool outside : { false, true }) {
        BOOST_TEST_CONTEXT("outside " << outside) {
            std::get<rig::attachment::Clipping>(from.attachments[1]).outside = outside;
            const float side = outside ? 1.0F : -1.0F;
            const glm::mat4 world = glm::rotate(glm::mat4(1.0F), glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F));
            figure::Surfaces surfaces(located);
            const figure::Surfaces::Made& made = surfaces.of({ shown(from, rig::rest(from), world) });
            BOOST_REQUIRE_EQUAL(made.size(), 4U);
            BOOST_TEST(area(*of(made, "back")) == 4.0F, boost::test_tools::tolerance(1e-4F));
            for (const std::string slot : { "body", "sleeve", "spare" }) {
                const figure::Surface& surface = *of(made, slot);
                BOOST_TEST(area(surface) == 2.0F, boost::test_tools::tolerance(1e-4F));
                BOOST_REQUIRE_EQUAL(surface.uvs.size(), surface.points.size());
                for (std::size_t point = 0; point < surface.points.size(); point++) {
                    // the figure's x runs up the world's y after its quarter turn
                    const float x = surface.points[point].y;
                    BOOST_CHECK(x * side > -1e-5F);
                    const float across = slot == "body" ? 0.5F : 1.0F;
                    BOOST_CHECK(std::abs(surface.uvs[point].x - (((x + 1.0F) / 2.0F) * across)) < 1e-5F);
                }
            }
        }
    }
    std::get<rig::attachment::Clipping>(from.attachments[1]).vertices.positions = { glm::vec2(-9.0F), glm::vec2(-8.0F, -9.0F), glm::vec2(-8.0F) };
    std::get<rig::attachment::Clipping>(from.attachments[1]).outside = false;
    figure::Surfaces surfaces(located);
    BOOST_CHECK_EQUAL(surfaces.of({ shown(from, rig::rest(from)) }).size(), 1U);
}

/**
 * A clip whose polygon crosses itself leaves the parts whole, as a view does.
 **/
BOOST_AUTO_TEST_CASE(a_clip_that_is_refused_cuts_nothing) {
    rig::Rig from = puppet();
    std::get<rig::attachment::Clipping>(from.attachments[1]).vertices.positions = { glm::vec2(-1.0F), glm::vec2(0.0F, 1.0F), glm::vec2(0.0F, -1.0F),
        glm::vec2(-1.0F, 1.0F) };
    figure::Surfaces surfaces(located);
    const figure::Surfaces::Made& made = surfaces.of({ shown(from, rig::rest(from)) });
    BOOST_REQUIRE_EQUAL(made.size(), 4U);
    BOOST_TEST(area(*of(made, "body")) == 4.0F, boost::test_tools::tolerance(1e-4F));
}

/**
 * Parts with one image, colour and mode share a material, in one figure and across two. Another
 * colour, mode or image gives another.
 **/
BOOST_AUTO_TEST_CASE(parts_painted_alike_share_a_look) {
    const rig::Rig from = puppet();
    const figure::Shown one = shown(from, rig::rest(from));
    figure::Shown two = one;
    two.figure = 9;
    figure::Surfaces surfaces(located);
    const figure::Surfaces::Made& made = surfaces.of({ one, two });
    BOOST_REQUIRE_EQUAL(made.size(), 8U);
    // the atlas, the cloth and the cloth in the spare's colour
    BOOST_CHECK_EQUAL(surfaces.looks(), 3U);
    BOOST_CHECK(of(made, "back")->look == of(made, "body")->look);
    BOOST_CHECK(of(made, "sleeve")->look != of(made, "spare")->look);
    std::set<std::string> names;
    for (std::size_t each = 0; each < made.size(); each++) {
        BOOST_CHECK(made[each]->look == made[(each + 4) % 8]->look);
        BOOST_CHECK_EQUAL(made[each]->figure, each < 4 ? 7 : 9);
        names.insert(made[each]->look->material.name);
    }
    BOOST_CHECK_EQUAL(names.size(), 3U);

    rig::Rig blended = from;
    blended.slots[BODY].blend = Blend::Screen;
    BOOST_CHECK(of(surfaces.of({ shown(blended, rig::rest(blended)) }), "back")->look != of(surfaces.of({ shown(blended, rig::rest(blended)) }), "body")->look);
    BOOST_CHECK_EQUAL(surfaces.looks(), 4U);
}

/**
 * A joint that turns makes the parts it moves again and no other, and makes no material. A look
 * nothing has any more is let go.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_kept_while_it_does_not_change) {
    const rig::Rig from = puppet();
    rig::Pose pose = rig::rest(from);
    figure::Surfaces surfaces(located);
    const figure::Surfaces::Made first = surfaces.of({ shown(from, pose) });
    BOOST_CHECK(surfaces.of({ shown(from, pose) }) == first);

    pose.joints[1].rotation = 0.5F;
    const figure::Surfaces::Made second = surfaces.of({ shown(from, pose) });
    BOOST_REQUIRE_EQUAL(second.size(), first.size());
    BOOST_CHECK(of(second, "back") == of(first, "back"));
    BOOST_CHECK(of(second, "body") == of(first, "body"));
    BOOST_CHECK(of(second, "sleeve") != of(first, "sleeve"));
    BOOST_CHECK(of(second, "sleeve")->look == of(first, "sleeve")->look);
    BOOST_CHECK_EQUAL(surfaces.looks(), 3U);
}

/**
 * Every part of a figure in its own colours is marked to light nothing. A lit figure's glows are.
 **/
BOOST_AUTO_TEST_CASE(what_shows_its_own_colours_lights_nothing) {
    rig::Rig from = puppet();
    from.slots[BODY].blend = Blend::Additive;
    from.slots[SLEEVE].blend = Blend::Screen;
    from.slots[SPARE].blend = Blend::Multiply;
    figure::Surfaces surfaces(located);
    for (const boost::shared_ptr<const figure::Surface>& surface : surfaces.of({ shown(from, rig::rest(from)) })) {
        BOOST_CHECK(surface->lightless);
    }
    from.lit = true;
    const figure::Surfaces::Made& lit = surfaces.of({ shown(from, rig::rest(from)) });
    BOOST_CHECK(!of(lit, "back")->lightless);
    BOOST_CHECK(of(lit, "body")->lightless);
    BOOST_CHECK(of(lit, "sleeve")->lightless);
    BOOST_CHECK(!of(lit, "spare")->lightless);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
