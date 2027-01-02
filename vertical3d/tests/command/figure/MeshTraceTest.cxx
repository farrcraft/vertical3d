/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Chart.h>
#include <api/brep/flat/Move.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/mesh/Outlining.h>
#include <vertical3d/src/command/figure/mesh/Trace.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/tests/support/figure/MeshBench.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace mesh = v3d::editor::command::figure::mesh;
using v3d::brep::Index;
using v3d::brep::weight::Influences;
using Painted = std::function<bool(const glm::uvec2& pixel)>;

/** Follows the side of every pixel, with nothing added. **/
constexpr mesh::Outlining EXACT{ .outline = { .tolerance = 0.0F, .padding = 0 } };

/**
 * The puppet, with images painted for it.
 **/
struct Bench : v3d::editor::test::MeshBench {
    /** An image of 16 by 32 pixels, opaque where it is painted. **/
    static boost::shared_ptr<v3d::image::Image> picture(const Painted& painted) {
        const glm::uvec2 size(16U, 32U);
        const boost::shared_ptr<v3d::image::Image> image =
            boost::make_shared<v3d::image::Image>(size, v3d::image::Image::Format::RGBA, v3d::image::Image::ChannelType::Integer8);
        for (unsigned int row = 0; row < size.y; row++) {
            for (unsigned int column = 0; column < size.x; column++) {
                for (std::size_t channel = 0; channel < 4; channel++) {
                    image->data()[(((static_cast<std::size_t>(row) * size.x) + column) * 4) + channel] = painted({ column, row }) ? 255 : 0;
                }
            }
        }
        return image;
    }

    static Painted box(const glm::uvec2& low, const glm::uvec2& high) {
        return [=](const glm::uvec2& pixel) { return pixel.x >= low.x && pixel.y >= low.y && pixel.x < high.x && pixel.y < high.y; };
    }

    static mesh::Pixels showing(const Painted& painted) {
        return [painted](std::int64_t /*part*/) { return picture(painted); };
    }

    figure::Change::Subject torso() const {
        return subject("body", "torso");
    }

    /**
     * Trace the torso, a region 0.3 by 0.6 about its joint, around the middle quarter of its image.
     **/
    std::string traced() const {
        return run(mesh::trace(torso(), showing(box({ 4U, 8U }, { 12U, 24U })), EXACT));
    }
};

/** Whether a mesh has a point at each of some places, and no other. **/
bool pointsAt(const v3d::brep::BRep& mesh, const std::vector<glm::vec2>& places) {
    const auto held = [&mesh](const glm::vec2& place) {
        for (Index point = 0; point < mesh.vertexCount(); point++) {
            if (glm::distance(glm::vec2(mesh.vertex(point)->point()), place) < 1.0e-5F) {
                return true;
            }
        }
        return false;
    };
    return mesh.vertexCount() == places.size() && std::ranges::all_of(places, held);
}

BOOST_AUTO_TEST_SUITE(figure_mesh_trace_test)

