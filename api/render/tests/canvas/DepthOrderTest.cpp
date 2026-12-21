/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/DepthOrder.h>
#include <api/render/realtime/canvas/PolygonClip.h>
#include <api/render/realtime/canvas/World.h>

#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <cmath>

#include <boost/test/unit_test.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::render::realtime::canvas::DepthOrder;
using v3d::render::realtime::resource::TextureHandle;

namespace canvas = v3d::render::realtime::canvas;

namespace {

constexpr glm::vec4 white(1.0F, 1.0F, 1.0F, 1.0F);

// the two triangles of square()
constexpr std::array<uint32_t, 6> squareIndices{ 0, 1, 2, 2, 3, 0 };

/**
 * A unit square on the ground plane, so the first vertex a quad writes says which quad it was.
 **/
canvas::World::Corners tile(float x, float z) {
    return {
        glm::vec3(x, 0.0F, z),
        glm::vec3(x + 1.0F, 0.0F, z),
        glm::vec3(x + 1.0F, 0.0F, z + 1.0F),
        glm::vec3(x, 0.0F, z + 1.0F)
    };
}

/**
 * @return the x of the first corner of the nth quad the canvas holds
 **/
float quadAt(const canvas::World& canvas, std::size_t n) {
    return canvas.vertices()[n * 4].position.x;
}

/**
 * Two triangles over a unit square at x on the ground plane, so the first point says which list
 * it was.
 **/
std::array<canvas::World::Point, 4> square(float x) {
    return { {
        { .position = glm::vec3(x, 0.0F, 0.0F), .uv = glm::vec2(0.0F) },
        { .position = glm::vec3(x + 1.0F, 0.0F, 0.0F), .uv = glm::vec2(1.0F, 0.0F) },
        { .position = glm::vec3(x + 1.0F, 0.0F, 1.0F), .uv = glm::vec2(1.0F) },
        { .position = glm::vec3(x, 0.0F, 1.0F), .uv = glm::vec2(0.0F, 1.0F) } } };
}

BOOST_AUTO_TEST_SUITE(depth_order_test)

/**
 * Quads added nearest first come out furthest first, which is the order a painter draws in.
 **/
BOOST_AUTO_TEST_CASE(quads_come_out_furthest_first) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.quad(2.0F, tile(1.0F, 0.0F), white);
    order.quad(3.0F, tile(2.0F, 0.0F), white);

    canvas::World canvas;
    order.into(&canvas);

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 12U);
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 2.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 2), 0.0F);
}

/**
 * Equal keys with alternating textures are grouped by texture, so the canvas makes two batches
 * where submission order would make four.
 **/
BOOST_AUTO_TEST_CASE(equal_keys_are_grouped_by_texture) {
    const TextureHandle firstTexture(1);
    const TextureHandle secondTexture(2);
    DepthOrder order;
    order.quad(5.0F, tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, firstTexture);
    order.quad(5.0F, tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, secondTexture);
    order.quad(5.0F, tile(2.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, firstTexture);
    order.quad(5.0F, tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, secondTexture);

    canvas::World canvas;
    order.into(&canvas);

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK(canvas.batches()[0].texture == firstTexture);
    BOOST_CHECK(canvas.batches()[1].texture == secondTexture);
}

/**
 * A picture keeps its paint through the sort. At equal keys and one texture, pictures sort by the
 * pipeline that draws them. Normal and additive ones meet in one batch, and a multiply and a
 * two-coloured one each make one more, whatever order they were added in.
 **/
BOOST_AUTO_TEST_CASE(equal_keys_are_grouped_by_how_they_are_painted) {
    const TextureHandle texture(1);
    const canvas::World::Paint additive{.colour = white, .blend = canvas::World::Blend::Additive};
    const canvas::World::Paint multiply{.colour = white, .blend = canvas::World::Blend::Multiply};
    const canvas::World::Paint dark{.colour = white, .dark = glm::vec3(0.5F)};
    DepthOrder order;
    order.quad(5.0F, tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), multiply, texture);
    order.quad(5.0F, tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, texture);
    order.triangles(5.0F, square(2.0F), squareIndices, dark, texture);
    order.quad(5.0F, tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), additive, texture);
    order.quad(5.0F, tile(4.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), multiply, texture);

    canvas::World canvas;
    order.into(&canvas);

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 3U);
    BOOST_TEST((canvas.batches()[0].blend == canvas::World::Blend::Normal));
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, 12U);
    BOOST_TEST((canvas.batches()[1].blend == canvas::World::Blend::Multiply));
    BOOST_CHECK_EQUAL(canvas.batches()[1].indices, 12U);
    BOOST_TEST(canvas.batches()[2].dark);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 16U);
    // the normal quad, then the additive one with its alpha 0
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 3.0F);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].colour.a, 0.0F);
    BOOST_REQUIRE_EQUAL(canvas.darkVertices().size(), 4U);
    BOOST_TEST((canvas.darkVertices()[0].dark == glm::vec3(0.5F)));
}

