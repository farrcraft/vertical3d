/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/PolygonClip.h>
#include <api/render/realtime/canvas/World.h>

#include <cstddef>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

constexpr glm::vec4 white(1.0F, 1.0F, 1.0F, 1.0F);
constexpr glm::vec4 red(1.0F, 0.0F, 0.0F, 1.0F);

/**
 * A unit square lying on the ground plane, in the perimeter order grid::tileCorners uses.
 **/
v3d::render::realtime::canvas::World::Corners tile(float x, float z) {
    return {
        glm::vec3(x, 0.0F, z),
        glm::vec3(x + 1.0F, 0.0F, z),
        glm::vec3(x + 1.0F, 0.0F, z + 1.0F),
        glm::vec3(x, 0.0F, z + 1.0F)
    };
}

v3d::render::realtime::resource::TextureHandle handle(uint32_t id) {
    return v3d::render::realtime::resource::TextureHandle(id);
}

/**
 * A square standing upright in the plane z = 0, two units across, its uvs running from 0 to 1.
 **/
v3d::render::realtime::canvas::World::Corners upright() {
    return {
        glm::vec3(0.0F, 0.0F, 0.0F),
        glm::vec3(2.0F, 0.0F, 0.0F),
        glm::vec3(2.0F, 2.0F, 0.0F),
        glm::vec3(0.0F, 2.0F, 0.0F)
    };
}

/**
 * @return the area of every triangle in a canvas, measured in the plane z = 0
 **/
float drawnArea(const v3d::render::realtime::canvas::World& canvas) {
    float total = 0.0F;
    const auto& vertices = canvas.vertices();
    const auto& indices = canvas.indices();
    for (std::size_t first = 0; first + 2 < indices.size(); first += 3) {
        const glm::vec3& one = vertices[indices[first]].position;
        const glm::vec3& two = vertices[indices[first + 1]].position;
        const glm::vec3& three = vertices[indices[first + 2]].position;
        total += std::abs(((two.x - one.x) * (three.y - one.y)) - ((two.y - one.y) * (three.x - one.x))) / 2.0F;
    }
    return total;
}

BOOST_AUTO_TEST_SUITE(worldcanvas_test)

/**
 * A canvas nothing has been drawn on produces no draw at all, so a frame with no world quads
 * in it costs neither an upload nor an item.
 **/
BOOST_AUTO_TEST_CASE(an_empty_canvas_has_nothing_to_draw) {
    const v3d::render::realtime::canvas::World canvas;

    BOOST_CHECK(canvas.empty());
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 0);
    BOOST_CHECK_EQUAL(canvas.batches().size(), 0);
}

/**
 * A quad is four vertices and six indices, fanned from the first corner so that the corners
 * come out in the order they were given.
 **/
BOOST_AUTO_TEST_CASE(a_quad_is_four_world_vertices_and_two_triangles) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), white);

    BOOST_CHECK(!canvas.empty());
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4);
    BOOST_REQUIRE_EQUAL(canvas.indices().size(), 6);

    // the position is a world position and keeps all three of its components
    BOOST_CHECK_CLOSE(canvas.vertices()[2].position.x, 1.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[2].position.y, 0.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[2].position.z, 1.0F, 0.001F);

    const std::vector<uint32_t> expected = {0, 1, 2, 2, 3, 0};
    for (std::size_t index = 0; index < expected.size(); index++) {
        BOOST_CHECK_EQUAL(canvas.indices()[index], expected[index]);
    }

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1);
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, 6);
    // an untextured quad names no texture and is drawn against the renderer's white one
    BOOST_CHECK(!canvas.batches()[0].texture.valid());
}

/**
 * The uv rectangle is laid over the corners in the order they are given, so a sprite packed
 * into an atlas comes out the right way up.
 **/
BOOST_AUTO_TEST_CASE(the_uv_rectangle_follows_the_corner_order) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.25F, 0.5F), glm::vec2(0.75F, 1.0F), white, handle(3));

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].uv.x, 0.25F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].uv.y, 0.5F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[1].uv.x, 0.75F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[1].uv.y, 0.5F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[2].uv.x, 0.75F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[2].uv.y, 1.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[3].uv.x, 0.25F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[3].uv.y, 1.0F, 0.001F);
}