/**
 * A region becomes a mesh around its paint, which shows each part of the image where the region
 * did. A turned and flipped one does too. The image traced is the one shown at rest.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_traced_where_it_shows_its_image, Bench) {
    BOOST_CHECK_EQUAL(traced(), "traced the region torso as a mesh of 4 points");
    BOOST_CHECK(pointsAt(geometry("torso"), { { -0.075F, -0.15F }, { 0.075F, -0.15F }, { 0.075F, 0.15F }, { -0.075F, 0.15F } }));

    const flat::Attachment region = attachment("wave");
    const auto rectangle = figure::makeMesh(subject("arm", "wave"), {});
    BOOST_REQUIRE(rectangle.has_value());
    (*rectangle)->redo();
    const auto chart = v3d::brep::flat::Chart::of(geometry("wave"));
    (*rectangle)->undo();
    BOOST_REQUIRE(chart.has_value());
    std::vector<std::int64_t> asked;
    // paint that reaches further to the right and the top than to the left and the bottom
    const auto pixels = [&asked](std::int64_t part) {
        asked.push_back(part);
        return picture(box({ 4U, 2U }, { 15U, 20U }));
    };
    run(mesh::trace(subject("arm", "wave"), pixels, EXACT));
    BOOST_CHECK(asked == std::vector<std::int64_t>{ atlas->parts[0].id });
    const flat::Attachment& made = attachment("wave");
    BOOST_CHECK_EQUAL(made.id, region.id);
    BOOST_CHECK(made.images() == region.images() && made.shown() == region.shown());
    BOOST_CHECK(std::get<flat::Mesh>(made.shape).colour == std::get<flat::Region>(region.shape).colour);
    BOOST_CHECK(pointsAt(geometry("wave"), { *chart->placeAt({ 0.25F, 0.375F }), *chart->placeAt({ 0.9375F, 0.375F }), *chart->placeAt({ 0.9375F, 0.9375F }),
        *chart->placeAt({ 0.25F, 0.9375F }) }));
    for (Index point = 0; point < 4; point++) {
        BOOST_CHECK_SMALL(glm::distance(uv("wave", point), chart->uvAt(place("wave", point))), 1.0e-5F);
    }
}

/**
 * Each island has an outline, a hole is filled and specks are left out, which the message says. A
 * spacing adds points inside.
 **/
BOOST_FIXTURE_TEST_CASE(islands_holes_and_specks, Bench) {
    const Painted painted = [](const glm::uvec2& pixel) {
        const bool holed = box({ 0U, 0U }, { 8U, 16U })(pixel) && !box({ 3U, 3U }, { 5U, 9U })(pixel);
        return holed || box({ 10U, 20U }, { 16U, 32U })(pixel) || pixel == glm::uvec2(12U, 2U);
    };
    BOOST_CHECK_EQUAL(run(mesh::trace(torso(), showing(painted), EXACT)), "traced the region torso as a mesh of 8 points. Left out specks of paint under 16 pixels");
    BOOST_CHECK_EQUAL(geometry("torso").faceCount(), 4U);
    mesh::Outlining spaced = EXACT;
    spaced.spacing = 0.04F;
    run(mesh::trace(torso(), showing(painted), spaced));
    BOOST_CHECK_GT(geometry("torso").vertexCount(), 8U);
}

