/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/Loader.h>
#include <api/asset/Worker.h>
#include <api/asset/media/Loaders.h>
#include <api/asset/media/kind/Image.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/loader/Image.h>
#include <api/image/Image.h>
#include <api/image/reader/Png.h>
#include <api/log/Logger.h>
#include <api/render/realtime/resource/DecodedModel.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>
#include <api/render/tests/device/support/Headless.h>
#include <spdlog/sinks/ringbuffer_sink.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::asset::Worker;
using v3d::render::realtime::frame::DrawItem;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::resource::PipelineHandle;
using v3d::render::realtime::vulkan::frame::Capture;
using v3d::render::realtime::frame::Recorder;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::vulkan::pipeline::Builder;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t width = 16;
const uint32_t height = 16;

const uint32_t vertexShader[] =
#include "shaders/depth.vert.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t coverShader[] =
#include "shaders/scene.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t albedoShader[] =
#include "shaders/albedo.frag.inc"
;  // NOLINT(whitespace/semicolon)

/**
 * A PNG loader that counts its loads, so a case can see whether a picture was decoded.
 **/
class CountingPng final : public v3d::asset::Loader {
 public:
    explicit CountingPng(const boost::shared_ptr<v3d::log::Logger>& logger) :
        Loader(typeid(v3d::asset::media::kind::Image), logger),
        png_(logger) {
    }

    v3d::asset::Loaded load(std::string_view name) override {
        loads_++;
        return png_.load(name);
    }

    unsigned int loads() const {
        return loads_;
    }

 private:
    v3d::asset::media::loader::Image png_;
    unsigned int loads_ = 0;
};

/**
 * A model loader whose every model decodes with a triangle and no parts, which upload() refuses.
 **/
class Partless final : public v3d::asset::Loader {
 public:
    explicit Partless(const boost::shared_ptr<v3d::log::Logger>& logger) :
        Loader(typeid(v3d::asset::media::kind::Model), logger) {
    }

    v3d::asset::Loaded load(std::string_view name) override {
        const boost::shared_ptr<v3d::model::Model> model = boost::make_shared<v3d::model::Model>();
        model->vertices().resize(3);
        model->indices() = { 0, 1, 2 };
        return boost::make_shared<v3d::asset::media::kind::Model>(std::string(name), model,
            std::vector<boost::shared_ptr<v3d::image::Image>>());
    }
};

/**
 * A registry loading from the asset suite's fixtures. The build passes their directory in
 * V3D_ASSET_FIXTURES instead of copying them.
 **/
boost::shared_ptr<MeshRegistry> registry(v3d::test::Headless* headless) {
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger);
    v3d::asset::media::registerLoaders(*assets, headless->logger);
    return boost::make_shared<MeshRegistry>(headless->logger, headless->context, assets);
}

/**
 * A registry like registry(), which requests through a worker.
 **/
boost::shared_ptr<MeshRegistry> requesting(v3d::test::Headless* headless, Worker* worker) {
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger);
    v3d::asset::media::registerLoaders(*assets, headless->logger);
    // the registry shares the worker without owning it, and each case outlives both
    const boost::shared_ptr<Worker> shared(worker, [](Worker*) {});
    return boost::make_shared<MeshRegistry>(headless->logger, headless->context, assets, shared);
}

/**
 * Poll a worker until every job's completion has run, or ten seconds pass.
 *
 * @return whether everything completed
 **/
