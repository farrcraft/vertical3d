/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/type/Failure.h>

#include <expected>

#include <boost/shared_ptr.hpp>

struct cgltf_image;

namespace v3d::asset::media::internal {

/**
 * Decode an image stored inside a glTF file: in a .glb's own buffer, or as a base64 data uri.
 *
 * glTF allows only png and jpeg for an embedded image. The reader is chosen from the mime type
 * the file gives the image or, when it gives none, from the type a data uri states. The bytes
 * are not inspected to guess a format.
 *
 * @return the pixels, never null, or why not: the format is one glTF does not allow embedded,
 *         or there are no bytes, or they do not decode
 **/
std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> decodeEmbedded(const cgltf_image& image);

};  // namespace v3d::asset::media::internal