/**
 * A new batch starts where the texture changes and nowhere else, as in the 2D canvas. A sheet
 * of sprites drawn from one atlas is one draw however many sprites there are.
 **/
BOOST_AUTO_TEST_CASE(the_stream_cuts_where_the_texture_changes) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));
    canvas.quad(tile(1.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));
    canvas.quad(tile(2.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1);
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, 18);

    // a second texture is a second draw, and going back to the first is a third
    canvas.quad(tile(3.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(2));
    canvas.quad(tile(4.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 3);
    BOOST_CHECK_EQUAL(canvas.batches()[1].firstIndex, 18);
    BOOST_CHECK_EQUAL(canvas.batches()[1].indices, 6);
    BOOST_CHECK_EQUAL(canvas.batches()[2].firstIndex, 24);

    // an untextured quad starts a new batch too, because white is a texture like any other
    canvas.quad(tile(5.0F, 0.0F), red);
    BOOST_CHECK_EQUAL(canvas.batches().size(), 4);
}

/**
 * Quads draw in the order they were added. The caller decides what is in front of what,
 * because in an isometric projection that depends on the game and not on the distance from
 * the camera.
 **/
BOOST_AUTO_TEST_CASE(quads_are_drawn_in_the_order_they_were_added) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 8.0F), white);   // far up the ground plane, added first
    canvas.quad(tile(0.0F, 0.0F), red);     // near the camera, added second

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].position.z, 8.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[4].position.z, 0.0F, 0.001F);
    // one batch, because both are untextured. Painter order inside it is index order
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1);
    BOOST_CHECK_EQUAL(canvas.indices()[6], 4U);
}

/**
 * The transform stack applies on the cpu as vertices are added, so geometry can be described
 * at the origin and placed where it is drawn. Each transform is a 4x4 over a world position,
 * unlike Canvas's, which only moves a point in a plane.
 **/
BOOST_AUTO_TEST_CASE(the_transform_stack_places_geometry) {
    v3d::render::realtime::canvas::World canvas;

    canvas.push();
    canvas.translate(glm::vec3(10.0F, 2.0F, -3.0F));
    canvas.quad(tile(0.0F, 0.0F), white);
    canvas.pop();

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].position.x, 10.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].position.y, 2.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].position.z, -3.0F, 0.001F);

    // and popping put it back, so the next quad is where it says it is
    canvas.quad(tile(0.0F, 0.0F), white);
    BOOST_CHECK_CLOSE(canvas.vertices()[4].position.x, 0.0F, 0.001F);

    // a rotation is expressible, so a quad can stand upright
    canvas.push();
    canvas.transform(glm::rotate(glm::mat4(1.0F), glm::radians(90.0F), glm::vec3(1.0F, 0.0F, 0.0F)));
    canvas.quad(tile(0.0F, 0.0F), white);
    canvas.pop();
    // the ground plane turned up to face the camera: z became -y
    BOOST_CHECK_CLOSE(canvas.vertices()[10].position.y, -1.0F, 0.001F);
    BOOST_CHECK_SMALL(canvas.vertices()[10].position.z, 0.001F);
}

/**
 * Clearing drops the stream and the stack, so a canvas rebuilt every frame does not carry a
 * transform a caller forgot to pop.
 **/
BOOST_AUTO_TEST_CASE(clearing_drops_the_stream_and_the_stack) {
    v3d::render::realtime::canvas::World canvas;
    canvas.push();
    canvas.translate(glm::vec3(5.0F, 5.0F, 5.0F));
    canvas.quad(tile(0.0F, 0.0F), white);

    canvas.clear();
    BOOST_CHECK(canvas.empty());
    BOOST_CHECK_EQUAL(canvas.batches().size(), 0);

    canvas.quad(tile(0.0F, 0.0F), white);
    BOOST_CHECK_CLOSE(canvas.vertices()[0].position.x, 0.0F, 0.001F);
}

/**
 * Every vertex of a quad added after a tint is its colour times the tint, premultiplied, and a
 * quad added before keeps its own.
 **/
