/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Gltf.h"

#include <api/asset/Writer.h>
#include <api/interchange/GltfFile.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/interchange/gltf/internal/Reader.h>
#include <api/interchange/gltf/internal/Uri.h>
#include <api/interchange/gltf/internal/Writer.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::interchange::gltf {

namespace {

/**
 * A number as the four bytes of a little-endian unsigned integer, as a .glb stores each of its
 * lengths.
 **/
void appendWord(std::uint32_t word, std::string* bytes) {
    for (int shift = 0; shift < 32; shift += 8) {
        bytes->push_back(static_cast<char>((word >> shift) & 0xFFU));
    }
}

/**
 * A .glb: a header, the document as one chunk and the buffer as another, each chunk padded to a
 * multiple of four bytes, the document with spaces.
 **/
std::string binary(std::string json, const std::string& buffer) {
    json.append((4 - (json.size() % 4)) % 4, ' ');
    constexpr std::uint32_t MAGIC = 0x46546C67U;   // "glTF"
    constexpr std::uint32_t VERSION = 2;
    constexpr std::uint32_t JSON_CHUNK = 0x4E4F534AU;   // "JSON"
    constexpr std::uint32_t BIN_CHUNK = 0x004E4942U;    // "BIN"
    constexpr std::size_t HEADER = 12;
    constexpr std::size_t CHUNK_HEADER = 8;
    std::size_t total = HEADER + CHUNK_HEADER + json.size();
    if (!buffer.empty()) {
        total += CHUNK_HEADER + buffer.size();
    }
    std::string bytes;
    bytes.reserve(total);
    appendWord(MAGIC, &bytes);
    appendWord(VERSION, &bytes);
    appendWord(static_cast<std::uint32_t>(total), &bytes);
    appendWord(static_cast<std::uint32_t>(json.size()), &bytes);
    appendWord(JSON_CHUNK, &bytes);
    bytes.append(json);
    if (!buffer.empty()) {
        appendWord(static_cast<std::uint32_t>(buffer.size()), &bytes);
        appendWord(BIN_CHUNK, &bytes);
        bytes.append(buffer);
    }
    return bytes;
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return text;
}

/** Write images into a directory, which is made when there is one to write. **/
std::expected<void, v3d::type::Failure> writeImages(const std::vector<Image>& images, const boost::filesystem::path& directory) {
    if (images.empty()) {
        return {};
    }
    boost::system::error_code error;
    boost::filesystem::create_directories(directory, error);
    if (error) {
        return v3d::type::fail(directory.string() + " cannot be made: " + error.message());
    }
    for (const Image& image : images) {
        if (std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(directory / image.name, image.bytes); !written) {
            return written;
        }
    }
    return {};
}

};  // namespace

Read read(const std::string& path, const boost::filesystem::path& materialx) {
    const std::expected<GltfFile, v3d::type::Failure> file = GltfFile::open(path);
    if (!file) {
        return std::unexpected(file.error());
    }
    return internal::Reader(file->data(), boost::filesystem::path(path).parent_path()).read(materialx);
}

std::expected<std::vector<std::string>, v3d::type::Failure> write(const Scene& scene, const std::string& path, const MaterialTools& tools) {
    const boost::filesystem::path file(path);
    const std::string extension = lowered(file.extension().string());
    if (extension != ".glb" && extension != ".gltf") {
        return v3d::type::fail(path + " is neither a .glb nor a .gltf");
    }
    // a folder named after the file, so that two files in one directory keep their images apart
    const std::string folder = file.stem().string() + "_textures";
    internal::Writer writer(scene, tools);
    writer.run(extension == ".glb" ? std::string() : internal::uriOf(folder));
    boost::json::object& document = writer.document();
    if (extension == ".glb") {
        const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(file,
            binary(boost::json::serialize(document), writer.bytes()));
        if (!written) {
            return std::unexpected(written.error());
        }
        return writer.notes();
    }
    if (const std::expected<void, v3d::type::Failure> written = writeImages(writer.images(), file.parent_path() / folder); !written) {
        return std::unexpected(written.error());
    }
    if (!writer.bytes().empty()) {
        boost::filesystem::path buffer = file;
        buffer.replace_extension(".bin");
        document["buffers"].as_array().front().as_object()["uri"] = internal::uriOf(buffer.filename().string());
        const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(buffer, writer.bytes());
        if (!written) {
            return std::unexpected(written.error());
        }
    }
    const std::expected<void, v3d::type::Failure> written = v3d::asset::writeDocument(file, document);
    if (!written) {
        return std::unexpected(written.error());
    }
    return writer.notes();
}

};  // namespace v3d::interchange::gltf