/**
 * Equal keys and one texture keep the order they were added in, so a caller that gets its
 * keys equal on purpose still decides what is on top.
 **/
BOOST_AUTO_TEST_CASE(exact_equals_keep_their_submission_order) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.quad(1.0F, tile(1.0F, 0.0F), white);
    order.quad(1.0F, tile(2.0F, 0.0F), white);

    canvas::World canvas;
    order.into(&canvas);

    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 0.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 2), 2.0F);
    BOOST_CHECK_EQUAL(canvas.batches().size(), 1U);
}

/**
 * What a DepthOrder hands to a canvas goes through the canvas's transform like anything else
 * added to it.
 **/
BOOST_AUTO_TEST_CASE(the_canvas_transform_applies) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);

    canvas::World canvas;
    canvas.translate(glm::vec3(10.0F, 0.0F, 0.0F));
    order.into(&canvas);

    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 10.0F);
}

/**
 * A depth order handed to a tinted canvas is tinted, since it adds through the canvas. One
 * tint therefore covers every sprite and particle a frame sorts. The colour is premultiplied,
 * as every picture's is.
 **/
BOOST_AUTO_TEST_CASE(an_order_handed_to_a_tinted_canvas_is_tinted) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), glm::vec4(1.0F, 1.0F, 1.0F, 0.5F));

    canvas::World canvas;
    canvas.tint(glm::vec4(0.25F, 0.5F, 1.0F, 1.0F));
    order.into(&canvas);

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
    BOOST_TEST((canvas.vertices()[0].colour == glm::vec4(0.125F, 0.25F, 0.5F, 0.5F)));
}

/**
 * A key that is not a number is drawn after every key that is, and the rest keep their order.
 **/
BOOST_AUTO_TEST_CASE(a_key_that_is_not_a_number_is_drawn_last) {
    DepthOrder order;
    order.quad(std::nanf(""), tile(0.0F, 0.0F), white);
    order.quad(1.0F, tile(1.0F, 0.0F), white);
    order.quad(std::nanf(""), tile(2.0F, 0.0F), white);
    order.quad(2.0F, tile(3.0F, 0.0F), white);

    canvas::World canvas;
    order.into(&canvas);

    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 3.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 2), 0.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 3), 2.0F);
}

/**
 * A glyph sorts among quads by its key, and comes out as a glyph.
 **/
BOOST_AUTO_TEST_CASE(a_glyph_is_sorted_with_the_quads) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    const canvas::World::Glyph glyph{ .bands = 3, .curveTexture = v3d::render::realtime::resource::TextureHandle(1),
        .bandTexture = v3d::render::realtime::resource::TextureHandle(2) };
    order.glyph(2.0F, tile(1.0F, 0.0F), glyph, white);

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 1.0F);
    BOOST_CHECK(canvas.batches()[0].bands.valid());
    BOOST_CHECK_EQUAL(canvas.vertices()[0].glyph, 3U);
}

/**
 * At equal keys, effects drawn from fields come before the glyphs they lie beneath, whatever
 * order they were added in and whatever their textures, and a lower layer before a higher.
 * A field further away is still drawn before them all.
 **/
