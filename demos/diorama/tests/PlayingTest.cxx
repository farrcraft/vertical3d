/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Mixer.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/ecs/component/Mixer.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <api/render/realtime/resource/DecodedModel.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <demos/diorama/src/Playing.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::render::realtime::resource::MeshRegistry;

/** How many steps a second the engine simulates. **/
constexpr int STEPS = 60;

/** How many seconds the cat's clip lasts, from its first key to its last. **/
constexpr int LASTS = 4;

/**
 * The cat the village places, decoded as the renderer reads it, with no upload.
 **/
boost::shared_ptr<const v3d::model::Model> cat() {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets("data/", logger);
    v3d::asset::media::registerLoaders(assets, logger);
    const v3d::render::realtime::resource::DecodedModel decoded = v3d::render::realtime::resource::decodeModel(assets, "models/cat.glb").value();
    BOOST_REQUIRE(decoded.model);
    return decoded.model;
}

/** What the registry's entry of a model would keep of its skeleton and clips. **/
boost::shared_ptr<const MeshRegistry::Skin> skinOf(const v3d::model::Model& model) {
    return boost::make_shared<MeshRegistry::Skin>(MeshRegistry::Skin{ .skeleton = model.skeleton(), .clips = model.clips(), .events = model.events() });
}

/** Where a mixer puts every vertex of a model, as the skinned shaders move them. **/
std::vector<glm::vec3> posed(const v3d::model::Model& model, const v3d::ecs::component::Mixer& mixer) {
    v3d::animation::Solved solved;
    v3d::ecs::component::solve(mixer, &solved);
    std::vector<glm::mat4> palette;
    v3d::animation::palette(model.skeleton(), solved, &palette);
    std::vector<glm::vec3> places;
    places.reserve(model.vertices().size());
    for (std::size_t vertex = 0; vertex < model.vertices().size(); vertex++) {
        const v3d::model::Model::Influence& influence = model.influences()[vertex];
        glm::vec4 place(0.0F);
        for (int each = 0; each < 4; each++) {
            place += influence.weights[each] * (palette[influence.joints[each]] * glm::vec4(model.vertices()[vertex].position, 1.0F));
        }
        places.emplace_back(place);
    }
    return places;
}

/** The furthest any vertex is from where it was. **/
float moved(const std::vector<glm::vec3>& from, const std::vector<glm::vec3>& to) {
    float most = 0.0F;
    for (std::size_t vertex = 0; vertex < from.size(); vertex++) {
        most = std::max(most, glm::distance(from[vertex], to[vertex]));
    }
    return most;
}

BOOST_AUTO_TEST_SUITE(playing_test)

/**
 * The cat has a skeleton, a clip that moves every joint, and influences for every vertex. Each
 * vertex follows joints the skeleton has, by weights that sum to one.
 **/
BOOST_AUTO_TEST_CASE(the_cat_loads_with_a_skeleton_a_clip_and_influences) {
    const boost::shared_ptr<const v3d::model::Model> model = cat();
    const std::size_t joints = model->skeleton().joints.size();
    BOOST_TEST(joints == 24U);
    BOOST_REQUIRE_EQUAL(model->clips().size(), 1U);
    std::vector<bool> keyed(joints, false);
    for (const v3d::animation::Channel& channel : model->clips().front().channels) {
        keyed.at(channel.joint) = true;
    }
    BOOST_TEST(std::ranges::count(keyed, true) == static_cast<std::ptrdiff_t>(joints));
    BOOST_REQUIRE(!model->vertices().empty());
    BOOST_REQUIRE_EQUAL(model->influences().size(), model->vertices().size());
    for (const v3d::model::Model::Influence& influence : model->influences()) {
        float sum = 0.0F;
        for (int each = 0; each < 4; each++) {
            BOOST_REQUIRE_LT(influence.joints[each], joints);
            sum += influence.weights[each];
        }
        BOOST_CHECK_SMALL(sum - 1.0F, 1.0e-4F);
    }
}

/**
 * The cat's clip loops without a pause. Stepped as the diorama steps it, the cat stands as it began
 * after a whole time through, and has moved well away from there half way. The clip begins at its
 * first key and not at zero, so the time through is the four seconds between its first key and its
 * last.
 **/
BOOST_AUTO_TEST_CASE(the_cat_plays_its_clip_round_and_round) {
    const boost::shared_ptr<const v3d::model::Model> model = cat();
    v3d::ecs::component::Mixer mixer = diorama::playing(skinOf(*model));
    const v3d::animation::Mixer::Start start = diorama::looping(0, model->clips());
    BOOST_TEST(start.loops);
    BOOST_CHECK_CLOSE(start.end - start.begin, static_cast<float>(LASTS), 1.0e-2F);

    const std::vector<glm::vec3> began = posed(*model, mixer);
    for (int time = 0; time < 2; time++) {
        BOOST_TEST_CONTEXT("time " << time) {
            for (int step = 1; step <= STEPS * LASTS; step++) {
                v3d::ecs::component::advance(&mixer, 1.0F / static_cast<float>(STEPS));
                if (step == STEPS * LASTS / 2) {
                    BOOST_CHECK_GT(moved(began, posed(*model, mixer)), 0.05F);
                }
            }
            BOOST_CHECK_SMALL(moved(began, posed(*model, mixer)), 1.0e-3F);
        }
    }
}

/**
 * A skinned model with no clips plays nothing, and is drawn as it was bound.
 **/
BOOST_AUTO_TEST_CASE(a_skin_with_no_clips_stands_at_rest) {
    const boost::shared_ptr<const v3d::model::Model> model = cat();
    v3d::ecs::component::Mixer mixer = diorama::playing(boost::make_shared<MeshRegistry::Skin>(MeshRegistry::Skin{ .skeleton = model->skeleton(), .clips = {} }));
    const std::vector<glm::vec3> began = posed(*model, mixer);
    v3d::ecs::component::advance(&mixer, 1.0F);
    BOOST_TEST(moved(began, posed(*model, mixer)) == 0.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
