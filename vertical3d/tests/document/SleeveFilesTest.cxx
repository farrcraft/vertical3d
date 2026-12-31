/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/tests/support/figure/Sleeve.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace render = v3d::editor::render;
namespace rig = v3d::animation::rig;
using v3d::brep::Index;
using v3d::brep::weight::Influences;
using v3d::editor::test::Sleeve;

/** The points the sleeve has before the example adds the last. **/
constexpr std::size_t POINTS = 18;

/** The mesh that the default skin has for the sleeve. **/
const flat::Mesh& meshOf(const Sleeve& made) {
    const std::vector<flat::Attachment>& all = made.figure->setup().attachments;
    const auto found = std::ranges::find_if(all, [](const flat::Attachment& each) { return std::holds_alternative<flat::Mesh>(each.shape); });
    BOOST_REQUIRE(found != all.end());
    return std::get<flat::Mesh>(found->shape);
}

const std::vector<Influences>& weightsOf(const v3d::brep::BRep& mesh) {
    const auto* const weights = mesh.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(weights);
    return *weights;
}

/** How many triangles of a part face away, or have no area. **/
std::size_t turnedOver(const rig::Part& part) {
    std::size_t count = 0;
    for (std::size_t each = 0; each + 2 < part.indices.size(); each += 3) {
        const glm::vec2 corner = part.positions[part.indices[each]];
        const glm::vec2 one = part.positions[part.indices[each + 1]] - corner;
        const glm::vec2 two = part.positions[part.indices[each + 2]] - corner;
        count += (one.x * two.y) - (one.y * two.x) > 0.0F ? 0U : 1U;
    }
    return count;
}

BOOST_AUTO_TEST_SUITE(sleeve_files_test)

/**
 * The example traces a painted sleeve and fixes an edge along its elbow. The sleeve bends with none
 * of its triangles turned over. The one linked to it shows another image, and is the same shape on
 * each frame.
 **/
BOOST_AUTO_TEST_CASE(two_sleeves_bend_alike) {
    const Sleeve made;
    const v3d::brep::BRep& mesh = *meshOf(made).geometry;
    BOOST_CHECK_EQUAL(mesh.vertexCount(), POINTS + 1);
    const auto* const fixed = mesh.attributes().values<bool>(v3d::brep::flat::FIXED);
    BOOST_REQUIRE(fixed);
    // the edge along the elbow is in two parts, with the last point between them
    const std::vector<flat::outline::Ends> ends = flat::outline::endsOf(mesh);
    for (const flat::outline::Ends& wanted : { flat::outline::Ends{ 14, 18 }, flat::outline::Ends{ 15, 18 } }) {
        const auto found = std::ranges::find(ends, wanted);
        BOOST_REQUIRE(found != ends.end());
        BOOST_CHECK((*fixed)[static_cast<std::size_t>(found - ends.begin())]);
    }
    BOOST_CHECK_EQUAL(std::ranges::count_if(made.figure->setup().attachments,
        [](const flat::Attachment& each) { return std::holds_alternative<flat::LinkedMesh>(each.shape); }), 1);

    made.stand(1, Sleeve::Skin::Traced);
    const rig::Part straight = made.part();
    const std::string image = made.image();
    for (int frame = 1; frame <= Sleeve::BENT; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            made.stand(frame, Sleeve::Skin::Traced);
            const rig::Part first = made.part();
            BOOST_CHECK_EQUAL(turnedOver(first), 0U);
            made.stand(frame, Sleeve::Skin::Linked);
            const rig::Part second = made.part();
            BOOST_CHECK_NE(made.image(), image);
            BOOST_CHECK(second.positions == first.positions);
            BOOST_CHECK(second.indices == first.indices);
        }
    }
    // the cuff is far from where it was, and the shoulder has not moved
    const rig::Part bent = made.part();
    BOOST_CHECK_GT(glm::distance(bent.positions.at(5), straight.positions.at(5)), 0.5F);
    BOOST_CHECK_SMALL(glm::distance(bent.positions.at(0), straight.positions.at(0)), 1e-5F);
}

/**
 * The traced sleeve bends smoothly by the weights of its bind alone. The forearm takes more of each
 * edge across the elbow than of the one before. None of its triangles turns over.
 **/
