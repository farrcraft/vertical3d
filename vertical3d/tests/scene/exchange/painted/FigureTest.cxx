/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/image/Image.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/painted/Figure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace painted = v3d::editor::scene::exchange::painted;
using v3d::image::Image;

/**
 * A layer to be a mesh, of 20 pixels by 10, whose top left corner is at 10, 5. It is painted where
 * a test says so.
 **/
template <typename Test>
painted::Layer meshed(Test paint) {
    painted::Layer made;
    made.name = "arm [mesh]";
    made.called = "arm";
    made.mesh = true;
    made.opacity = 0.5F;
    made.frame = { .corner = glm::ivec2(10, 5), .size = glm::uvec2(20U, 10U) };
    made.pixels = boost::make_shared<Image>(made.frame.size, Image::Format::RGBA, Image::ChannelType::Integer8);
    std::size_t at = 0;
    for (unsigned int row = 0; row < 10; row++) {
        for (unsigned int column = 0; column < 20; column++, at += 4) {
            made.pixels->data()[at + 3] = paint(column, row) ? 255 : 0;
        }
    }
    return made;
}

/** A figure of one layer, on a canvas of 40 pixels by 20 with 10 pixels to a unit. **/
v3d::editor::scene::exchange::Import figureOf(const painted::Layer& layer) {
    return painted::figureOf({ layer }, { "arm.png" }, { .name = "cat", .path = "cat.psd", .size = glm::uvec2(40U, 20U), .pixelsPerUnit = 10.0F }, "cat");
}

BOOST_AUTO_TEST_SUITE(painted_figure_of_test)

/**
 * A mesh follows the outline of the paint, at the layer's place. Each point is over its own pixel
 * of the image, and it faces the way a region does.
 **/
BOOST_AUTO_TEST_CASE(a_tagged_layer_is_a_traced_mesh) {
    // the left half and the top half, so the lower right is clear
    const auto made = figureOf(meshed([](unsigned int column, unsigned int row) { return column < 8 || row < 4; }));
    BOOST_CHECK(made.notes.empty());
    const flat::Attachment& arm = made.figures.at(0).setup.attachments.at(0);
    BOOST_CHECK_EQUAL(arm.name, "arm");
    BOOST_REQUIRE(std::holds_alternative<flat::Mesh>(arm.shape));
    const flat::Mesh& mesh = std::get<flat::Mesh>(arm.shape);
    BOOST_CHECK(mesh.check().has_value());
    BOOST_CHECK_EQUAL(mesh.colour.a, 0.5F);
    BOOST_CHECK(mesh.images == std::vector<std::int64_t>{ 1 });
    const std::vector<glm::vec2>* const uvs = mesh.geometry->attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    BOOST_REQUIRE(uvs != nullptr);
    glm::vec2 least(std::numeric_limits<float>::max());
    glm::vec2 most(std::numeric_limits<float>::lowest());
    float area = 0.0F;
    for (v3d::brep::Index corner = 0; corner < mesh.geometry->edgeCount(); corner++) {
        const glm::vec2 point(mesh.geometry->vertex(mesh.geometry->edge(corner)->vertex())->point());
        // the layer's lower left corner is at -1, -0.5, and it is 2 by 1
        BOOST_CHECK_LT(glm::distance(point, glm::vec2(-1.0F, -0.5F) + ((*uvs)[corner] * glm::vec2(2.0F, 1.0F))), 1e-5F);
        least = glm::min(least, point);
        most = glm::max(most, point);
    }
    BOOST_CHECK_LT(glm::distance(least, glm::vec2(-1.0F, -0.5F)), 1e-5F);
    BOOST_CHECK_LT(glm::distance(most, glm::vec2(1.0F, 0.5F)), 1e-5F);
    for (v3d::brep::Index face = 0; face < mesh.geometry->faceCount(); face++) {
        BOOST_CHECK_GT(mesh.geometry->face(face)->normal().z, 0.0F);
        const std::vector<v3d::brep::Index> corners = v3d::brep::faceLoop(*mesh.geometry, face);
        BOOST_REQUIRE_EQUAL(corners.size(), 3U);
        std::vector<glm::vec3> at;
        at.reserve(corners.size());
        for (const v3d::brep::Index corner : corners) {
            at.push_back(mesh.geometry->vertex(mesh.geometry->edge(corner)->vertex())->point());
        }
        area += glm::length(glm::cross(at[1] - at[0], at[2] - at[0])) / 2.0F;
    }
    // the paint has 128 of the 200 pixels, and its outline leaves some of the clear corner out
    BOOST_CHECK_GE(area, 1.28F);
    BOOST_CHECK_LT(area, 1.8F);
}

/**
 * A layer with nothing to trace is a region, and a note says why. One with specks beside its paint
 * is a mesh without them.
 **/
BOOST_AUTO_TEST_CASE(what_a_mesh_cannot_have_is_noted) {
    const auto clear = figureOf(meshed([](unsigned int, unsigned int) { return false; }));
    BOOST_CHECK(std::holds_alternative<flat::Region>(clear.figures.at(0).setup.attachments.at(0).shape));
    BOOST_TEST(clear.notes == (std::vector<std::string>{ "the layer arm [mesh] is a region and no mesh, since nothing is painted on its image" }),
        boost::test_tools::per_element());
    const auto speck = figureOf(meshed([](unsigned int column, unsigned int row) { return column == 3 && row == 3; }));
    BOOST_CHECK(std::holds_alternative<flat::Region>(speck.figures.at(0).setup.attachments.at(0).shape));
    BOOST_TEST(speck.notes == (std::vector<std::string>{ "the layer arm [mesh] is a region and no mesh, since its image has only specks of paint" }),
        boost::test_tools::per_element());
    const auto beside = figureOf(meshed([](unsigned int column, unsigned int row) { return column < 8 || (column == 15 && row == 3); }));
    BOOST_CHECK(std::holds_alternative<flat::Mesh>(beside.figures.at(0).setup.attachments.at(0).shape));
    BOOST_TEST(beside.notes == (std::vector<std::string>{ "the layer arm [mesh] has specks of paint that its mesh leaves out" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