BOOST_AUTO_TEST_CASE(a_tint_multiplies_the_quads_after_it) {
    v3d::render::realtime::canvas::World canvas;
    const glm::vec4 dusk(1.0F, 0.5F, 0.25F, 1.0F);
    canvas.quad(tile(0.0F, 0.0F), red);
    canvas.tint(dusk);
    canvas.quad(tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), glm::vec4(0.5F, 1.0F, 1.0F, 0.5F), handle(2));

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    for (std::size_t corner = 0; corner < 4; corner++) {
        BOOST_TEST((canvas.vertices()[corner].colour == red));
        BOOST_TEST((canvas.vertices()[4 + corner].colour == glm::vec4(0.25F, 0.25F, 0.125F, 0.5F)));
    }
    BOOST_TEST((canvas.tint() == dusk));
}

/**
 * Clearing the canvas returns its tint to white, since the stream is rebuilt every frame and a
 * frame that sets no tint draws the world as it is.
 **/
BOOST_AUTO_TEST_CASE(clearing_returns_the_tint_to_white) {
    v3d::render::realtime::canvas::World canvas;
    canvas.tint(glm::vec4(0.2F, 0.2F, 0.6F, 1.0F));
    canvas.clear();

    canvas.quad(tile(0.0F, 0.0F), red);
    BOOST_TEST((canvas.vertices()[0].colour == red));
}

/**
 * A glyph drawn from its curves is a quad whose corners carry its em corners and where its bands
 * start, in a run of its own that names its bands.
 **/
BOOST_AUTO_TEST_CASE(a_glyph_is_a_quad_over_its_curves) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));
    const v3d::render::realtime::canvas::World::Glyph glyph{ .em = { glm::vec2(0.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F),
        glm::vec2(0.0F, 0.0F) }, .bands = 7, .curveTexture = handle(1), .bandTexture = handle(2) };
    canvas.glyph(tile(1.0F, 0.0F), glyph, red);

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK(canvas.batches()[1].bands == handle(2));
    BOOST_CHECK(canvas.batches()[1].texture == handle(1));
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].glyph, 7U);
    BOOST_CHECK(canvas.vertices()[6].uv == glm::vec2(1.0F, 0.0F));
    BOOST_CHECK_EQUAL(canvas.vertices()[0].glyph, 0U);
}

/**
 * An effect drawn from a distance field is a quad carrying its ramp, in a run of its own that
 * does not merge with a picture of the same texture.
 **/
BOOST_AUTO_TEST_CASE(a_field_is_a_quad_with_its_ramp) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, handle(1));
    canvas.field(tile(1.0F, 0.0F), glm::vec2(0.25F, 0.25F), glm::vec2(0.5F, 0.5F), red, handle(1), 9);
    canvas.field(tile(2.0F, 0.0F), glm::vec2(0.25F, 0.25F), glm::vec2(0.5F, 0.5F), red, handle(1), 9);

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK(!canvas.batches()[0].field);
    BOOST_CHECK(canvas.batches()[1].field);
    BOOST_CHECK(canvas.batches()[1].texture == handle(1));
    BOOST_CHECK_EQUAL(canvas.batches()[1].indices, 12U);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 12U);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].glyph, 9U);
    BOOST_CHECK(canvas.vertices()[6].uv == glm::vec2(0.5F, 0.5F));
}

/**
 * A glyph's contrast reaches its vertices, and a field's too, while a quad is not text.
 **/
BOOST_AUTO_TEST_CASE(text_keeps_its_contrast) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), white);
    const v3d::render::realtime::canvas::World::Glyph glyph{ .bands = 7, .curveTexture = handle(1), .bandTexture = handle(2), .contrast = 0.25F };
    canvas.glyph(tile(1.0F, 0.0F), glyph, red);
    canvas.field(tile(2.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), red, handle(3), 9, 0.75F);

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 12U);
    BOOST_CHECK_LT(canvas.vertices()[0].contrast, 0.0F);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].contrast, 0.25F);
    BOOST_CHECK_EQUAL(canvas.vertices()[8].contrast, 0.75F);
}

