/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DecodedModel.h"

#include <api/asset/Manager.h>
#include <api/asset/media/kind/Image.h>
#include <api/asset/media/kind/Model.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::render::realtime::resource {

/**
 **/
std::expected<DecodedModel, v3d::type::Failure> decodeModel(asset::Manager& assets, const std::string& path, const AlbedoUploaded& uploaded) {
    const std::expected<boost::shared_ptr<asset::media::kind::Model>, v3d::type::Failure> read =
        assets.load<asset::media::kind::Model>(path);
    if (!read) {
        return v3d::type::fail("Unable to load a model from " + path + ": " + read.error().reason);
    }
    const boost::shared_ptr<asset::media::kind::Model>& loaded = *read;
    if (!loaded->model()) {
        return v3d::type::fail("Unable to load a model from " + path + ": the file holds no model");
    }

    DecodedModel decoded;
    decoded.path = path;
    decoded.model = loaded->model();
    decoded.notes = loaded->notes();

    // an image packed into the file is the file's own, and one it names is resolved beside it
    const std::vector<model::Model::Material>& materials = decoded.model->materials();
    decoded.albedos.resize(materials.size());
    for (std::size_t index = 0; index < materials.size(); index++) {
        const std::string& named = materials[index].baseColourTexture;
        if (loaded->baseColourImage(index)) {
            decoded.albedos[index] = DecodedModel::Albedo{ .key = path + "#albedo" + std::to_string(index), .pixels = loaded->baseColourImage(index), .missing = {} };
        } else if (!named.empty()) {
            decoded.albedos[index].key = (boost::filesystem::path(path).parent_path() / named).generic_string();
        }
    }
    decodeAlbedos(assets, &decoded.albedos, uploaded);
    for (const DecodedModel::Albedo& albedo : decoded.albedos) {
        if (!albedo.missing.empty()) {
            decoded.notes.push_back("The albedo " + albedo.key + " is drawn white: " + albedo.missing);
        }
    }
    return decoded;
}

/**
 **/
void decodeAlbedos(asset::Manager& assets, std::vector<DecodedModel::Albedo>* albedos, const AlbedoUploaded& uploaded) {
    std::map<std::string, DecodedModel::Albedo> decoded;
    for (DecodedModel::Albedo& albedo : *albedos) {
        if (albedo.key.empty() || albedo.pixels || (uploaded && uploaded(albedo.key))) {
            continue;
        }
        const std::map<std::string, DecodedModel::Albedo>::const_iterator found = decoded.find(albedo.key);
        if (found != decoded.end()) {
            albedo.pixels = found->second.pixels;
            albedo.missing = found->second.missing;
            continue;
        }
        // an albedo that does not load leaves the part untextured
        const std::expected<boost::shared_ptr<asset::media::kind::Image>, v3d::type::Failure> asset =
            assets.load<asset::media::kind::Image>(albedo.key);
        if (asset) {
            albedo.pixels = (*asset)->image();
        } else {
            albedo.missing = asset.error().reason;
        }
        decoded.emplace(albedo.key, albedo);
    }
}

};  // namespace v3d::render::realtime::resource
