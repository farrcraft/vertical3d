/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/Loaders.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Exports.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::brep::BRep;
using v3d::brep::Index;
namespace scene = v3d::editor::scene;

/** The last frame of the cat's clip, which starts at frame 1. **/
constexpr int LAST = 97;

/** The frames of a second. **/
constexpr float RATE = 24.0F;

/** How many joints the cat has. **/
constexpr std::size_t JOINTS = 24;

/**
 * The cat example, run on a project of its own and read back.
 **/
struct Cat final {
    explicit Cat(const std::string& name) :
        scratch(name) {
        const v3d::editor::headless::Ran ran = v3d::editor::headless::headlessHere("data/scripts/examples/cat.ts", scratch.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        document = v3d::editor::headless::saved(scratch.project());
        mesh = v3d::editor::headless::onlyMesh(*document->scene(), "Cat");
    }

    /** The mesh as the editor shows it on a frame. **/
    boost::shared_ptr<const BRep> shown(int frame) const {
        return document->scene()->evaluate(static_cast<float>(frame)).shape(*mesh).geometry;
    }

    v3d::editor::headless::Scratch scratch;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<scene::item::Mesh> mesh;
};

/**
 * Where a mesh's points are, in no order that matters.
 **/
struct Points final {
    /** The furthest any of these points is from the nearest of the others. **/
    float furthestFrom(const Points& others) const {
        float most = 0.0F;
        for (const glm::vec3& point : places) {
            float least = std::numeric_limits<float>::max();
            for (const glm::vec3& other : others.places) {
                least = std::min(least, glm::distance(point, other));
            }
            most = std::max(most, least);
        }
        return most;
    }

    std::vector<glm::vec3> places;
};

/** Where every point of a mesh is. **/
Points pointsOf(const BRep& mesh) {
    Points points;
    points.places.reserve(mesh.vertexCount());
    for (Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        points.places.push_back(mesh.vertex(vertex)->point());
    }
    return points;
}

/** The length of each half edge of a mesh. **/
std::vector<float> lengthsOf(const BRep& mesh) {
    std::vector<float> lengths;
    lengths.reserve(mesh.edgeCount());
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const v3d::brep::HalfEdge& half = *mesh.edge(edge);
        lengths.push_back(glm::distance(mesh.vertex(half.vertex())->point(), mesh.vertex(mesh.edge(half.pair())->vertex())->point()));
    }
    return lengths;
}

BOOST_AUTO_TEST_SUITE(cat_files_test)

/**
 * The cat example makes one closed mesh, bound to one skeleton. Every point follows four joints at
 * most, which are what a game plays. The two sides of the cat are each other's image at rest.
 **/
BOOST_AUTO_TEST_CASE(the_cat_example_binds_one_mesh_to_one_skeleton) {
    const Cat cat("cat_mesh");
    const BRep& mesh = *cat.mesh->geometry();
    BOOST_CHECK(mesh.validateStrict().has_value());
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        BOOST_REQUIRE_NE(mesh.edge(edge)->pair(), v3d::brep::INVALID_ID);
    }
    const Points points = pointsOf(mesh);
    Points mirrored = points;
    for (glm::vec3& point : mirrored.places) {
        point.x = -point.x;
    }
    BOOST_CHECK_SMALL(mirrored.furthestFrom(points), 1e-4F);

    const scene::Scene& in = *cat.document->scene();
    std::size_t joints = 0;
    for (const boost::shared_ptr<scene::item::Item>& item : in.items()) {
        if (scene::item::as<scene::item::Joint>(item)) {
            joints++;
            BOOST_CHECK_EQUAL(in.parent(item->id()) == nullptr, item->name() == "Hips");
        }
    }
    BOOST_CHECK_EQUAL(joints, JOINTS);
    BOOST_REQUIRE_EQUAL(cat.mesh->deformers().deformers().size(), 1U);
    BOOST_CHECK_EQUAL(cat.mesh->deformers().deformers().front().skinning.binds.size(), JOINTS);

    const std::vector<v3d::brep::weight::Influences>* const weights =
        mesh.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(weights);
    for (const v3d::brep::weight::Influences& influences : *weights) {
        float sum = 0.0F;
        for (const v3d::brep::weight::Influence& influence : influences) {
            sum += influence.weight;
        }
        BOOST_CHECK_LE(influences.size(), 4U);
        BOOST_CHECK_SMALL(sum - 1.0F, 1e-4F);
    }
}

/**
 * The cat's joints bend its mesh on every frame without tearing it or folding it flat, and its feet
 * stay on the ground. It ends its clip as it began it.
 **/