BOOST_AUTO_TEST_CASE(a_bound_sleeve_bends_with_no_weight_set) {
    const Sleeve made("region.weigh(");
    const v3d::brep::BRep& mesh = *meshOf(made).geometry;
    BOOST_REQUIRE_EQUAL(mesh.vertexCount(), POINTS);
    BOOST_REQUIRE_EQUAL(mesh.groups().size(), 2U);
    const auto forearm = [&mesh](Index point) { return v3d::brep::weight::weightOf(mesh, point, 1); };
    for (const Index side : { 0U, 1U }) {
        BOOST_CHECK_LT(forearm(side == 0 ? 0 : 11), 0.05F);
        BOOST_CHECK_GT(forearm(12 + side), 0.05F);
        BOOST_CHECK_LT(forearm(12 + side), 0.45F);
        BOOST_CHECK_CLOSE(forearm(14 + side), 0.5F, 10.0F);
        BOOST_CHECK_GT(forearm(16 + side), 0.55F);
        BOOST_CHECK_LT(forearm(16 + side), 0.95F);
        BOOST_CHECK_GT(forearm(side == 0 ? 5 : 6), 0.9F);
    }
    const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(made.document->scene()->named("Forearm"));
    BOOST_REQUIRE(joint);
    for (int turn = 0; turn <= 70; turn += 10) {
        joint->pose({ .own = { .rotation = static_cast<float>(turn) }, .rest = joint->pose().rest });
        BOOST_CHECK_MESSAGE(turnedOver(made.part()) == 0U, "at " << turn << " degrees");
    }
}

/**
 * The point the example adds to the bound sleeve follows both joints alike, as the edge it is put
 * on does. Every other point has the weights and the place it had before.
 **/
BOOST_AUTO_TEST_CASE(a_point_added_leaves_the_weights_of_the_others) {
    const Sleeve before("region.add_point_on_edge(");
    const Sleeve after;
    const v3d::brep::BRep& old = *meshOf(before).geometry;
    const v3d::brep::BRep& mesh = *meshOf(after).geometry;
    BOOST_REQUIRE_EQUAL(old.vertexCount(), POINTS);
    BOOST_REQUIRE_EQUAL(mesh.vertexCount(), POINTS + 1);
    const std::vector<Influences>& were = weightsOf(old);
    const std::vector<Influences>& weights = weightsOf(mesh);
    BOOST_CHECK(old.groups() == mesh.groups());
    std::size_t shared = 0;
    for (Index point = 0; point < POINTS; point++) {
        BOOST_CHECK(weights[point] == were[point]);
        BOOST_CHECK(mesh.vertex(point)->point() == old.vertex(point)->point());
        shared += were[point].size() == 2U ? 1U : 0U;
    }
    BOOST_CHECK_EQUAL(shared, 6U);
    BOOST_REQUIRE_EQUAL(weights[POINTS].size(), 2U);
    BOOST_CHECK_CLOSE(weights[POINTS][0].weight, 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(weights[POINTS][1].weight, 0.5F, 0.01F);
}

/**
 * moya's render of each sleeve, bent, has no gap along the outline of its paint.
 **/
BOOST_AUTO_TEST_CASE(a_render_of_a_bent_sleeve_has_no_gap) {
    const Sleeve made;
    v3d::editor::scene::RenderSettings settings;
    settings.size = glm::uvec2(Sleeve::SIZE, Sleeve::SIZE);
    settings.samples = 2;
    const v3d::type::camera::Camera camera = render::shotCamera(Sleeve::view(), settings);
    for (const Sleeve::Skin skin : { Sleeve::Skin::Traced, Sleeve::Skin::Linked }) {
        BOOST_TEST_CONTEXT("skin " << static_cast<int>(skin)) {
            made.stand(Sleeve::BENT, skin);
            render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(),
                [held = made.figures](const std::string& path) { return held->images().picture(path); });
            delegate.render(*made.document->scene(), Sleeve::view(), settings);
            constexpr std::chrono::milliseconds pause{ 10 };
            constexpr int tries = 6000;
            for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
                std::this_thread::sleep_for(pause);
            }
            BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
            const boost::shared_ptr<v3d::image::Image> picture = delegate.picture(render::Delegate::Channel::Beauty);
            BOOST_REQUIRE(picture);
            made.whole(*picture, camera);
        }
    }
}

/**
 * A game loads the example's glTF export, with both skins and the bend as one clip.
 **/
BOOST_AUTO_TEST_CASE(a_game_loads_the_sleeves) {
    const Sleeve made;
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(made.project.string(), logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = manager.load<v3d::asset::media::kind::Rig>("sleeve.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    BOOST_REQUIRE_EQUAL(loaded->figures().size(), 1U);
    BOOST_CHECK_EQUAL(loaded->figures().front().rig->skins.size(), 2U);
    BOOST_CHECK_EQUAL(loaded->figures().front().clips.size(), 1U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
