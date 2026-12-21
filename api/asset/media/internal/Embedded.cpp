/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Embedded.h"

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <expected>
#include <string>
#include <string_view>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones. Its implementation half is compiled once, in v3dlib_interchange.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::asset::media::internal {

namespace {

// the scheme that starts a data uri
constexpr std::string_view DATA_SCHEME = "data:";

// the marker that ends the header of a base64 data uri
constexpr std::string_view BASE64_MARKER = ";base64";

/**
 * @return the key api/image registers the image's reader under, or nothing
 **/
std::string readerFor(const cgltf_image& image) {
    // the mime type is optional for a data uri image, because the uri states its own type
    std::string mime = image.mime_type != nullptr ? std::string(image.mime_type) : std::string();
    if (mime.empty() && image.uri != nullptr && std::strncmp(image.uri, DATA_SCHEME.data(), DATA_SCHEME.size()) == 0) {
        const char* type = image.uri + DATA_SCHEME.size();
        const char* end = std::strpbrk(type, ";,");
        if (end != nullptr) {
            mime.assign(type, static_cast<std::size_t>(end - type));
        }
    }
    if (mime == "image/png") {
        return "png";
    }
    if (mime == "image/jpeg") {
        return "jpg";
    }
    return std::string();
}

};  // namespace

std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> decodeEmbedded(const cgltf_image& image) {
    const std::string kind = readerFor(image);
    if (kind.empty()) {
        return v3d::type::fail(std::string("it is embedded as ") + (image.mime_type == nullptr ? "nothing in particular" : image.mime_type) +
            ", which is not a format glTF allows embedded");
    }

    v3d::image::Factory factory;

    // a .glb keeps its images in its own buffer, which cgltf_load_buffers() has already
    // loaded
    if (image.buffer_view != nullptr) {
        const unsigned char* bytes = cgltf_buffer_view_data(image.buffer_view);
        if (bytes == nullptr) {
            return v3d::type::fail("it has no bytes behind it");
        }
        const v3d::image::Decoded read = factory.read(bytes, static_cast<std::size_t>(image.buffer_view->size), kind);
        if (!read) {
            return v3d::type::fail("it does not decode: " + read.error().reason);
        }
        return *read;
    }

    // a .gltf may instead inline an image as a data uri. cgltf_load_buffers() loads only
    // buffers, so the image is decoded here
    if (image.uri == nullptr) {
        return v3d::type::fail("it has neither a buffer view nor a uri");
    }
    const char* comma = std::strchr(image.uri, ',');
    if (comma == nullptr || static_cast<std::size_t>(comma - image.uri) < BASE64_MARKER.size() ||
        std::strncmp(comma - BASE64_MARKER.size(), BASE64_MARKER.data(), BASE64_MARKER.size()) != 0) {
        return v3d::type::fail("it is a data uri that is not base64");
    }
    // four base64 characters carry three bytes, less however many the padding stands in for
    const std::size_t encoded = std::strlen(comma + 1);
    if (encoded == 0 || encoded % 4 != 0) {
        return v3d::type::fail("it is a data uri of the wrong length");
    }
    std::size_t decoded = encoded / 4 * 3;
    if (comma[encoded] == '=') {
        decoded--;
    }
    if (comma[encoded - 1] == '=') {
        decoded--;
    }

    const cgltf_options options{};
    void* bytes = nullptr;
    if (cgltf_load_buffer_base64(&options, decoded, comma + 1, &bytes) != cgltf_result_success || bytes == nullptr) {
        return v3d::type::fail("it could not be decoded out of its data uri");
    }
    const v3d::image::Decoded read = factory.read(static_cast<const unsigned char*>(bytes), decoded, kind);
    // allocated by cgltf's default allocator, which is malloc
    free(bytes);
    if (!read) {
        return v3d::type::fail("it does not decode out of its data uri: " + read.error().reason);
    }
    return *read;
}

};  // namespace v3d::asset::media::internal