bool drain(Worker* worker) {
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (worker->outstanding() > 0) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        worker->poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

/**
 * Two triangles in code, a part each, naming a texture apiece - empty for none.
 **/
v3d::model::Model twoParts(const std::string& first, const std::string& second) {
    v3d::model::Model model;
    const glm::vec3 corners[6] = {{0, 0, 0.5F}, {1, 0, 0.5F}, {0, 1, 0.5F}, {1, 0, 0.5F}, {1, 1, 0.5F}, {0, 1, 0.5F}};
    for (const glm::vec3& corner : corners) {
        v3d::model::Model::Vertex vertex;
        vertex.position = corner;
        model.vertices().push_back(vertex);
    }
    model.indices() = {0, 1, 2, 3, 4, 5};
    v3d::model::Model::Material material;
    material.baseColourTexture = first;
    model.materials().push_back(material);
    material.baseColourTexture = second;
    model.materials().push_back(material);
    model.parts().push_back({0, 3, 0});
    model.parts().push_back({3, 3, 1});
    return model;
}

/**
 * One triangle in code, naming a texture beside the fixtures.
 **/
v3d::model::Model triangle(const std::string& texture) {
    v3d::model::Model model;
    model.vertices().resize(3);
    model.vertices()[0].position = glm::vec3(-0.5F, -0.5F, 0.5F);
    model.vertices()[1].position = glm::vec3(0.5F, -0.5F, 0.5F);
    model.vertices()[2].position = glm::vec3(0.0F, 0.5F, 0.5F);
    model.indices() = {0, 1, 2};
    v3d::model::Model::Material material;
    material.baseColourTexture = texture;
    model.materials().push_back(material);
    model.parts().push_back({0, 3, 0});
    return model;
}

BOOST_AUTO_TEST_SUITE(mesh_registry_test)

/**
 * A path asked for twice is one upload and one handle, so a hundred props drawn from one file
 * cost one mesh.
 **/
BOOST_AUTO_TEST_CASE(a_path_loaded_twice_is_one_upload) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshHandle first = meshes->load("models/three_primitives.glb").value().handle;
    const MeshHandle second = meshes->load("models/three_primitives.glb").value().handle;

    BOOST_CHECK(first == second);
    BOOST_CHECK_EQUAL(meshes->count(), 1U);
    const MeshRegistry::Entry* entry = meshes->resolve(first);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_CHECK(entry->mesh->indexCount() > 0);
    BOOST_REQUIRE_EQUAL(entry->parts.size(), 1U);
    // the fixture names an albedo.png that is not beside it, so it is drawn white
    BOOST_CHECK(entry->parts[0].texture == headless.context->textures()->white());
    BOOST_CHECK(headless.silent());
}

/**
 * An albedo drawn white is named in the notes load() returns, with why. A model loaded before
 * is not read again, and has no notes.
 **/
BOOST_AUTO_TEST_CASE(an_albedo_drawn_white_is_in_the_notes) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const std::expected<MeshRegistry::Loaded, v3d::type::Failure> first = meshes->load("models/three_primitives.glb");
    BOOST_REQUIRE(first);
    BOOST_REQUIRE_EQUAL(first->notes.size(), 1U);
    BOOST_CHECK(first->notes[0].starts_with("The albedo models/albedo.png is drawn white: "));

    const std::expected<MeshRegistry::Loaded, v3d::type::Failure> again = meshes->load("models/three_primitives.glb");
    BOOST_REQUIRE(again);
    BOOST_CHECK(again->notes.empty());
    BOOST_CHECK(headless.silent());
}

/**
 * A path that is not a model is refused with why, and nothing is registered under it.
 **/
BOOST_AUTO_TEST_CASE(a_path_that_is_not_a_model_is_refused) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const std::expected<MeshRegistry::Loaded, v3d::type::Failure> loaded = meshes->load("no_such_model.glb");
    BOOST_REQUIRE(!loaded);
    BOOST_CHECK(loaded.error().reason.starts_with("Unable to load a model from no_such_model.glb: "));
    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * An image a .glb carries in its own buffer is uploaded as the entry's albedo.
 **/
BOOST_AUTO_TEST_CASE(an_embedded_albedo_is_uploaded) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshRegistry::Entry* entry = meshes->resolve(meshes->load("models/embedded_texture.glb").value().handle);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_REQUIRE_EQUAL(entry->parts.size(), 1U);
    const boost::shared_ptr<v3d::render::realtime::resource::Textures> textures = headless.context->textures();
    BOOST_CHECK(entry->parts[0].texture != textures->white());
    BOOST_CHECK(textures->slot(entry->parts[0].texture) != textures->slot(textures->white()));
    BOOST_CHECK(entry->parts[0].material == textures->material());
    BOOST_CHECK(headless.silent());
}

