/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GltfRig.h"

#include <api/animation/rig/Rig.h>
#include <api/asset/Loader.h>
#include <api/asset/media/internal/Embedded.h>
#include <api/asset/media/kind/Rig.h>
#include <api/image/Image.h>
#include <api/interchange/GltfFile.h>
#include <api/interchange/rig/Rigs.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::asset::media::loader {

/**
 **/
GltfRig::GltfRig(const boost::shared_ptr<v3d::log::Logger>& logger) :
    Loader(typeid(kind::Rig), logger) {
}

/**
 **/
Loaded GltfRig::load(std::string_view name) {
    logger()->get()->info("Looking for gltf rig at: {}", name);

    const std::string path(name);
    const std::expected<v3d::interchange::GltfFile, v3d::type::Failure> file = v3d::interchange::GltfFile::open(path);
    if (!file) {
        return std::unexpected(file.error());
    }
    std::expected<v3d::interchange::rig::Rigs, v3d::type::Failure> rigs = v3d::interchange::rig::read(file->data(), path);
    if (!rigs) {
        return std::unexpected(rigs.error());
    }

    // decoded while the file is open, since closing it frees the images' bytes
    std::vector<std::string> notes;
    for (const v3d::interchange::rig::Rigs::Note& note : rigs->notes) {
        notes.push_back(note.text);
    }
    std::map<std::string, boost::shared_ptr<v3d::image::Image>> textures;
    for (const auto& [texture, image] : rigs->embedded) {
        const std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> decoded = internal::decodeEmbedded(*image);
        if (decoded) {
            textures.emplace(texture, *decoded);
        } else {
            notes.push_back("the texture '" + texture + "' is left out, because " + decoded.error().reason);
        }
    }
    for (const std::string& note : notes) {
        logger()->get()->warn("{}: {}", name, note);
    }

    std::vector<kind::Rig::Figure> figures;
    figures.reserve(rigs->figures.size());
    for (v3d::interchange::rig::Rigs::Figure& figure : rigs->figures) {
        figures.push_back({ .rig = boost::make_shared<const v3d::animation::rig::Rig>(std::move(figure.rig)), .clips = std::move(figure.clips) });
    }
    return boost::make_shared<kind::Rig>(std::string(name), figures, textures, notes);
}

};  // namespace v3d::asset::media::loader