BOOST_AUTO_TEST_CASE(fields_lie_beneath_glyphs_by_layer) {
    DepthOrder order;
    const canvas::World::Glyph glyph{ .bands = 3, .curveTexture = v3d::render::realtime::resource::TextureHandle(1),
        .bandTexture = v3d::render::realtime::resource::TextureHandle(2) };
    const glm::vec2 none(0.0F);
    order.glyph(1.0F, tile(0.0F, 0.0F), glyph, white);
    order.field(1.0F, 1, tile(1.0F, 0.0F), none, none, white, v3d::render::realtime::resource::TextureHandle(9), 11);
    order.field(1.0F, 0, tile(2.0F, 0.0F), none, none, white, v3d::render::realtime::resource::TextureHandle(8), 10);
    order.field(2.0F, 1, tile(3.0F, 0.0F), none, none, white, v3d::render::realtime::resource::TextureHandle(9), 12);

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 16U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].glyph, 12U);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].glyph, 10U);
    BOOST_CHECK_EQUAL(canvas.vertices()[8].glyph, 11U);
    BOOST_CHECK_EQUAL(canvas.vertices()[12].glyph, 3U);
    BOOST_CHECK(canvas.batches()[0].field);
    BOOST_CHECK(canvas.batches().back().bands.valid());
}

/**
 * A field's contrast comes through the sort to the canvas.
 **/
BOOST_AUTO_TEST_CASE(a_field_keeps_its_contrast) {
    DepthOrder order;
    order.field(1.0F, 0, tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, v3d::render::realtime::resource::TextureHandle(8), 10, 0.5F);
    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].contrast, 0.5F);
}

/**
 * A triangle list sorts among quads by its key, and reaches the canvas with its points and
 * indices.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_list_sorts_by_its_key) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.triangles(3.0F, square(5.0F), squareIndices, white, TextureHandle(1));
    order.quad(2.0F, tile(1.0F, 0.0F), white);
    BOOST_CHECK_EQUAL(order.size(), 3U);

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 12U);
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 5.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 2), 0.0F);
    BOOST_REQUIRE_EQUAL(canvas.indices().size(), 18U);
    BOOST_CHECK_EQUAL(canvas.indices()[4], 3U);
    BOOST_CHECK(canvas.batches()[0].texture == TextureHandle(1));

    // a list World would refuse leaves no entry
    order.triangles(3.0F, square(5.0F), std::array<uint32_t, 2>{ 0, 1 }, white, TextureHandle(1));
    BOOST_CHECK_EQUAL(order.size(), 3U);
}

/**
 * A group of two textures sorted among single quads stays whole and in the order its parts were
 * added. Grouping by texture would draw its far arm over its body. At its key it sorts as its
 * first part would, so it comes before the untextured quads there.
 **/
BOOST_AUTO_TEST_CASE(a_group_stays_whole_and_in_order) {
    const TextureHandle body(2);
    const TextureHandle arm(1);
    DepthOrder order;
    order.quad(4.0F, tile(0.0F, 0.0F), white);
    order.group(4.0F);
    order.quad(0.0F, tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, arm);    // the far arm
    order.triangles(9.0F, square(2.0F), squareIndices, white, body);                          // the body, bent
    order.quad(0.0F, tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, arm);    // the near arm
    order.close();
    order.quad(4.0F, tile(4.0F, 0.0F), white);
    order.quad(5.0F, tile(5.0F, 0.0F), white);
    order.quad(3.0F, tile(6.0F, 0.0F), white);
    BOOST_CHECK_EQUAL(order.size(), 7U);

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 28U);
    const std::array<float, 7> expected{ 5.0F, 1.0F, 2.0F, 3.0F, 0.0F, 4.0F, 6.0F };
    for (std::size_t item = 0; item < expected.size(); item++) {
        BOOST_CHECK_EQUAL(quadAt(canvas, item), expected[item]);
    }
    // the arm's texture is cut around the body rather than merged across it
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 5U);
    BOOST_CHECK(canvas.batches()[1].texture == arm);
    BOOST_CHECK(canvas.batches()[2].texture == body);
    BOOST_CHECK(canvas.batches()[3].texture == arm);
}

/**
 * Two groups at one key do not interleave, whatever their textures. Each sorts as its first entry
 * would, so the second group opened is drawn first here. Opening it closed the first.
 **/