/**
 * Two models naming one image share one texture and its slot, and the albedo outlives the first
 * of them to be released. Once the last is released, the texture resolves to nothing and its
 * handle reads the white texture's slot.
 **/
BOOST_AUTO_TEST_CASE(two_models_naming_one_image_share_its_texture) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshHandle crate = meshes->add("crate", triangle("pixel.png"));
    const MeshHandle barrel = meshes->add("barrel", triangle("pixel.png"));
    BOOST_REQUIRE(crate != barrel);

    const MeshRegistry::Part crateEntry = meshes->resolve(crate)->parts.at(0);
    const MeshRegistry::Part barrelEntry = meshes->resolve(barrel)->parts.at(0);
    BOOST_CHECK(crateEntry.texture != headless.context->textures()->white());
    BOOST_CHECK(crateEntry.texture == barrelEntry.texture);
    const boost::shared_ptr<v3d::render::realtime::resource::Textures> textures = headless.context->textures();
    const uint32_t slot = textures->slot(barrelEntry.texture);
    BOOST_CHECK(slot != textures->slot(textures->white()));

    BOOST_CHECK(meshes->release(crate));
    BOOST_CHECK(meshes->resolve(crate) == nullptr);
    BOOST_CHECK(headless.context->resources()->texture(barrelEntry.texture) != nullptr);
    BOOST_CHECK_EQUAL(textures->slot(barrelEntry.texture), slot);

    // the last user's release releases the albedo
    BOOST_CHECK(meshes->release(barrel));
    BOOST_CHECK(headless.context->resources()->texture(barrelEntry.texture) == nullptr);
    BOOST_CHECK_EQUAL(textures->slot(barrelEntry.texture), textures->slot(textures->white()));
    headless.submit(headless.context->ring()->begin());
    headless.context->ring()->waitIdle();
    BOOST_CHECK(headless.silent());
}

/**
 * A context with no colour format, so that no 2D pipeline can be built against it, still
 * uploads a texture and registers a textured mesh. Textures belong to the device context, not
 * to the quad renderer, so uploading one compiles no pipeline.
 **/
BOOST_AUTO_TEST_CASE(a_context_that_draws_nothing_still_loads_textures) {
    v3d::test::Headless headless(VK_FORMAT_UNDEFINED, width, height);
    const unsigned char pixel[4] = {0x10, 0x20, 0x30, 0xFF};
    const v3d::render::realtime::resource::TextureHandle texture = headless.context->textures()->texture(pixel, 1, 1, 4).value();
    BOOST_CHECK(headless.context->resources()->texture(texture) != nullptr);
    BOOST_CHECK(headless.context->textures()->slot(texture) != headless.context->textures()->slot(headless.context->textures()->white()));

    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);
    const MeshHandle crate = meshes->add("crate", triangle("pixel.png"));
    BOOST_REQUIRE(meshes->resolve(crate) != nullptr);
    BOOST_CHECK(meshes->resolve(crate)->parts.at(0).texture != headless.context->textures()->white());
    BOOST_CHECK(!headless.context->hasQuads());
    BOOST_CHECK(headless.silent());
}

/**
 * A file whose surfaces differ is one entry in parts, each with its own range and base colour,
 * in the order the model holds them.
 **/
BOOST_AUTO_TEST_CASE(a_file_in_parts_is_an_entry_in_parts) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshRegistry::Entry* entry = meshes->resolve(meshes->load("models/two_surfaces.glb").value().handle);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_REQUIRE_EQUAL(entry->parts.size(), 2U);
    BOOST_CHECK_EQUAL(entry->parts[0].firstIndex, 0U);
    BOOST_CHECK_EQUAL(entry->parts[0].indexCount, 6U);
    BOOST_CHECK(entry->parts[0].baseColour == glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(entry->parts[1].firstIndex, 6U);
    BOOST_CHECK_EQUAL(entry->parts[1].indexCount, 3U);
    BOOST_CHECK(entry->parts[1].baseColour == glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    BOOST_CHECK(headless.silent());
}

/**
 * Each part has its own albedo: one part naming an image draws it while the other draws white,
 * and releasing the entry releases the image.
 **/
BOOST_AUTO_TEST_CASE(each_part_has_its_own_albedo) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshHandle handle = meshes->add("half textured", twoParts("pixel.png", ""));
    const MeshRegistry::Entry entry = *meshes->resolve(handle);
    BOOST_REQUIRE_EQUAL(entry.parts.size(), 2U);
    BOOST_CHECK(entry.parts[0].texture != headless.context->textures()->white());
    BOOST_CHECK(entry.parts[1].texture == headless.context->textures()->white());

    BOOST_CHECK(meshes->release(handle));
    BOOST_CHECK(headless.context->resources()->texture(entry.parts[0].texture) == nullptr);
    // the white texture is the quads' own, and no part releases it
    BOOST_CHECK(headless.context->resources()->texture(entry.parts[1].texture) != nullptr);
    BOOST_CHECK(headless.silent());
}