/**
 * A triangle list is placed through the current transform and tinted as a quad's corners are,
 * and its indices are moved past the vertices already in the stream.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_list_is_placed_tinted_and_indexed_into_the_stream) {
    v3d::render::realtime::canvas::World canvas;
    canvas.quad(tile(0.0F, 0.0F), white);

    const std::array<v3d::render::realtime::canvas::World::Point, 3> points{ {
        { .position = glm::vec3(0.0F, 0.0F, 0.0F), .uv = glm::vec2(0.0F, 0.0F) },
        { .position = glm::vec3(1.0F, 0.0F, 0.0F), .uv = glm::vec2(1.0F, 0.0F) },
        { .position = glm::vec3(0.0F, 1.0F, 0.0F), .uv = glm::vec2(0.0F, 1.0F) } } };
    const std::array<uint32_t, 3> indices{ 2, 0, 1 };
    canvas.tint(glm::vec4(0.5F, 0.5F, 0.5F, 1.0F));
    canvas.push();
    canvas.translate(glm::vec3(10.0F, 0.0F, -2.0F));
    canvas.triangles(points, indices, red, handle(1));
    canvas.pop();

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 7U);
    BOOST_CHECK_CLOSE(canvas.vertices()[5].position.x, 11.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[6].position.y, 1.0F, 0.001F);
    BOOST_CHECK_CLOSE(canvas.vertices()[6].position.z, -2.0F, 0.001F);
    BOOST_CHECK(canvas.vertices()[5].uv == glm::vec2(1.0F, 0.0F));
    BOOST_TEST((canvas.vertices()[4].colour == glm::vec4(0.5F, 0.0F, 0.0F, 1.0F)));
    // a list is a picture, not text
    BOOST_CHECK_EQUAL(canvas.vertices()[4].glyph, 0U);
    BOOST_CHECK_LT(canvas.vertices()[4].contrast, 0.0F);

    BOOST_REQUIRE_EQUAL(canvas.indices().size(), 9U);
    BOOST_CHECK_EQUAL(canvas.indices()[6], 6U);
    BOOST_CHECK_EQUAL(canvas.indices()[7], 4U);
    BOOST_CHECK_EQUAL(canvas.indices()[8], 5U);
}

/**
 * A triangle list joins the batch of a quad sampling the same texture, so a figure's quads and
 * bent parts from one sheet are one draw. A list of another texture starts a batch of its own.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_list_shares_a_batch_with_a_quad_of_its_texture) {
    v3d::render::realtime::canvas::World canvas;
    const std::array<v3d::render::realtime::canvas::World::Point, 4> points{ {
        { .position = glm::vec3(0.0F), .uv = glm::vec2(0.0F) },
        { .position = glm::vec3(1.0F, 0.0F, 0.0F), .uv = glm::vec2(1.0F, 0.0F) },
        { .position = glm::vec3(1.0F, 1.0F, 0.0F), .uv = glm::vec2(1.0F) },
        { .position = glm::vec3(0.0F, 1.0F, 0.0F), .uv = glm::vec2(0.0F, 1.0F) } } };
    const std::array<uint32_t, 6> indices{ 0, 1, 2, 0, 2, 3 };

    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, handle(1));
    canvas.triangles(points, indices, white, handle(1));
    canvas.quad(tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, handle(1));
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1U);
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, 18U);

    canvas.triangles(points, indices, white, handle(2));
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK_EQUAL(canvas.batches()[1].firstIndex, 18U);
    BOOST_CHECK(canvas.batches()[1].texture == handle(2));
    BOOST_CHECK(!canvas.batches()[1].field);
}

/**
 * A list whose indices are not whole triangles, or name a point it does not have, draws nothing,
 * so it cannot pair another entry's vertices into its triangles.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_list_that_does_not_fit_draws_nothing) {
    v3d::render::realtime::canvas::World canvas;
    const std::array<v3d::render::realtime::canvas::World::Point, 3> points{ {
        { .position = glm::vec3(0.0F), .uv = glm::vec2(0.0F) },
        { .position = glm::vec3(1.0F, 0.0F, 0.0F), .uv = glm::vec2(1.0F, 0.0F) },
        { .position = glm::vec3(0.0F, 1.0F, 0.0F), .uv = glm::vec2(0.0F, 1.0F) } } };

    const std::array<uint32_t, 3> outside{ 0, 1, 3 };
    canvas.triangles(points, outside, white, handle(1));
    const std::array<uint32_t, 4> partial{ 0, 1, 2, 0 };
    canvas.triangles(points, partial, white, handle(1));
    canvas.triangles({}, std::array<uint32_t, 3>{ 0, 1, 2 }, white, handle(1));

    BOOST_CHECK(canvas.empty());
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 0U);
    BOOST_CHECK_EQUAL(canvas.batches().size(), 0U);
}

/**
 * A quad cut by a convex polygon keeps the triangles inside it, and every corner keeps the uv its
 * place on the quad gives it. Outside keeps the rest.
 **/