BOOST_AUTO_TEST_CASE(two_groups_at_one_key_do_not_interleave) {
    const TextureHandle first(1);
    const TextureHandle second(2);
    DepthOrder order;
    order.group(1.0F);
    order.quad(1.0F, tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, second);
    order.quad(1.0F, tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, first);
    order.group(1.0F);
    order.quad(1.0F, tile(2.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, first);
    order.quad(1.0F, tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, second);
    order.close();

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 16U);
    const std::array<float, 4> expected{ 2.0F, 3.0F, 0.0F, 1.0F };
    for (std::size_t item = 0; item < expected.size(); item++) {
        BOOST_CHECK_EQUAL(quadAt(canvas, item), expected[item]);
    }
    // one group's last run and the other's first meet and share a texture, so they merge
    BOOST_CHECK_EQUAL(canvas.batches().size(), 3U);
}

/**
 * A group whose first entry is an effect is not put beneath another entry's effects at its key,
 * since the whole figure would go with it.
 **/
BOOST_AUTO_TEST_CASE(a_group_is_not_sorted_as_a_field) {
    DepthOrder order;
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.group(1.0F);
    order.field(1.0F, 0, tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, TextureHandle(8), 10);
    order.quad(1.0F, tile(2.0F, 0.0F), white);
    order.close();
    order.field(1.0F, 0, tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, TextureHandle(8), 10);

    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 16U);
    // the single field first, then the group by its first entry's texture, then the white quad
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 3.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 1), 1.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 2), 2.0F);
    BOOST_CHECK_EQUAL(quadAt(canvas, 3), 0.0F);
}

/**
 * Clearing drops a group's entries and the group left open, so the next frame's entries sort
 * by their own keys.
 **/
BOOST_AUTO_TEST_CASE(clearing_drops_groups_and_an_open_group) {
    DepthOrder order;
    order.group(1.0F);
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.triangles(1.0F, square(1.0F), squareIndices, white, TextureHandle(1));
    BOOST_CHECK_EQUAL(order.size(), 2U);
    order.clear();
    BOOST_CHECK_EQUAL(order.size(), 0U);

    order.quad(1.0F, tile(0.0F, 0.0F), white);
    order.quad(2.0F, tile(1.0F, 0.0F), white);
    canvas::World canvas;
    order.into(&canvas);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    BOOST_CHECK_EQUAL(quadAt(canvas, 0), 1.0F);
}

/**
 * A clip in a group cuts the group's entries after it and none before it, and ends with the
 * group, so an entry outside the group is drawn whole. A clip with no group open is refused.
 **/
BOOST_AUTO_TEST_CASE(a_clip_lives_in_its_group) {
    using v3d::render::realtime::canvas::PolygonClip;
    // the half of the ground plane's first tile nearer x = 0, in the plane the tiles lie in
    const std::array<glm::vec2, 4> half{ glm::vec2(-1.0F, -1.0F), glm::vec2(0.5F, -1.0F), glm::vec2(0.5F, 2.0F), glm::vec2(-1.0F, 2.0F) };
    const glm::mat4 ground = glm::rotate(glm::mat4(1.0F), glm::radians(90.0F), glm::vec3(1.0F, 0.0F, 0.0F));

    DepthOrder order;
    BOOST_CHECK(!order.clip(half, PolygonClip::Keep::Inside, ground));
    order.group(2.0F);
    order.quad(2.0F, tile(0.0F, 0.0F), white);
    BOOST_REQUIRE(order.clip(half, PolygonClip::Keep::Inside, ground));
    order.quad(2.0F, tile(0.0F, 0.0F), white);
    order.close();
    order.quad(1.0F, tile(0.0F, 0.0F), white);
    BOOST_CHECK_EQUAL(order.size(), 3U);

    canvas::World canvas;
    order.into(&canvas);
    // the first and last quads whole, and the clipped one up to x = 0.5
    BOOST_REQUIRE_GT(canvas.vertices().size(), 8U);
    float widest = 0.0F;
    for (std::size_t vertex = 4; vertex + 4 < canvas.vertices().size(); vertex++) {
        widest = std::max(widest, canvas.vertices()[vertex].position.x);
    }
    BOOST_CHECK_CLOSE(widest, 0.5F, 0.001F);
    BOOST_CHECK_EQUAL(canvas.vertices().back().position.x, 0.0F);
    BOOST_CHECK_EQUAL(canvas.vertices()[canvas.vertices().size() - 3].position.x, 1.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