/**
 * Two parts naming one image share it, and it is released once, with the entry, not when the
 * first of the two parts is released.
 **/
BOOST_AUTO_TEST_CASE(two_parts_naming_one_image_share_it) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const MeshHandle twice = meshes->add("twice", twoParts("pixel.png", "pixel.png"));
    const MeshHandle once = meshes->add("once", triangle("pixel.png"));
    const MeshRegistry::Entry entry = *meshes->resolve(twice);
    BOOST_REQUIRE_EQUAL(entry.parts.size(), 2U);
    BOOST_CHECK(entry.parts[0].texture == entry.parts[1].texture);
    BOOST_CHECK(entry.parts[0].material == entry.parts[1].material);

    BOOST_CHECK(meshes->release(twice));
    BOOST_CHECK(headless.context->resources()->texture(entry.parts[0].texture) != nullptr);
    BOOST_CHECK(meshes->release(once));
    BOOST_CHECK(headless.context->resources()->texture(entry.parts[0].texture) == nullptr);
    BOOST_CHECK(headless.silent());
}

/**
 * A decoded model is uploaded under its path, and a second upload of the same path returns the
 * first handle.
 **/
BOOST_AUTO_TEST_CASE(a_decoded_model_is_uploaded_once) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);

    const v3d::render::realtime::resource::DecodedModel decoded = v3d::render::realtime::resource::decodeModel(*assets, "models/embedded_texture.glb").value();
    const MeshHandle first = meshes.add(decoded);
    const MeshHandle second = meshes.add(decoded);

    BOOST_CHECK(first == second);
    BOOST_CHECK_EQUAL(meshes.count(), 1U);
    BOOST_CHECK(meshes.load("models/embedded_texture.glb").value().handle == first);
    const MeshRegistry::Entry* entry = meshes.resolve(first);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_REQUIRE(!entry->parts.empty());
    BOOST_CHECK(entry->parts[0].texture != headless.context->textures()->white());
    BOOST_CHECK(headless.silent());
}

/**
 * A decoded model without one albedo per material, or with no model at all, is refused and
 * registers nothing.
 **/
BOOST_AUTO_TEST_CASE(a_decoded_model_without_its_albedos_is_refused) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    v3d::render::realtime::resource::DecodedModel missing;
    missing.path = "short";
    missing.model = boost::make_shared<const v3d::model::Model>(twoParts("", ""));
    missing.albedos.resize(1);
    BOOST_CHECK_THROW(meshes->add(missing), std::runtime_error);

    v3d::render::realtime::resource::DecodedModel empty;
    empty.path = "empty";
    BOOST_CHECK_THROW(meshes->add(empty), std::runtime_error);

    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * An albedo another entry already uploaded is not read again.
 **/
BOOST_AUTO_TEST_CASE(an_uploaded_albedo_is_not_read_again) {
    const v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    const boost::shared_ptr<CountingPng> png = boost::make_shared<CountingPng>(headless.logger);
    assets->registerLoader(png, {".png"});
    MeshRegistry meshes(headless.logger, headless.context, assets);

    const MeshHandle crate = meshes.add("crate", triangle("pixel.png"));
    const MeshHandle barrel = meshes.add("barrel", triangle("pixel.png"));

    BOOST_CHECK_EQUAL(png->loads(), 1U);
    BOOST_CHECK(meshes.resolve(crate)->parts.at(0).texture == meshes.resolve(barrel)->parts.at(0).texture);
    BOOST_CHECK(headless.silent());
}