BOOST_AUTO_TEST_CASE(a_convex_clip_keeps_what_lies_inside) {
    using v3d::render::realtime::canvas::PolygonClip;
    const std::array<glm::vec2, 4> right{ glm::vec2(1.0F, -1.0F), glm::vec2(3.0F, -1.0F), glm::vec2(3.0F, 3.0F), glm::vec2(1.0F, 3.0F) };

    v3d::render::realtime::canvas::World canvas;
    BOOST_REQUIRE(canvas.clip(right, PolygonClip::Keep::Inside));
    canvas.quad(upright(), glm::vec2(0.0F), glm::vec2(1.0F), white, handle(1));
    BOOST_CHECK_CLOSE(drawnArea(canvas), 2.0F, 0.001F);
    for (const auto& vertex : canvas.vertices()) {
        BOOST_CHECK_GE(vertex.position.x, 1.0F - 0.0001F);
        BOOST_CHECK_CLOSE(vertex.uv.x, vertex.position.x / 2.0F, 0.001F);
        BOOST_CHECK_SMALL(vertex.uv.y - (vertex.position.y / 2.0F), 0.0001F);
    }
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1U);
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, canvas.indices().size());

    canvas.clear();
    BOOST_REQUIRE(canvas.clip(right, PolygonClip::Keep::Outside));
    canvas.quad(upright(), glm::vec2(0.0F), glm::vec2(1.0F), white, handle(1));
    BOOST_CHECK_CLOSE(drawnArea(canvas), 2.0F, 0.001F);
    for (const auto& vertex : canvas.vertices()) {
        BOOST_CHECK_LE(vertex.position.x, 1.0F + 0.0001F);
    }
}

/**
 * A concave polygon clips as its convex pieces do: an L over the quad keeps three of its four
 * square units inside, and the one in the notch outside.
 **/
BOOST_AUTO_TEST_CASE(a_concave_clip_keeps_what_its_pieces_cover) {
    using v3d::render::realtime::canvas::PolygonClip;
    const std::array<glm::vec2, 6> ell{ glm::vec2(0.0F, 0.0F), glm::vec2(2.0F, 0.0F), glm::vec2(2.0F, 1.0F), glm::vec2(1.0F, 1.0F),
        glm::vec2(1.0F, 2.0F), glm::vec2(0.0F, 2.0F) };

    v3d::render::realtime::canvas::World canvas;
    BOOST_REQUIRE(canvas.clip(ell, PolygonClip::Keep::Inside));
    canvas.quad(upright(), white);
    BOOST_CHECK_CLOSE(drawnArea(canvas), 3.0F, 0.001F);

    canvas.clear();
    BOOST_REQUIRE(canvas.clip(ell, PolygonClip::Keep::Outside));
    canvas.quad(upright(), white);
    BOOST_CHECK_CLOSE(drawnArea(canvas), 1.0F, 0.001F);
    for (const auto& vertex : canvas.vertices()) {
        BOOST_CHECK_GE(vertex.position.x, 1.0F - 0.0001F);
        BOOST_CHECK_GE(vertex.position.y, 1.0F - 0.0001F);
    }
}

/**
 * The polygon lies in the plane of the transform it was opened under, so a part placed through
 * the same transform is cut where it stands. unclip() ends the clip, and a part clipped away
 * leaves no empty batch behind.
 **/