/**
 * A mesh traced again has the weights and the targets of the nearest places on the old one, and its
 * binds. The message says so, and says that its fixed edges are gone.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_traced_again_carries_its_weights_and_shapes, Bench) {
    traced();
    run(figure::bindRegion(torso(), { body, arm }));
    // each corner has a weight of its own on the arm
    for (Index point = 0; point < 4; point++) {
        run(figure::weighRegion(torso(), { .points = { point }, .joint = arm, .weight = 0.2F * static_cast<float>(point + 1) }));
    }
    run(mesh::addPoints(torso(), { { 0.0F, 0.0F } }));
    run(mesh::fixEdges(torso(), { { 0, 4 }, { 4, 2 } }));
    BOOST_REQUIRE(deform::addTarget(attachment("torso").geometry().get(), "bulge",
        { { 1.0F, 0.0F, 0.0F }, { 2.0F, 0.0F, 0.0F }, { 3.0F, 0.0F, 0.0F }, { 4.0F, 0.0F, 0.0F }, { 5.0F, 0.0F, 0.0F } }).has_value());
    const v3d::brep::BRep old = geometry("torso");
    const auto binds = std::get<flat::Mesh>(attachment("torso").shape).binds;
    BOOST_REQUIRE_EQUAL(binds.size(), 2U);

    // the paint now reaches further on every side, so each corner is nearest to one there was
    select({ 0, 1, 2 });
    BOOST_CHECK_EQUAL(run(mesh::trace(torso(), showing(box({ 2U, 4U }, { 14U, 28U })), EXACT)),
        "traced the mesh torso again, with 4 points. The weights and blend shapes are taken from the nearest places on the old mesh. Lost 2 fixed edges");
    BOOST_CHECK(selected().empty());
    const v3d::brep::BRep& made = geometry("torso");
    BOOST_CHECK(pointsAt(made, { { -0.1125F, -0.225F }, { 0.1125F, -0.225F }, { 0.1125F, 0.225F }, { -0.1125F, 0.225F } }));
    BOOST_CHECK(std::get<flat::Mesh>(attachment("torso").shape).binds == binds);
    BOOST_CHECK(made.groups() == old.groups());
    const auto& weights = *made.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    const auto& before = *old.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    const deform::PerPoint& target = *deform::targetNamed(made.attributes(), "bulge");
    for (Index point = 0; point < 4; point++) {
        for (Index was = 0; was < 4; was++) {
            const glm::vec2 from(old.vertex(was)->point());
            if (glm::dot(glm::sign(from), glm::sign(place("torso", point))) == 2.0F) {
                BOOST_CHECK(weights[point] == before[was]);
                BOOST_CHECK(target[point] == glm::vec3(static_cast<float>(was + 1), 0.0F, 0.0F));
            }
        }
        // the image has not moved, though the mesh reaches past where it did
        BOOST_CHECK_SMALL(glm::distance(uv("torso", point), (place("torso", point) / glm::vec2(0.3F, 0.6F)) + 0.5F), 1.0e-5F);
    }
}

/**
 * A mesh whose points have taken the image elsewhere is traced where it shows it now.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_traced_where_it_shows_its_image, Bench) {
    traced();
    std::vector<v3d::brep::flat::Move> moves;
    moves.reserve(4);
    for (Index point = 0; point < 4; point++) {
        moves.push_back({ .point = point, .to = (place("torso", point) * 2.0F) + glm::vec2(1.0F, 0.0F) });
    }
    run(mesh::movePoints(torso(), moves, false));
    BOOST_CHECK_EQUAL(run(mesh::trace(torso(), showing(box({ 0U, 0U }, { 8U, 16U })), EXACT)), "traced the mesh torso again, with 4 points");
    BOOST_CHECK(pointsAt(geometry("torso"), { { 0.7F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 0.6F }, { 0.7F, 0.6F } }));
}

BOOST_FIXTURE_TEST_CASE(what_cannot_be_traced_is_refused, Bench) {
    const auto nothing = [](const glm::uvec2& /*pixel*/) { return false; };
    BOOST_CHECK_EQUAL(refused(mesh::trace(torso(), showing(nothing), EXACT)), "trace: nothing is painted on its image");
    BOOST_CHECK_EQUAL(refused(mesh::trace(torso(), showing(box({ 1U, 1U }, { 3U, 3U })), EXACT)), "trace: its image has only specks of paint");
    BOOST_CHECK_EQUAL(refused(mesh::trace(torso(), [](std::int64_t /*part*/) { return v3d::type::fail("it is gone"); }, EXACT)), "trace: it is gone");
    BOOST_CHECK(!refused(mesh::trace(torso(), showing(box({ 0U, 0U }, { 8U, 8U })), { .outline = { .tolerance = -1.0F } })).empty());
    BOOST_CHECK(!refused(mesh::trace(torso(), showing(box({ 0U, 0U }, { 8U, 8U })), { .spacing = 0.0F })).empty());
    traced();
    run(figure::linkMesh(torso(), {}, { .slot = "body", .name = "spare" }));
    BOOST_CHECK_EQUAL(refused(mesh::trace(subject("body", "spare"), showing(nothing), EXACT)),
        "trace: spare is a linked mesh, and only a region or a mesh of its own is traced");
    // every point can show one place on the image
    run(figure::makeMesh(subject("arm", "fist"), { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } }, .uvs = std::vector<glm::vec2>(3, glm::vec2(0.5F)) }));
    BOOST_CHECK_EQUAL(refused(mesh::trace(subject("arm", "fist"), showing(box({ 0U, 0U }, { 8U, 8U })), EXACT)), "trace: its UVs cover no area of the image");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