/**
 * A part outside the model's indices or its materials is refused, rather than drawing another
 * part's triangles.
 **/
BOOST_AUTO_TEST_CASE(a_part_outside_the_model_is_refused) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    v3d::model::Model past = twoParts("", "");
    past.parts()[1].indexCount = 4;
    BOOST_CHECK_THROW(meshes->add("past the indices", past), std::runtime_error);

    v3d::model::Model unknown = twoParts("", "");
    unknown.parts()[1].material = 2;
    BOOST_CHECK_THROW(meshes->add("an unknown material", unknown), std::runtime_error);

    v3d::model::Model none = twoParts("", "");
    none.parts().clear();
    BOOST_CHECK_THROW(meshes->add("no parts", none), std::runtime_error);

    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * A registry can be destroyed while its meshes are still being uploaded. No frame is begun here,
 * so nothing has waited for the copies when the registry goes. The meshes are retired and not
 * destroyed, and the validation layer reports no errors.
 **/
BOOST_AUTO_TEST_CASE(a_registry_destroyed_in_flight_outlives_its_uploads) {
    v3d::test::Headless headless(colourFormat, width, height);
    boost::shared_ptr<MeshRegistry> meshes = registry(&headless);
    meshes->add("triangle", triangle(""));
    const std::size_t uploads = headless.context->ring()->retiring();

    meshes.reset();

    BOOST_CHECK_EQUAL(headless.context->ring()->retiring(), uploads + 1U);
    BOOST_CHECK(headless.silent());
}

/**
 * A mesh released while the frame drawing it is still in flight is not destroyed under that
 * frame, as with a texture: it is destroyed once the frames in flight have finished. The case
 * passes if the validation layer reports no errors.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_released_in_flight_outlives_its_frame) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);
    const MeshHandle handle = meshes->add("triangle", triangle(""));

    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});

    // a depth-only draw of the model's positions, which is all the stride needs to agree on
    Builder builder(headless.device);
    builder.name("mesh-depth")
        .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
        .vertexBinding({.binding = 0, .stride = sizeof(v3d::model::Model::Vertex)})
        .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0})
        .cull(VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE)
        .depth(true, true)
        .depthFormat(target->depthFormat())
        .colourFormats({});
    const PipelineHandle pipeline = headless.context->resources()->add(builder.build(headless.context->pipelineCache()));

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("depth");
    pass->target(target);
    pass->depth(true);
    DrawItem item;
    item.pipeline = pipeline;
    meshes->resolve(handle)->mesh->describe(&item);
    pass->submit(item);

    VkCommandBuffer commands = headless.context->ring()->begin();
    Recorder::record(commands, frame, Recorder::Target(), *headless.context->resources());
    headless.submit(commands);

    BOOST_CHECK(meshes->release(handle));
    for (uint32_t turn = 0; turn <= headless.context->ring()->framesInFlight(); turn++) {
        headless.submit(headless.context->ring()->begin());
    }
    headless.context->ring()->waitIdle();

    BOOST_CHECK(headless.silent());
}

/**
 * A mesh released after an item drawing it is queued, and before the frame is begun, is still
 * drawn by that frame. It is destroyed only once that frame has finished. The case passes if the
 * validation layer reports no errors.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_released_after_its_items_are_queued_outlives_its_frame) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);
    const MeshHandle handle = meshes->add("triangle", triangle(""));

    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});

    Builder builder(headless.device);
    builder.name("mesh-depth")
        .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
        .vertexBinding({.binding = 0, .stride = sizeof(v3d::model::Model::Vertex)})
        .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0})
        .cull(VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE)
        .depth(true, true)
        .depthFormat(target->depthFormat())
        .colourFormats({});
    const PipelineHandle pipeline = headless.context->resources()->add(builder.build(headless.context->pipelineCache()));

    // one frame submitted first, so the ring has begun a frame before the release
    headless.submitAndWait(headless.context->ring()->begin());

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("depth");
    pass->target(target);
    pass->depth(true);
    DrawItem item;
    item.pipeline = pipeline;
    meshes->resolve(handle)->mesh->describe(&item);
    pass->submit(item);

    BOOST_CHECK(meshes->release(handle));

    VkCommandBuffer commands = headless.context->ring()->begin();
    Recorder::record(commands, frame, Recorder::Target(), *headless.context->resources());
    headless.submit(commands);
    for (uint32_t turn = 0; turn <= headless.context->ring()->framesInFlight(); turn++) {
        headless.submit(headless.context->ring()->begin());
    }
    headless.context->ring()->waitIdle();

    BOOST_CHECK(headless.silent());
}

/**
 * A textured mesh released after an item drawing it is queued, and before the frame is begun,
 * is drawn with its albedo by that frame. The item carries the albedo's slot, read when it was
 * queued, so the slot has to outlive the release as the mesh does.
 *
 * The triangle covers the target and the albedo is one flat colour at the ends of each channel's
 * range, so every texel of the picture is that colour on any conformant implementation.
 **/
