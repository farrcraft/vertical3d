/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Event.h>
#include <api/animation/Mixer.h>
#include <api/animation/Skeleton.h>
#include <api/asset/Loader.h>
#include <api/asset/Manager.h>
#include <api/asset/Worker.h>
#include <api/asset/media/kind/Model.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/Failure.h>

#include <chrono>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <thread>
#include <typeinfo>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Mixer;
using v3d::asset::Worker;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t width = 16;
const uint32_t height = 16;

// a file of the asset suite's, whose contents the loader below does not read
const char* const PATH = "models/two_surfaces.glb";

/**
 * A model loader whose every model is a triangle on one joint. Its one clip lasts a second and
 * keys the second of its two events, "land", half way.
 **/
class Landing final : public v3d::asset::Loader {
 public:
    explicit Landing(const boost::shared_ptr<v3d::log::Logger>& logger) :
        Loader(typeid(v3d::asset::media::kind::Model), logger) {
    }

    v3d::asset::Loaded load(std::string_view name) override {
        const boost::shared_ptr<v3d::model::Model> model = boost::make_shared<v3d::model::Model>();
        model->vertices().resize(3);
        model->indices() = { 0, 1, 2 };
        model->materials().resize(1);
        model->parts().push_back({ 0, 3, 0 });
        model->skeleton().joints.resize(1);
        v3d::model::Model::Influence influence;
        influence.weights = glm::vec4(1.0F, 0.0F, 0.0F, 0.0F);
        model->influences().assign(3, influence);

        model->events() = { { .name = "swish" }, { .name = "land", .defaults = { .integer = 4 } } };
        v3d::animation::Clip clip;
        clip.name = "jump";
        clip.duration = 1.0F;
        clip.events = { { .time = 0.5F, .event = 1 } };
        model->clips().push_back(clip);
        return boost::make_shared<v3d::asset::media::kind::Model>(std::string(name), model,
            std::vector<boost::shared_ptr<v3d::image::Image>>());
    }
};

boost::shared_ptr<v3d::asset::Manager> landing(const v3d::test::Headless& headless) {
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    assets->registerLoader(boost::make_shared<Landing>(headless.logger), { ".glb" });
    return assets;
}

/**
 * Play an entry's clip through, and check that its one Fired notice names "land" among the
 * entry's events.
 **/
void checkLands(const MeshRegistry::Entry* entry) {
    BOOST_REQUIRE(entry != nullptr);
    BOOST_REQUIRE(entry->skin);
    const MeshRegistry::Skin& skin = *entry->skin;
    BOOST_REQUIRE_EQUAL(skin.clips.size(), 1U);

    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = skin.clips[0].duration });
    mixer.step(0.75F, skin.clips);
    std::vector<Mixer::Notice> fired;
    for (const Mixer::Notice& notice : mixer.notices()) {
        if (notice.kind == Mixer::Notice::Kind::Fired) {
            fired.push_back(notice);
        }
    }
    BOOST_REQUIRE_EQUAL(fired.size(), 1U);

    BOOST_REQUIRE_LT(fired[0].event, skin.events.size());
    const v3d::animation::Event& event = skin.events[fired[0].event];
    BOOST_CHECK_EQUAL(event.name, "land");
    BOOST_CHECK_EQUAL(event.at(skin.clips[fired[0].clip].events[fired[0].key]).integer, 4);
}

BOOST_AUTO_TEST_SUITE(mesh_events_test)

/**
 * A model loaded by path keeps its events, so what a clip fires is found from the entry alone.
 **/
BOOST_AUTO_TEST_CASE(a_loaded_model_keeps_its_events) {
    const v3d::test::Headless headless(colourFormat, width, height);
    MeshRegistry meshes(headless.logger, headless.context, landing(headless));

    const std::expected<MeshRegistry::Loaded, v3d::type::Failure> loaded = meshes.load(PATH);
    BOOST_REQUIRE(loaded.has_value());
    checkLands(meshes.resolve(loaded->handle));
    BOOST_CHECK(headless.silent());
}

/**
 * A model requested by path has its events once a poll has uploaded it.
 **/
BOOST_AUTO_TEST_CASE(a_requested_model_keeps_its_events) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<Worker> worker = boost::make_shared<Worker>();
    MeshRegistry meshes(headless.logger, headless.context, landing(headless), worker);

    const MeshHandle handle = meshes.request(PATH);
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (worker->outstanding() > 0 && std::chrono::steady_clock::now() < deadline) {
        worker->poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    BOOST_REQUIRE_EQUAL(meshes.poll(), 1U);
    checkLands(meshes.resolve(handle));
    BOOST_CHECK(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
