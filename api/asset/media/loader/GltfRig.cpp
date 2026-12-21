/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GltfRig.h"

#include <api/animation/rig/Rig.h>
#include <api/asset/Loader.h>
#include <api/asset/media/internal/Embedded.h>
#include <api/asset/media/internal/GltfData.h>
#include <api/asset/media/internal/RigAnimation.h>
#include <api/asset/media/internal/RigFile.h>
#include <api/asset/media/internal/RigReader.h>
#include <api/asset/media/kind/Rig.h>
#include <api/image/Image.h>
#include <api/interchange/GltfFile.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones. Its implementation half is compiled once, in v3dlib_interchange.
#include <cgltf.h>  // NOLINT(build/include_order)

#include <boost/json.hpp>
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
    const cgltf_data& data = file->data();

    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> extension = internal::extension(data.data_extensions, data.data_extensions_count, "V3D_rig");
    if (!extension) {
        return v3d::type::fail("the gltf asset " + path + " cannot be read as a rig: " + extension.error().reason);
    }
    if (!*extension) {
        return v3d::type::fail("the gltf asset " + path + " holds no rig, since it has no V3D_rig");
    }
    std::expected<internal::RigFile, v3d::type::Failure> rigs = internal::RigReader::read(data, **extension);
    if (rigs) {
        if (const std::expected<void, v3d::type::Failure> clips = internal::RigAnimation::read(data, &*rigs); !clips) {
            rigs = std::unexpected(clips.error());
        }
    }
    if (!rigs) {
        return v3d::type::fail("the gltf asset " + path + " holds a rig that cannot be read: " + rigs.error().reason);
    }

    // decoded while the file is open, since closing it frees the images' bytes
    std::vector<std::string> notes = rigs->notes;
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
    figures.reserve(rigs->rigs.size());
    for (std::size_t index = 0; index < rigs->rigs.size(); index++) {
        figures.push_back({ .rig = boost::make_shared<const v3d::animation::rig::Rig>(std::move(rigs->rigs[index])), .clips = std::move(rigs->clips[index]) });
    }
    return boost::make_shared<kind::Rig>(std::string(name), figures, textures, notes);
}

};  // namespace v3d::asset::media::loader