BOOST_AUTO_TEST_CASE(a_textured_mesh_released_after_its_items_are_queued_draws_its_albedo) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    const boost::shared_ptr<v3d::image::Image> albedo = boost::make_shared<v3d::image::Image>(glm::uvec2(4, 4), 32);
    for (std::size_t texel = 0; texel < std::size_t{16}; texel++) {
        unsigned char* at = albedo->data() + (texel * 4);
        at[0] = 0xFF;
        at[1] = 0x00;
        at[2] = 0xFF;
        at[3] = 0xFF;
    }
    const MeshHandle handle = meshes->add("triangle", triangle(""), {albedo});
    const MeshRegistry::Entry* entry = meshes->resolve(handle);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_REQUIRE_EQUAL(entry->parts.size(), 1U);
    BOOST_REQUIRE(entry->parts[0].texture != headless.context->textures()->white());

    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat});

    // the vertex stage covers the target from the index alone, so the mesh's three indices
    // draw a triangle over every pixel whatever its positions are
    Builder builder(headless.device);
    builder.name("mesh-albedo")
        .shader(VK_SHADER_STAGE_VERTEX_BIT, coverShader, sizeof(coverShader))
        .shader(VK_SHADER_STAGE_FRAGMENT_BIT, albedoShader, sizeof(albedoShader))
        .cull(VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE)
        .blend(false)
        .set(headless.context->frameUniforms()->layout())
        .set(headless.context->textures()->layout())
        .push({.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .size = sizeof(uint32_t)})
        .colourFormat(colourFormat);
    const PipelineHandle pipeline = headless.context->resources()->add(builder.build(headless.context->pipelineCache()));

    // one frame submitted first, so the ring has begun a frame before the release
    headless.submitAndWait(headless.context->ring()->begin());

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("colour");
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    DrawItem item;
    item.pipeline = pipeline;
    item.material = entry->parts[0].material;
    const uint32_t slot = headless.context->textures()->slot(entry->parts[0].texture);
    std::memcpy(item.push.data(), &slot, sizeof(slot));
    item.pushSize = sizeof(slot);
    entry->mesh->describe(&item);
    pass->submit(item);

    // the albedo has no other user, so this releases its texture and slot as well
    BOOST_CHECK(meshes->release(handle));

    VkCommandBuffer commands = headless.context->ring()->begin();
    Recorder::Target described;
    described.image = target->image();
    described.view = target->view();
    described.extent = target->extent();
    described.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    Recorder::record(commands, frame, described, *headless.context->resources(), headless.context->frameUniforms().get());

    Capture capture(headless.device, headless.context->ring(), headless.logger);
    Capture::Source source;
    source.image = target->image();
    source.extent = target->extent();
    source.format = target->format();
    source.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    capture.record(commands, source);
    headless.submit(commands);

    for (uint32_t turn = 0; turn <= headless.context->ring()->framesInFlight(); turn++) {
        headless.submit(headless.context->ring()->begin());
    }
    headless.context->ring()->waitIdle();

    BOOST_CHECK(headless.silent());

    BOOST_REQUIRE(capture.write("data_out/mesh_released_after_queueing.png"));
    v3d::image::reader::Png png;
    const boost::shared_ptr<v3d::image::Image> picture = png.read("data_out/mesh_released_after_queueing.png").value_or(nullptr);
    BOOST_REQUIRE(picture);
    const unsigned char* pixels = picture->data();
    for (uint32_t texel = 0; texel < width * height; texel++) {
        const unsigned char* at = pixels + (static_cast<std::size_t>(texel) * 4);
        if (at[0] != 0xFF || at[1] != 0x00 || at[2] != 0xFF || at[3] != 0xFF) {
            BOOST_ERROR("texel " << texel << " is not the albedo of the released mesh");
            return;
        }
    }
}