BOOST_AUTO_TEST_CASE(the_cat_moves_in_one_piece_on_its_feet) {
    const Cat cat("cat_poses");
    BOOST_CHECK_EQUAL(cat.document->scene()->timeline().end, LAST);
    const std::vector<float> rest = lengthsOf(*cat.mesh->geometry());
    for (int frame = 1; frame <= LAST; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            const boost::shared_ptr<const BRep> shape = cat.shown(frame);
            const std::vector<float> lengths = lengthsOf(*shape);
            float longer = 0.0F;
            float shorter = 1.0F;
            for (std::size_t edge = 0; edge < rest.size(); edge++) {
                longer = std::max(longer, lengths[edge] / rest[edge]);
                shorter = std::min(shorter, lengths[edge] / rest[edge]);
            }
            float low = std::numeric_limits<float>::max();
            const Points points = pointsOf(*shape);
            for (const glm::vec3& point : points.places) {
                low = std::min(low, point.y);
            }
            BOOST_CHECK_LT(longer, 2.0F);
            BOOST_CHECK_GT(shorter, 0.1F);
            BOOST_CHECK_GT(low, -0.01F);
            BOOST_CHECK_LT(low, 0.001F);
        }
    }
    BOOST_CHECK_SMALL(pointsOf(*cat.shown(LAST)).furthestFrom(pointsOf(*cat.shown(1))), 1e-4F);

    // how high a joint is on a frame
    const auto height = [&cat](const char* name, int frame) {
        const scene::Scene& in = *cat.document->scene();
        const boost::shared_ptr<scene::item::Item> joint = in.named(name);
        BOOST_REQUIRE_MESSAGE(joint, name);
        return in.evaluate(static_cast<float>(frame)).placed(joint->id()).world[3].y;
    };
    // the chest goes down in the stretch and the hips do not, and the hips go down as it sits
    BOOST_CHECK_LT(height("Chest", 25), height("Chest", 1) - 0.04F);
    BOOST_CHECK_GT(height("Hips", 25), height("Hips", 1));
    BOOST_CHECK_LT(height("Hips", 61), height("Hips", 1) - 0.1F);
    // it then lifts its left paw and not its right
    BOOST_CHECK_GT(height("Paw.L", 73), height("Paw.L", 61) + 0.05F);
    BOOST_CHECK_SMALL(height("Paw.R", 73) - height("Paw.R", 61), 1e-4F);
}

/**
 * The engine loads the cat's glTF export with a skeleton, a clip and influences, and plays it on
 * each frame as the editor shows it. The USD export holds the same skin.
 **/
BOOST_AUTO_TEST_CASE(the_cats_exports_play_as_the_editor_shows_it) {
    const Cat cat("cat_exports");
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(cat.scratch.project().string(), logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Model> loaded = manager.load<v3d::asset::media::kind::Model>("cat.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    for (const std::string& note : loaded->notes()) {
        BOOST_ERROR(note);
    }
    const v3d::model::Model& model = *loaded->model();
    BOOST_CHECK_EQUAL(model.skeleton().joints.size(), JOINTS);
    BOOST_CHECK_EQUAL(model.parts().size(), 6U);
    BOOST_REQUIRE_EQUAL(model.clips().size(), 1U);
    BOOST_CHECK_CLOSE(model.clips().front().duration, static_cast<float>(LAST) / RATE, 1e-2F);
    BOOST_REQUIRE_EQUAL(model.influences().size(), model.vertices().size());
    for (const int frame : { 1, 13, 25, 51, 61, 73, 80, LAST }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            v3d::animation::Pose pose = v3d::animation::rest(model.skeleton());
            v3d::animation::sample(model.clips().front(), static_cast<float>(frame) / RATE, &pose);
            std::vector<glm::mat4> palette;
            v3d::animation::palette(model.skeleton(), pose, &palette);
            Points played;
            played.places.reserve(model.vertices().size());
            for (std::size_t vertex = 0; vertex < model.vertices().size(); vertex++) {
                const v3d::model::Model::Influence& influence = model.influences()[vertex];
                glm::vec4 place(0.0F);
                for (int each = 0; each < 4; each++) {
                    place += influence.weights[each] * (palette[influence.joints[each]] * glm::vec4(model.vertices()[vertex].position, 1.0F));
                }
                played.places.emplace_back(place);
            }
            const Points shown = pointsOf(*cat.shown(frame));
            BOOST_CHECK_SMALL(played.furthestFrom(shown), 1e-4F);
            BOOST_CHECK_SMALL(shown.furthestFrom(played), 1e-4F);
        }
    }

    const v3d::interchange::Read read =
        v3d::interchange::usd::read((cat.scratch.project() / "cat.usda").string(), v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    BOOST_REQUIRE_EQUAL(read->scene.skins.size(), 1U);
    BOOST_CHECK_EQUAL(read->scene.skins.front().joints.size(), JOINTS);
    BOOST_REQUIRE_EQUAL(read->scene.meshes.size(), 1U);
    BOOST_CHECK_EQUAL(read->scene.meshes.front().influences.size(), cat.mesh->geometry()->vertexCount());
    BOOST_CHECK(read->scene.meshes.front().pointKeys.empty());
}

/**
 * The cat the diorama demo places is the example's glTF export, but for the rounding of its
 * numbers. An export that differs is left in data_out/, to copy over the demo's.
 **/
BOOST_AUTO_TEST_CASE(the_diorama_places_the_cat_the_example_exports) {
    const Cat cat("cat_diorama");
    const boost::filesystem::path exported = cat.scratch.project() / "cat.glb";
    const std::optional<std::string> differs = v3d::editor::exports::glbDiffers(exported, V3D_DIORAMA_CAT);
    if (differs) {
        boost::filesystem::create_directory("data_out");
        boost::filesystem::copy_file(exported, "data_out/cat.glb", boost::filesystem::copy_options::overwrite_existing);
    }
    BOOST_CHECK_MESSAGE(!differs, "the diorama's cat.glb is not what cat.ts exports: " << differs.value_or("") << ". Copy data_out/cat.glb over it");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