BOOST_AUTO_TEST_CASE(a_clip_follows_its_transform_and_ends) {
    using v3d::render::realtime::canvas::PolygonClip;
    const std::array<glm::vec2, 4> left{ glm::vec2(-1.0F, -1.0F), glm::vec2(1.0F, -1.0F), glm::vec2(1.0F, 3.0F), glm::vec2(-1.0F, 3.0F) };

    v3d::render::realtime::canvas::World canvas;
    canvas.translate(glm::vec3(10.0F, 0.0F, 5.0F));
    BOOST_REQUIRE(canvas.clip(left, PolygonClip::Keep::Inside));
    canvas.quad(upright(), white);
    BOOST_CHECK_CLOSE(drawnArea(canvas), 2.0F, 0.001F);
    for (const auto& vertex : canvas.vertices()) {
        BOOST_CHECK_LE(vertex.position.x, 11.0F + 0.0001F);
    }

    // a part wholly outside draws nothing, and opens no batch
    canvas.quad(tile(5.0F, 5.0F), glm::vec2(0.0F), glm::vec2(1.0F), white, handle(4));
    BOOST_CHECK_EQUAL(canvas.batches().size(), 1U);

    canvas.unclip();
    const std::size_t before = canvas.vertices().size();
    canvas.quad(upright(), white);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), before + 4);

    // a polygon that crosses itself is refused and clips nothing
    const std::array<glm::vec2, 4> bowtie{ glm::vec2(0.0F), glm::vec2(1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 1.0F) };
    BOOST_CHECK(!canvas.clip(bowtie, PolygonClip::Keep::Inside));
    canvas.quad(upright(), white);
    BOOST_CHECK_EQUAL(canvas.vertices().size(), before + 8);
}

/**
 * Normal and additive pictures of one texture share a batch, and an additive picture's colour is
 * premultiplied with its alpha written as 0. Multiply, screen and a dark colour each cut a batch,
 * and so does a return to normal after them. Text is drawn normal and joins nothing else.
 **/
BOOST_AUTO_TEST_CASE(a_batch_is_cut_where_the_pipeline_or_vertex_format_changes) {
    using World = v3d::render::realtime::canvas::World;
    World canvas;
    const glm::vec4 half(1.0F, 0.5F, 0.25F, 0.5F);
    canvas.quad(tile(0.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half}, handle(1));
    canvas.quad(tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half, .blend = World::Blend::Additive}, handle(1));
    canvas.quad(tile(2.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half, .blend = World::Blend::Multiply}, handle(1));
    canvas.quad(tile(3.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half, .blend = World::Blend::Screen}, handle(1));
    canvas.quad(tile(4.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half, .dark = glm::vec3(0.5F)}, handle(1));
    canvas.quad(tile(5.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = half, .blend = World::Blend::Additive}, handle(1));

    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 5U);
    const std::vector<World::Batch>& batches = canvas.batches();
    BOOST_TEST((batches[0].blend == World::Blend::Normal));
    BOOST_CHECK_EQUAL(batches[0].indices, 12U);
    BOOST_TEST((batches[1].blend == World::Blend::Multiply));
    BOOST_TEST((batches[2].blend == World::Blend::Screen));
    BOOST_TEST((batches[3].blend == World::Blend::Normal));
    BOOST_TEST(batches[3].dark);
    BOOST_TEST((batches[4].blend == World::Blend::Normal));
    BOOST_TEST(!batches[4].dark);
    for (std::size_t batch = 0; batch < batches.size(); batch++) {
        BOOST_TEST_CONTEXT("batch " << batch) {
            BOOST_TEST(batches[batch].dark == (batch == 3));
        }
    }

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 20U);
    BOOST_TEST((canvas.vertices()[0].colour == glm::vec4(0.5F, 0.25F, 0.125F, 0.5F)));
    BOOST_TEST((canvas.vertices()[4].colour == glm::vec4(0.5F, 0.25F, 0.125F, 0.0F)));
    BOOST_TEST((canvas.vertices()[8].colour == glm::vec4(0.5F, 0.25F, 0.125F, 0.5F)));

    const World::Glyph glyph{ .bands = 7, .curveTexture = handle(1), .bandTexture = handle(2), .contrast = 0.0F };
    canvas.glyph(tile(6.0F, 0.0F), glyph, half);
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 6U);
    // text keeps its colour straight, for its coverage to be corrected by
    BOOST_TEST((canvas.vertices()[20].colour == half));
}

