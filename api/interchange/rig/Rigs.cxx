/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rigs.h"

#include <api/interchange/rig/Extension.h>
#include <api/interchange/rig/internal/RigAnimation.h>
#include <api/interchange/rig/internal/RigFile.h>
#include <api/interchange/rig/internal/RigNodes.h>
#include <api/interchange/rig/internal/RigReader.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

#include <boost/json.hpp>

namespace v3d::interchange::rig {

namespace {

std::expected<std::optional<boost::json::object>, v3d::type::Failure> extensionOf(const cgltf_data& data) {
    return extension(data.data_extensions, data.data_extensions_count, "V3D_rig");
}

};  // namespace

bool listed(const cgltf_data& data) {
    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> found = extensionOf(data);
    return !found || (*found && (*found)->contains("rigs"));
}

std::expected<Rigs, v3d::type::Failure> read(const cgltf_data& data, const std::string& path) {
    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> source = extensionOf(data);
    if (!source) {
        return v3d::type::fail("the gltf asset " + path + " cannot be read as a rig: " + source.error().reason);
    }
    if (!*source) {
        return v3d::type::fail("the gltf asset " + path + " holds no rig, since it has no V3D_rig");
    }
    std::expected<internal::RigFile, v3d::type::Failure> file = internal::RigReader::read(data, **source);
    if (file) {
        if (const std::expected<void, v3d::type::Failure> clips = internal::RigAnimation::read(data, &*file); !clips) {
            file = std::unexpected(clips.error());
        }
    }
    if (!file) {
        return v3d::type::fail("the gltf asset " + path + " holds a rig that cannot be read: " + file.error().reason);
    }
    Rigs rigs;
    rigs.embedded = std::move(file->embedded);
    rigs.notes = std::move(file->notes);
    rigs.figures.reserve(file->rigs.size());
    for (std::size_t index = 0; index < file->rigs.size(); index++) {
        internal::RigNodes& nodes = file->nodes[index];
        Rigs::Figure figure{ .rig = std::move(file->rigs[index]), .clips = std::move(file->clips[index]), .joints = {}, .attachments = {},
            .images = std::move(nodes.images), .channels = std::move(nodes.channels) };
        figure.joints.resize(nodes.joints.size());
        for (const auto& [node, joint] : nodes.joints) {
            figure.joints[joint] = node;
        }
        figure.attachments.resize(nodes.attachments.size());
        for (const auto& [node, attachment] : nodes.attachments) {
            figure.attachments[attachment] = node;
        }
        rigs.figures.push_back(std::move(figure));
    }
    return rigs;
}

};  // namespace v3d::interchange::rig
