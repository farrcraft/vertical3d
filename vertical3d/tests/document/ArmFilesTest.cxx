/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/weight/Influence.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/figure/Arm.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::brep::weight::Influences;
using v3d::editor::test::Arm;

/** How far apart two points of the seam may be, in units of the figure. The arm is 1.5 long. **/
constexpr float CLOSED = 1.0e-5F;

/** The mesh of the sleeve that a slot shows. **/
const flat::Mesh& meshOf(const Arm& made, const std::string& name) {
    const std::vector<flat::Attachment>& all = made.figure->setup().attachments;
    const auto found = std::ranges::find(all, name, &flat::Attachment::name);
    BOOST_REQUIRE_MESSAGE(found != all.end(), name);
    return std::get<flat::Mesh>(found->shape);
}

const std::vector<Influences>& weightsOf(const Arm& made, const std::string& name) {
    const auto* const weights = meshOf(made, name).geometry->attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(weights);
    return *weights;
}

BOOST_AUTO_TEST_SUITE(arm_files_test)

/**
 * The example's arm has two meshes on three joints, and the forearm's is welded to the other. The
 * seam is closed on every frame, and no triangle of either turns over.
 **/
BOOST_AUTO_TEST_CASE(the_halves_of_an_arm_bend_as_one) {
    const Arm made;
    BOOST_CHECK_EQUAL(meshOf(made, "upper").binds.size(), 3U);
    BOOST_CHECK_EQUAL(meshOf(made, "forearm").binds.size(), 3U);
    BOOST_CHECK(meshOf(made, "upper").welds.empty());
    BOOST_CHECK_EQUAL(meshOf(made, "forearm").welds.size(), 1U);

    const std::vector<glm::vec2> straight = made.part("forearm").positions;
    float furthest = 0.0F;
    for (int frame = Arm::FIRST; frame <= Arm::LAST; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            made.document->scene()->frame(frame);
            BOOST_CHECK_SMALL(made.gap(), CLOSED);
            for (const std::string& half : Arm::halves()) {
                BOOST_CHECK_EQUAL(Arm::turnedOver(made.part(half)), 0U);
            }
            furthest = std::max(furthest, glm::distance(made.part("forearm").positions.back(), straight.back()));
        }
    }
    // the cuff goes far from where it was
    BOOST_CHECK_GT(furthest, 0.5F);
}

/**
 * The stroke at the elbow changes the weights of both meshes, which were welded before it. The seam
 * stays closed on every frame, without the stroke and with it.
 **/
BOOST_AUTO_TEST_CASE(a_stroke_at_the_elbow_changes_both_halves) {
    const Arm before("weight.paint(");
    const Arm after;
    for (const std::string& half : Arm::halves()) {
        BOOST_TEST_CONTEXT(half) {
            const std::vector<Influences>& were = weightsOf(before, half);
            const std::vector<Influences>& are = weightsOf(after, half);
            BOOST_REQUIRE_EQUAL(were.size(), are.size());
            std::size_t changed = 0;
            for (std::size_t point = 0; point < were.size(); point++) {
                changed += were[point] == are[point] ? 0U : 1U;
            }
            // more than the three points on the seam, and fewer than the whole of it
            BOOST_CHECK_GT(changed, 3U);
            BOOST_CHECK_LT(changed, were.size());
        }
    }
    // the stroke is before the keys, so the arm is bent here by its joint alone
    const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(before.document->scene()->named("Forearm"));
    BOOST_REQUIRE(joint);
    for (int turn = 0; turn <= 60; turn += 10) {
        joint->pose({ .own = { .rotation = static_cast<float>(turn) }, .rest = joint->pose().rest });
        BOOST_CHECK_SMALL(before.gap(), CLOSED);
    }
    for (int frame = Arm::FIRST; frame <= Arm::LAST; frame++) {
        after.document->scene()->frame(frame);
        BOOST_CHECK_SMALL(after.gap(), CLOSED);
    }
}

/**
 * moya's render of each frame shows nothing through the seam. The arm is one piece with no hole.
 **/
BOOST_AUTO_TEST_CASE(a_render_of_the_arm_has_no_gap) {
    const Arm made;
    v3d::editor::scene::RenderSettings settings;
    settings.size = glm::uvec2(Arm::SIZE, Arm::SIZE);
    settings.samples = 2;
    const v3d::type::camera::Camera camera = v3d::editor::render::shotCamera(Arm::view(), settings);
    for (int frame = Arm::FIRST; frame <= Arm::LAST; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            made.document->scene()->frame(frame);
            const boost::shared_ptr<v3d::image::Image> picture = made.rendered(Arm::view(), settings);
            made.whole(*picture, camera, Arm::halves());
            made.closed(*picture, camera);
        }
    }
}

/**
 * A game that loads the example's glTF export has each point of the arm where the editor puts it,
 * on every frame, within 2e-5 of a unit. The export is left where the glTF validator checks it.
 **/
BOOST_AUTO_TEST_CASE(a_game_bends_the_arm_as_the_editor_does) {
    constexpr float tolerance = 2.0e-5F;
    const Arm made;
    const boost::filesystem::path written("written");
    boost::filesystem::create_directories(written);
    boost::filesystem::copy_file(made.project / "arm.glb", written / "arm.glb", boost::filesystem::copy_options::overwrite_existing);

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(made.project.string(), logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = manager.load<v3d::asset::media::kind::Rig>("arm.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    BOOST_REQUIRE_EQUAL(loaded->figures().size(), 1U);
    BOOST_REQUIRE_EQUAL(loaded->figures().front().clips.size(), 1U);
    const rig::Rig& game = *loaded->figures().front().rig;
    const rig::Clip& clip = loaded->figures().front().clips.front();
    const float rate = made.document->scene()->timeline().rate;
    std::vector<rig::Part> parts;
    for (int frame = Arm::FIRST; frame <= Arm::LAST; frame++) {
        made.document->scene()->frame(frame);
        rig::Pose pose = rig::rest(game);
        rig::sample(game, clip, static_cast<float>(frame) / rate, &pose);
        rig::parts(game, pose, 0, &parts);
        BOOST_REQUIRE_EQUAL(parts.size(), 3U);
        for (const rig::Part& played : parts) {
            const std::string& slot = game.slots[played.slot].name;
            BOOST_TEST_CONTEXT(slot << " on frame " << frame) {
                const rig::Part drawn = made.part(slot);
                BOOST_CHECK(played.indices == drawn.indices);
                BOOST_REQUIRE_EQUAL(played.positions.size(), drawn.positions.size());
                for (std::size_t point = 0; point < played.positions.size(); point++) {
                    BOOST_CHECK_SMALL(glm::distance(played.positions[point], drawn.positions[point]), tolerance);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