/**
 * A requested path resolves to nothing until its decoding has finished and a poll has uploaded
 * it, and then resolves like a loaded one.
 **/
BOOST_AUTO_TEST_CASE(a_requested_mesh_resolves_once_polled) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle handle = meshes->request("models/embedded_texture.glb");

    BOOST_CHECK(handle.valid());
    BOOST_CHECK(meshes->resolve(handle) == nullptr);
    BOOST_CHECK(meshes->pending(handle));
    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    BOOST_CHECK_EQUAL(meshes->pending(), 1U);
    BOOST_CHECK(meshes->request("models/embedded_texture.glb") == handle);

    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 1U);

    const MeshRegistry::Entry* entry = meshes->resolve(handle);
    BOOST_REQUIRE(entry != nullptr);
    BOOST_CHECK(entry->mesh->indexCount() > 0);
    BOOST_CHECK(entry->parts.at(0).texture != headless.context->textures()->white());
    BOOST_CHECK(!meshes->pending(handle));
    BOOST_CHECK_EQUAL(meshes->count(), 1U);
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);
    BOOST_CHECK(meshes->load("models/embedded_texture.glb").value().handle == handle);
    BOOST_CHECK(headless.silent());
}

/**
 * Loading a path that is requested and not yet uploaded uploads it at once under the same
 * handle, and what the worker decodes for it later is dropped.
 **/
BOOST_AUTO_TEST_CASE(loading_a_requested_path_completes_it_at_once) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle requested = meshes->request("models/three_primitives.glb");
    const MeshHandle loaded = meshes->load("models/three_primitives.glb").value().handle;

    BOOST_CHECK(loaded == requested);
    BOOST_CHECK(meshes->resolve(loaded) != nullptr);
    BOOST_CHECK(!meshes->pending(loaded));
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);

    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 0U);
    BOOST_CHECK_EQUAL(meshes->count(), 1U);
    BOOST_CHECK(headless.silent());
}

/**
 * A request released before its decoding finishes uploads nothing, and the path can be
 * requested again under a new handle.
 **/
BOOST_AUTO_TEST_CASE(a_released_request_uploads_nothing) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle handle = meshes->request("models/three_primitives.glb");
    BOOST_CHECK(meshes->release(handle));
    BOOST_CHECK(!meshes->pending(handle));
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);

    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 0U);
    BOOST_CHECK(meshes->resolve(handle) == nullptr);
    BOOST_CHECK_EQUAL(meshes->count(), 0U);

    const MeshHandle again = meshes->request("models/three_primitives.glb");
    BOOST_CHECK(again != handle);
    BOOST_CHECK(meshes->pending(again));
    BOOST_CHECK(headless.silent());
}

/**
 * A request for a file that is not a model is reported, and its handle stops being pending and
 * resolves to nothing.
 **/
BOOST_AUTO_TEST_CASE(a_failed_request_resolves_to_nothing) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle handle = meshes->request("absent.glb");
    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 0U);

    BOOST_CHECK(meshes->resolve(handle) == nullptr);
    BOOST_CHECK(!meshes->pending(handle));
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);
    BOOST_CHECK_EQUAL(meshes->count(), 0U);

    // the path is free again, so asking for it starts a new request
    const MeshHandle again = meshes->request("absent.glb");
    BOOST_CHECK(again != handle);
    BOOST_CHECK(meshes->pending(again));
    BOOST_CHECK(headless.silent());
}

