/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/Writer.h>
#include <api/asset/media/Loaders.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/render/realtime/resource/DecodedModel.h>
#include <api/type/Failure.h>

#include <expected>
#include <stdexcept>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

using v3d::render::realtime::resource::DecodedModel;
using v3d::render::realtime::resource::decodeAlbedos;
using v3d::render::realtime::resource::decodeModel;

namespace {

/**
 * A directory holding a copy of three_primitives.glb under models/, which names models/albedo.png.
 * The picture is written beside it only when asked for.
 **/
boost::shared_ptr<v3d::asset::Manager> root(const std::string& name, bool withAlbedo) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const boost::filesystem::path directory = boost::filesystem::path("data_out") / name;
    boost::filesystem::remove_all(directory);
    boost::filesystem::create_directories(directory / "models");
    boost::filesystem::copy_file(boost::filesystem::path(V3D_ASSET_FIXTURES) / "models" / "three_primitives.glb",
        directory / "models" / "three_primitives.glb");
    boost::filesystem::copy_file(boost::filesystem::path(V3D_ASSET_FIXTURES) / "models" / "embedded_texture.glb",
        directory / "embedded_texture.glb");
    boost::filesystem::copy_file(boost::filesystem::path(V3D_ASSET_FIXTURES) / "flawed" / "image_without_source.gltf",
        directory / "image_without_source.gltf");
    if (withAlbedo) {
        const boost::shared_ptr<v3d::image::Image> pixel = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 2), 24);
        v3d::image::Factory factory;
        const v3d::image::Encoded encoded = factory.encode(pixel, "png");
        BOOST_REQUIRE(encoded);
        BOOST_REQUIRE(v3d::asset::writeFile(directory / "models" / "albedo.png", *encoded));
    }

    boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(directory.string(), logger);
    v3d::asset::media::registerLoaders(*assets, logger);
    return assets;
}

/**
 * A texture the file names is decoded from beside the file, and keyed by that path.
 **/
BOOST_AUTO_TEST_CASE(a_named_albedo_is_decoded_beside_its_model) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_named", true);

    const DecodedModel decoded = decodeModel(*assets, "models/three_primitives.glb").value();

    BOOST_CHECK_EQUAL(decoded.path, "models/three_primitives.glb");
    BOOST_REQUIRE(decoded.model);
    BOOST_REQUIRE_EQUAL(decoded.albedos.size(), decoded.model->materials().size());
    BOOST_CHECK_EQUAL(decoded.albedos[0].key, "models/albedo.png");
    BOOST_REQUIRE(decoded.albedos[0].pixels);
    BOOST_CHECK_EQUAL(decoded.albedos[0].pixels->width(), 2U);
}

/**
 * A texture the file embeds keeps the pixels the loader decoded, keyed by the file.
 **/
BOOST_AUTO_TEST_CASE(an_embedded_albedo_keeps_its_pixels) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_embedded", false);

    const DecodedModel decoded = decodeModel(*assets, "embedded_texture.glb").value();

    BOOST_REQUIRE(!decoded.albedos.empty());
    BOOST_CHECK_EQUAL(decoded.albedos[0].key, "embedded_texture.glb#albedo0");
    BOOST_CHECK(decoded.albedos[0].pixels);
}

/**
 * A named texture that is not there keeps its key and has no pixels, so the model still decodes.
 **/
BOOST_AUTO_TEST_CASE(a_missing_albedo_has_a_key_and_no_pixels) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_missing", false);

    const DecodedModel decoded = decodeModel(*assets, "models/three_primitives.glb").value();

    BOOST_REQUIRE(!decoded.albedos.empty());
    BOOST_CHECK_EQUAL(decoded.albedos[0].key, "models/albedo.png");
    BOOST_CHECK(!decoded.albedos[0].pixels);
}

/**
 * A named texture that is not there says why, and the model's notes name it as drawn white.
 **/
BOOST_AUTO_TEST_CASE(a_missing_albedo_is_noted_with_its_reason) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_missing_noted", false);

    const std::expected<DecodedModel, v3d::type::Failure> decoded = decodeModel(*assets, "models/three_primitives.glb");

    BOOST_REQUIRE(decoded);
    BOOST_REQUIRE(!decoded->albedos.empty());
    BOOST_CHECK(!decoded->albedos[0].missing.empty());
    BOOST_REQUIRE_EQUAL(decoded->notes.size(), 1U);
    BOOST_CHECK_EQUAL(decoded->notes[0], "The albedo models/albedo.png is drawn white: " + decoded->albedos[0].missing);
}

/**
 * What the model's loader left out of the file reaches the decoded model's notes.
 **/
BOOST_AUTO_TEST_CASE(the_loaders_notes_reach_the_decoded_model) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_loader_notes", false);

    const std::expected<DecodedModel, v3d::type::Failure> decoded = decodeModel(*assets, "image_without_source.gltf");

    BOOST_REQUIRE(decoded);
    BOOST_REQUIRE_EQUAL(decoded->notes.size(), 1U);
    BOOST_CHECK_EQUAL(decoded->notes[0], "the base colour texture of material 0 is left out, because it has neither a buffer view nor a uri");
}

/**
 * An albedo already uploaded is not decoded again.
 **/
BOOST_AUTO_TEST_CASE(an_uploaded_albedo_is_not_decoded) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_uploaded", true);

    const DecodedModel decoded = decodeModel(*assets, "models/three_primitives.glb",
        [](const std::string& key) { return key == "models/albedo.png"; }).value();

    BOOST_REQUIRE(!decoded.albedos.empty());
    BOOST_CHECK_EQUAL(decoded.albedos[0].key, "models/albedo.png");
    BOOST_CHECK(!decoded.albedos[0].pixels);
}

/**
 * Two materials naming one image share one decoded image.
 **/
BOOST_AUTO_TEST_CASE(two_albedos_with_one_key_share_one_image) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_shared", true);
    std::vector<DecodedModel::Albedo> albedos(2);
    albedos[0].key = "models/albedo.png";
    albedos[1].key = "models/albedo.png";

    decodeAlbedos(*assets, &albedos);

    BOOST_REQUIRE(albedos[0].pixels);
    BOOST_CHECK(albedos[0].pixels == albedos[1].pixels);
}

/**
 * A file that is not a model is refused, as MeshRegistry::load refuses it.
 **/
BOOST_AUTO_TEST_CASE(a_file_that_is_not_a_model_is_refused) {
    const boost::shared_ptr<v3d::asset::Manager> assets = root("decoded_refused", true);

    const std::expected<DecodedModel, v3d::type::Failure> decoded = decodeModel(*assets, "models/albedo.png");
    BOOST_REQUIRE(!decoded);
    BOOST_CHECK(decoded.error().reason.starts_with("Unable to load a model from models/albedo.png: "));
}

};  // namespace