/**
 * A picture with a dark colour goes into the second stream, its dark colour times the tint and
 * the light's alpha, even when the picture is additive and its alpha is 0. Its indices name its
 * own stream, after the pictures already in it.
 **/
BOOST_AUTO_TEST_CASE(a_dark_colour_reaches_its_own_vertices) {
    using World = v3d::render::realtime::canvas::World;
    World canvas;
    canvas.tint(glm::vec4(0.5F, 1.0F, 1.0F, 1.0F));
    canvas.quad(tile(0.0F, 0.0F), red);
    const World::Paint dark{.colour = glm::vec4(1.0F, 1.0F, 1.0F, 0.5F), .dark = glm::vec3(0.5F, 0.25F, 1.0F), .blend = World::Blend::Additive};
    canvas.quad(tile(1.0F, 0.0F), glm::vec2(0.0F), glm::vec2(1.0F), dark, handle(1));
    const std::array<World::Point, 3> points{ World::Point{.position = glm::vec3(0.0F), .uv = glm::vec2(0.0F)},
        World::Point{.position = glm::vec3(1.0F, 0.0F, 0.0F), .uv = glm::vec2(1.0F, 0.0F)},
        World::Point{.position = glm::vec3(0.0F, 1.0F, 0.0F), .uv = glm::vec2(0.0F, 1.0F)} };
    const std::array<uint32_t, 3> indices{ 0, 1, 2 };
    canvas.triangles(points, indices, dark, handle(1));

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
    BOOST_REQUIRE_EQUAL(canvas.darkVertices().size(), 7U);
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_TEST(canvas.batches()[1].dark);
    BOOST_CHECK_EQUAL(canvas.batches()[1].indices, 9U);
    for (const World::DarkVertex& vertex : canvas.darkVertices()) {
        BOOST_TEST((vertex.colour == glm::vec4(0.25F, 0.5F, 0.5F, 0.0F)));
        BOOST_TEST((vertex.dark == glm::vec3(0.125F, 0.125F, 0.5F)));
    }
    // the quad's two triangles, then the list's one, indexed into the dark stream
    const std::vector<uint32_t> expected{ 0, 1, 2, 2, 3, 0, 4, 5, 6 };
    const std::vector<uint32_t> drawn(canvas.indices().begin() + 6, canvas.indices().end());
    BOOST_TEST(drawn == expected, boost::test_tools::per_element());

    canvas.clear();
    BOOST_TEST(canvas.darkVertices().empty());
}

/**
 * A clip cuts a two-coloured picture in its own stream, and mixes its dark colour across a cut
 * as it mixes the light one.
 **/
BOOST_AUTO_TEST_CASE(a_clip_cuts_a_two_coloured_picture) {
    using v3d::render::realtime::canvas::PolygonClip;
    using World = v3d::render::realtime::canvas::World;
    const std::array<glm::vec2, 4> right{ glm::vec2(1.0F, -1.0F), glm::vec2(3.0F, -1.0F), glm::vec2(3.0F, 3.0F), glm::vec2(1.0F, 3.0F) };

    World canvas;
    BOOST_REQUIRE(canvas.clip(right, PolygonClip::Keep::Inside));
    canvas.quad(upright(), glm::vec2(0.0F), glm::vec2(1.0F), World::Paint{.colour = white, .dark = glm::vec3(0.25F)}, handle(1));
    BOOST_TEST(canvas.vertices().empty());
    BOOST_REQUIRE(!canvas.darkVertices().empty());
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 1U);
    BOOST_TEST(canvas.batches()[0].dark);
    BOOST_CHECK_EQUAL(canvas.batches()[0].indices, canvas.indices().size());
    for (const World::DarkVertex& vertex : canvas.darkVertices()) {
        BOOST_CHECK_GE(vertex.position.x, 1.0F - 0.0001F);
        BOOST_CHECK_CLOSE(vertex.uv.x, vertex.position.x / 2.0F, 0.001F);
        BOOST_TEST((vertex.dark == glm::vec3(0.25F)));
    }
    for (const uint32_t index : canvas.indices()) {
        BOOST_CHECK_LT(index, canvas.darkVertices().size());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
