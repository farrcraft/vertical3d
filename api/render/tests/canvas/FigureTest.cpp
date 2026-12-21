/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Slot.h>
#include <api/render/realtime/canvas/DepthOrder.h>
#include <api/render/realtime/canvas/Figure.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/resource/Handle.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/vector_relational.hpp>

namespace {

namespace canvas = v3d::render::realtime::canvas;
using Part = v3d::animation::rig::Part;
using TextureHandle = v3d::render::realtime::resource::TextureHandle;

/**
 * A region a unit square with its bottom left corner at a point, showing an image whose uvs run
 * from 0 to 1, as rig::parts() gives its corners: bottom left, bottom right, top right, top left.
 **/
Part region(glm::vec2 at, std::uint32_t image, const glm::vec4& colour = glm::vec4(1.0F)) {
    Part part;
    part.kind = Part::Kind::Region;
    part.image = image;
    part.positions = { at, at + glm::vec2(1.0F, 0.0F), at + glm::vec2(1.0F, 1.0F), at + glm::vec2(0.0F, 1.0F) };
    part.uvs = { glm::vec2(0.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 0.0F) };
    part.indices = { 0, 1, 2, 0, 2, 3 };
    part.colour = colour;
    return part;
}

/**
 * A mesh of two triangles, a strip two units wide and one high bent up at its middle.
 **/
Part mesh(std::uint32_t image) {
    Part part;
    part.kind = Part::Kind::Mesh;
    part.image = image;
    part.positions = { glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(2.0F, 0.5F), glm::vec2(0.0F, 1.0F) };
    part.uvs = { glm::vec2(0.0F, 1.0F), glm::vec2(0.5F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(0.0F, 0.0F) };
    part.indices = { 0, 1, 3, 1, 2, 3 };
    return part;
}

Part clipStart(bool outside) {
    Part part;
    part.kind = Part::Kind::ClipStart;
    // the left half of a unit square at the origin
    part.positions = { glm::vec2(0.0F, 0.0F), glm::vec2(0.5F, 0.0F), glm::vec2(0.5F, 1.0F), glm::vec2(0.0F, 1.0F) };
    part.outside = outside;
    return part;
}

Part clipEnd() {
    Part part;
    part.kind = Part::Kind::ClipEnd;
    return part;
}

/**
 * @return the area of every triangle a canvas draws, measured in the plane z = 0
 **/
float drawnArea(const canvas::World& world) {
    float total = 0.0F;
    const auto& vertices = world.vertices();
    const auto& indices = world.indices();
    for (std::size_t first = 0; first + 2 < indices.size(); first += 3) {
        const glm::vec3& one = vertices[indices[first]].position;
        const glm::vec3& two = vertices[indices[first + 1]].position;
        const glm::vec3& three = vertices[indices[first + 2]].position;
        total += std::abs(((two.x - one.x) * (three.y - one.y)) - ((two.y - one.y) * (three.x - one.x))) / 2.0F;
    }
    return total;
}

bool near(const glm::vec3& one, const glm::vec3& two) {
    return glm::all(glm::lessThan(glm::abs(one - two), glm::vec3(1e-5F)));
}

BOOST_AUTO_TEST_SUITE(figure_test)

/**
 * A region becomes a quad placed by the matrix, its first corner at the first uv and its third at
 * the third, sampling the texture of its image.
 **/
BOOST_AUTO_TEST_CASE(a_region_is_a_quad_placed_in_the_world) {
    const std::array<Part, 1> parts{ region(glm::vec2(1.0F, 0.0F), 1) };
    const std::array<TextureHandle, 2> textures{ TextureHandle(5), TextureHandle(7) };
    const glm::mat4 place = glm::translate(glm::mat4(1.0F), glm::vec3(10.0F, 0.0F, 3.0F)) * glm::scale(glm::mat4(1.0F), glm::vec3(2.0F));

    canvas::World world;
    canvas::Figure figure;
    figure.draw(parts, textures, place, &world);

    BOOST_REQUIRE_EQUAL(world.vertices().size(), 4U);
    BOOST_CHECK(near(world.vertices()[0].position, glm::vec3(12.0F, 0.0F, 3.0F)));
    BOOST_CHECK(near(world.vertices()[2].position, glm::vec3(14.0F, 2.0F, 3.0F)));
    BOOST_CHECK(world.vertices()[0].uv == glm::vec2(0.0F, 1.0F));
    BOOST_CHECK(world.vertices()[1].uv == glm::vec2(1.0F, 1.0F));
    BOOST_CHECK(world.vertices()[2].uv == glm::vec2(1.0F, 0.0F));
    BOOST_CHECK(world.vertices()[3].uv == glm::vec2(0.0F, 0.0F));
    BOOST_REQUIRE_EQUAL(world.batches().size(), 1U);
    BOOST_CHECK(world.batches()[0].texture == TextureHandle(7));
    BOOST_CHECK_EQUAL(world.batches()[0].indices, 6U);
}

/**
 * A mesh becomes a triangle list with its own indices. It takes its slot's colour, dark colour and
 * blend mode, so a multiply part with a dark colour cuts a batch of its own in the dark stream.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_is_a_triangle_list_painted_as_its_slot) {
    Part bent = mesh(0);
    bent.colour = glm::vec4(1.0F, 0.5F, 0.25F, 1.0F);
    bent.dark = glm::vec3(0.1F, 0.2F, 0.3F);
    bent.blend = v3d::animation::rig::Slot::Blend::Multiply;
    const std::array<Part, 2> parts{ region(glm::vec2(0.0F), 0), bent };
    const std::array<TextureHandle, 1> textures{ TextureHandle(3) };

    canvas::World world;
    canvas::Figure figure;
    figure.draw(parts, textures, glm::mat4(1.0F), &world);

    BOOST_CHECK_EQUAL(world.vertices().size(), 4U);
    BOOST_REQUIRE_EQUAL(world.darkVertices().size(), 4U);
    BOOST_CHECK(near(world.darkVertices()[2].position, glm::vec3(2.0F, 0.5F, 0.0F)));
    BOOST_CHECK(world.darkVertices()[2].uv == glm::vec2(1.0F, 1.0F));
    BOOST_CHECK(world.darkVertices()[0].colour == glm::vec4(1.0F, 0.5F, 0.25F, 1.0F));
    BOOST_CHECK(near(world.darkVertices()[0].dark, glm::vec3(0.1F, 0.2F, 0.3F)));
    BOOST_REQUIRE_EQUAL(world.batches().size(), 2U);
    BOOST_CHECK(world.batches()[1].blend == canvas::World::Blend::Multiply);
    BOOST_CHECK(world.batches()[1].dark);
    BOOST_CHECK_EQUAL(world.batches()[1].indices, 6U);
    // the mesh is the first picture in the dark stream, so its indices are its own
    const std::vector<uint32_t>& indices = world.indices();
    BOOST_CHECK_EQUAL(indices[world.batches()[1].firstIndex + 3], 1U);
    BOOST_CHECK_EQUAL(indices[world.batches()[1].firstIndex + 4], 2U);
    BOOST_CHECK_EQUAL(indices[world.batches()[1].firstIndex + 5], 3U);
}

/**
 * Two images of one sheet share a batch, and an image the caller gave no texture for is drawn
 * against white, in a batch of its own.
 **/
BOOST_AUTO_TEST_CASE(images_resolve_through_the_textures_given) {
    const std::array<Part, 3> parts{ region(glm::vec2(0.0F), 0), region(glm::vec2(1.0F, 0.0F), 1), region(glm::vec2(2.0F, 0.0F), 2) };
    const std::array<TextureHandle, 2> textures{ TextureHandle(4), TextureHandle(4) };

    canvas::World world;
    canvas::Figure figure;
    figure.draw(parts, textures, glm::mat4(1.0F), &world);

    BOOST_REQUIRE_EQUAL(world.batches().size(), 2U);
    BOOST_CHECK(world.batches()[0].texture == TextureHandle(4));
    BOOST_CHECK_EQUAL(world.batches()[0].indices, 12U);
    BOOST_CHECK(!world.batches()[1].texture.valid());
}

/**
 * The parts between a clip's start and its end are cut to its polygon, inside or outside, and
 * the parts after its end are whole.
 **/
BOOST_AUTO_TEST_CASE(parts_between_a_clip_start_and_end_are_cut) {
    const glm::mat4 place = glm::translate(glm::mat4(1.0F), glm::vec3(5.0F, 5.0F, 0.0F));
    {
        const std::array<Part, 4> parts{ clipStart(false), region(glm::vec2(0.0F), 0), clipEnd(), region(glm::vec2(2.0F, 0.0F), 0) };
        canvas::World world;
        canvas::Figure figure;
        figure.draw(parts, {}, place, &world);
        // half the first square and the whole of the second
        BOOST_CHECK_CLOSE(drawnArea(world), 1.5F, 1e-3F);
    }
    {
        const std::array<Part, 3> parts{ clipStart(true), region(glm::vec2(0.0F), 0), clipEnd() };
        canvas::World world;
        canvas::Figure figure;
        figure.draw(parts, {}, place, &world);
        BOOST_CHECK_CLOSE(drawnArea(world), 0.5F, 1e-3F);
        for (const canvas::World::Vertex& vertex : world.vertices()) {
            BOOST_CHECK_GE(vertex.position.x, 5.5F - 1e-5F);
        }
    }
}

/**
 * A clip the figure leaves open is closed after it, so what the caller draws next is whole.
 **/
BOOST_AUTO_TEST_CASE(a_clip_left_open_ends_with_the_figure) {
    const std::array<Part, 2> parts{ clipStart(false), region(glm::vec2(0.0F), 0) };
    canvas::World world;
    canvas::Figure figure;
    figure.draw(parts, {}, glm::mat4(1.0F), &world);
    world.quad({ glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) }, glm::vec4(1.0F));
    BOOST_CHECK_CLOSE(drawnArea(world), 1.5F, 1e-3F);
}

/**
 * Added to a depth order, a figure of two sheets is one group under its key. It sorts among single
 * quads at that key as one item and draws its parts in their order. Its far arm stays behind its
 * body although the two sample different textures.
 **/
BOOST_AUTO_TEST_CASE(a_figure_in_a_depth_order_is_one_group) {
    const std::array<Part, 3> parts{ region(glm::vec2(0.0F), 1), region(glm::vec2(1.0F, 0.0F), 0), region(glm::vec2(2.0F, 0.0F), 1) };
    const std::array<TextureHandle, 2> textures{ TextureHandle(2), TextureHandle(1) };
    const canvas::World::Corners single{ glm::vec3(9.0F, 0.0F, 0.0F), glm::vec3(10.0F, 0.0F, 0.0F), glm::vec3(10.0F, 1.0F, 0.0F),
        glm::vec3(9.0F, 1.0F, 0.0F) };

    canvas::DepthOrder order;
    canvas::Figure figure;
    order.quad(4.0F, single, glm::vec2(0.0F), glm::vec2(1.0F), glm::vec4(1.0F), TextureHandle(1));
    figure.draw(4.0F, parts, textures, glm::mat4(1.0F), &order);
    order.quad(4.0F, single, glm::vec2(0.0F), glm::vec2(1.0F), glm::vec4(1.0F), TextureHandle(1));
    order.quad(5.0F, single, glm::vec2(0.0F), glm::vec2(1.0F), glm::vec4(1.0F), TextureHandle(2));
    BOOST_CHECK_EQUAL(order.size(), 6U);

    canvas::World world;
    order.into(&world);
    BOOST_REQUIRE_EQUAL(world.vertices().size(), 24U);
    // the far quad, the quad added before the figure, the figure's three parts in their order
    // whatever their textures, and the quad added after it
    const std::array<float, 6> left{ 9.0F, 9.0F, 0.0F, 1.0F, 2.0F, 9.0F };
    for (std::size_t item = 0; item < left.size(); item++) {
        BOOST_CHECK_EQUAL(world.vertices()[item * 4].position.x, left[item]);
    }
    const std::vector<canvas::World::Batch>& batches = world.batches();
    BOOST_REQUIRE_GE(batches.size(), 4U);
    BOOST_CHECK(batches[1].texture == TextureHandle(1));
    BOOST_CHECK(batches[2].texture == TextureHandle(2));
    BOOST_CHECK(batches[3].texture == TextureHandle(1));
}

/**
 * A figure's clip is placed by the same matrix as its parts, so it cuts them wherever the figure
 * stands, and the group's end closes it.
 **/
BOOST_AUTO_TEST_CASE(a_figure_in_a_depth_order_is_clipped_where_it_stands) {
    const std::array<Part, 2> parts{ clipStart(false), region(glm::vec2(0.0F), 0) };
    const glm::mat4 place = glm::translate(glm::mat4(1.0F), glm::vec3(-3.0F, 2.0F, 0.0F));
    const canvas::World::Corners single{ glm::vec3(-3.0F, 2.0F, 0.0F), glm::vec3(-2.0F, 2.0F, 0.0F), glm::vec3(-2.0F, 3.0F, 0.0F),
        glm::vec3(-3.0F, 3.0F, 0.0F) };

    canvas::DepthOrder order;
    canvas::Figure figure;
    figure.draw(1.0F, parts, {}, place, &order);
    order.quad(0.0F, single, glm::vec4(1.0F));

    canvas::World world;
    order.into(&world);
    BOOST_CHECK_CLOSE(drawnArea(world), 1.5F, 1e-3F);
    for (std::size_t vertex = 0; vertex + 4 < world.vertices().size(); vertex++) {
        BOOST_CHECK_LE(world.vertices()[vertex].position.x, -2.5F + 1e-5F);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