/**
 * A request whose model decodes and then fails upload()'s checks is reported, and its handle
 * stops being pending and resolves to nothing, as a request that does not decode does.
 *
 * Passes before the change: poll() already abandoned such a model, and no fixture reached the
 * branch.
 **/
BOOST_AUTO_TEST_CASE(a_request_that_decodes_and_does_not_upload_resolves_to_nothing) {
    const v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);
    v3d::asset::media::registerLoaders(*assets, headless.logger);
    assets->registerLoader(boost::make_shared<Partless>(headless.logger), { ".glb" });
    const boost::shared_ptr<Worker> shared(&worker, [](Worker*) {});
    const boost::shared_ptr<MeshRegistry> meshes = boost::make_shared<MeshRegistry>(headless.logger, headless.context, assets, shared);
    const std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> heard = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(16);
    headless.logger->get()->sinks().push_back(heard);

    const MeshHandle handle = meshes->request("models/two_surfaces.glb");
    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 0U);
    headless.logger->get()->sinks().pop_back();

    BOOST_CHECK(meshes->resolve(handle) == nullptr);
    BOOST_CHECK(!meshes->pending(handle));
    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    const std::vector<std::string> lines = heard->last_formatted();
    BOOST_CHECK(std::any_of(lines.begin(), lines.end(), [](const std::string& line) {
        return line.find("has no parts to draw") != std::string::npos;
    }));
    BOOST_CHECK(headless.silent());
}

/**
 * Adding a model in code under a name that is requested and not yet uploaded fills the request,
 * and what the worker decodes for it later is dropped.
 **/
BOOST_AUTO_TEST_CASE(adding_a_requested_name_completes_it_at_once) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle requested = meshes->request("crate");
    const MeshHandle added = meshes->add("crate", triangle("pixel.png"));

    BOOST_CHECK(added == requested);
    BOOST_CHECK(meshes->resolve(added) != nullptr);
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);
    BOOST_CHECK_EQUAL(meshes->count(), 1U);

    BOOST_REQUIRE(drain(&worker));
    BOOST_CHECK_EQUAL(meshes->poll(), 0U);
    BOOST_CHECK(meshes->resolve(added) != nullptr);
    BOOST_CHECK(headless.silent());
}

/**
 * A poll stops once its budget is spent, and leaves the rest for the next poll. A budget of
 * nothing still uploads one model, so a poll always makes progress.
 **/
BOOST_AUTO_TEST_CASE(a_poll_stops_at_its_budget) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    const boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    const MeshHandle first = meshes->request("models/three_primitives.glb");
    const MeshHandle second = meshes->request("models/two_surfaces.glb");
    BOOST_REQUIRE(drain(&worker));

    BOOST_CHECK_EQUAL(meshes->poll(0), 1U);
    BOOST_CHECK(meshes->resolve(first) != nullptr);
    BOOST_CHECK(meshes->pending(second));
    BOOST_CHECK_EQUAL(meshes->poll(0), 1U);
    BOOST_CHECK(meshes->resolve(second) != nullptr);
    BOOST_CHECK_EQUAL(meshes->poll(0), 0U);
    BOOST_CHECK(headless.silent());
}

/**
 * A registry made without a worker refuses a request rather than loading it at once.
 **/
BOOST_AUTO_TEST_CASE(a_registry_without_a_worker_refuses_a_request) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<MeshRegistry> meshes = registry(&headless);

    BOOST_CHECK_THROW(meshes->request("models/three_primitives.glb"), std::logic_error);
    BOOST_CHECK_EQUAL(meshes->count(), 0U);
    BOOST_CHECK_EQUAL(meshes->pending(), 0U);
}

/**
 * A registry destroyed while its requests are decoding leaves the worker's completions nothing
 * to touch.
 **/
BOOST_AUTO_TEST_CASE(a_registry_destroyed_before_its_requests_finish) {
    v3d::test::Headless headless(colourFormat, width, height);
    Worker worker;
    boost::shared_ptr<MeshRegistry> meshes = requesting(&headless, &worker);

    meshes->request("models/three_primitives.glb");
    meshes->request("models/two_surfaces.glb");
    meshes.reset();

    BOOST_CHECK(drain(&worker));
    BOOST_CHECK(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
