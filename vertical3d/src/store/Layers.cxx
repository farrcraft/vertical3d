/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/asset/Writer.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/look/EachInput.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <iomanip>
#include <ios>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include "Scene.h"

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::store {

namespace {

/**
 * The name of a layer's PNG, without its extension: 32 hexadecimal digits that hash its size, its
 * channel type and its pixels by the 128 bit FNV-1a. The hash is of the pixels and not of the PNG,
 * because one image can be compressed in many ways.
 **/
std::string nameOf(const v3d::image::Image& pixels) {
    // FNV-1a's offset basis, and its prime, which is 2^88 + 0x13b
    constexpr std::uint64_t BASIS_HIGH = 0x6c62272e07bb0142U;
    constexpr std::uint64_t BASIS_LOW = 0x62b821756295c58dU;
    constexpr std::uint64_t PRIME = 0x13bU;
    constexpr std::uint64_t HALF = 0xffffffffU;
    std::uint64_t high = BASIS_HIGH;
    std::uint64_t low = BASIS_LOW;
    const auto add = [&high, &low](std::span<const std::byte> bytes) {
        for (const std::byte byte : bytes) {
            low ^= std::to_integer<std::uint64_t>(byte);
            const std::uint64_t bottom = (low & HALF) * PRIME;
            const std::uint64_t top = ((low >> 32U) * PRIME) + (bottom >> 32U);
            high = (high * PRIME) + (top >> 32U) + (low << 24U);
            low = (top << 32U) | (bottom & HALF);
        }
    };
    std::ostringstream shape;
    shape << pixels.width() << ' ' << pixels.height() << ' ' << static_cast<int>(pixels.format()) << ' ' << pixels.channelBytes() << ' ';
    const std::string said = shape.str();
    add(std::as_bytes(std::span(said)));
    add(std::as_bytes(std::span(pixels.data(), pixels.size())));
    std::ostringstream name;
    name << std::hex << std::setfill('0') << std::setw(16) << high << std::setw(16) << low;
    return name.str();
}

/**
 * Whether a path is a file with a name the editor gives a layer's PNG.
 **/
bool ours(const boost::filesystem::path& file) {
    static constexpr std::size_t SHORTEST = 32;
    const std::string stem = file.stem().string();
    boost::system::error_code error;
    return boost::filesystem::is_regular_file(file, error) && file.extension() == ".png" &&
        stem.size() >= SHORTEST && stem.find_first_not_of("0123456789abcdef") == std::string::npos;
}

/**
 * Whether a path has nothing at it. One that cannot be looked at is not known to have nothing.
 **/
bool absent(const boost::filesystem::path& path) {
    boost::system::error_code error;
    return boost::filesystem::status(path, error).type() == boost::filesystem::file_not_found;
}

/**
 * What a directory and those beneath it hold that passes a test, or why they cannot be listed. A
 * directory that is not there holds nothing.
 **/
template <typename Test>
std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> filesOf(const boost::filesystem::path& directory, const Test& test) {
    std::vector<boost::filesystem::path> files;
    if (absent(directory)) {
        return files;
    }
    boost::system::error_code error;
    boost::filesystem::recursive_directory_iterator each(directory, error);
    while (!error && each != boost::filesystem::recursive_directory_iterator()) {
        if (test(each->path())) {
            files.push_back(each->path());
        }
        each.increment(error);
    }
    if (error) {
        return v3d::type::fail(directory.string() + " cannot be listed: " + error.message());
    }
    return files;
}

/**
 * Add the file name of everything a scene shows or paints with. A layer's PNG is named by its
 * content, so its file name alone says which it is, however a path to it is written.
 **/
void addNames(const scene::Scene& scene, std::set<std::string>* names) {
    const auto add = [names](const std::string& path) { names->insert(boost::filesystem::path(path).filename().string()); };
    for (const boost::shared_ptr<const scene::image::File>& file : scene.images()) {
        add(file->path);
        for (const scene::image::Part& part : file->parts) {
            if (part.layer) {
                add(part.layer->image);
            }
        }
    }
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        v3d::material::Material read = *material;
        scene::look::eachInput(&read, [&add](const std::string& /*definition*/, const std::string& /*name*/, const v3d::material::Input* input) {
            if (const auto* const texture = std::get_if<v3d::material::Texture>(input)) {
                add(texture->file);
            } else if (const auto* const constant = std::get_if<v3d::material::Constant>(input)) {
                if (const auto* const named = std::get_if<std::string>(&constant->value)) {
                    add(*named);
                }
            }
            return true;
        });
    }
}

};  // namespace

/**
 **/
Layers::Layers(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& project) :
    logger_(logger),
    project_(project) {
}

/**
 **/
std::expected<std::string, v3d::type::Failure> Layers::keep(const v3d::image::Image& pixels) const {
    std::string layer = std::string(DIRECTORY) + "/" + nameOf(pixels) + ".png";
    const boost::filesystem::path file = project_ / layer;
    boost::system::error_code error;
    if (boost::filesystem::is_regular_file(file, error)) {
        return layer;
    }
    boost::filesystem::create_directories(file.parent_path(), error);
    if (error) {
        return v3d::type::fail(file.parent_path().string() + " cannot be made: " + error.message());
    }
    const v3d::image::Encoded encoded = v3d::image::production::encode(pixels, "png", "srgb_rec709_scene");
    if (!encoded) {
        return std::unexpected(encoded.error());
    }
    const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(file, *encoded);
    if (!written) {
        return std::unexpected(written.error());
    }
    return layer;
}

/**
 **/
std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> Layers::read(const std::string& layer) const {
    return v3d::image::production::read((project_ / layer).string()).transform([](const v3d::image::production::Picture& picture) { return picture.image; });
}

/**
 **/
std::expected<void, v3d::type::Failure> Layers::copyTo(const std::set<std::string>& layers, const boost::filesystem::path& to) const {
    for (const std::string& layer : layers) {
        boost::system::error_code error;
        if (!boost::filesystem::is_regular_file(project_ / layer, error)) {
            logger_->get()->warn("the layer {} is not copied, because {} does not hold it", layer, project_.string());
            continue;
        }
        const boost::filesystem::path file = to / layer;
        boost::filesystem::create_directories(file.parent_path(), error);
        if (!error) {
            boost::filesystem::copy_file(project_ / layer, file, boost::filesystem::copy_options::overwrite_existing, error);
        }
        if (error) {
            return v3d::type::fail("Cannot copy a layer to " + file.string() + ": " + error.message());
        }
    }
    return {};
}

/**
 **/
std::expected<std::size_t, v3d::type::Failure> Layers::removeUnused(const scene::Scene& scene, const boost::filesystem::path& document,
    const std::set<boost::filesystem::path>& others) const {
    std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> unused = filesOf(project_ / DIRECTORY, ours);
    if (!unused) {
        return std::unexpected(unused.error());
    }
    std::set<std::string> names;
    for (const std::string& layer : scene.layersNamed()) {
        names.insert(boost::filesystem::path(layer).filename().string());
    }
    addNames(scene, &names);
    const auto drop = [&unused, &names]() {
        std::erase_if(*unused, [&names](const boost::filesystem::path& file) { return names.contains(file.filename().string()); });
    };
    drop();
    // the other documents are read only when there is a file to ask them about
    if (unused->empty()) {
        return std::size_t{ 0 };
    }
    if (const std::expected<void, v3d::type::Failure> added = addOthers(document, others, &names); !added) {
        return std::unexpected(added.error());
    }
    drop();
    std::size_t removed = 0;
    for (const boost::filesystem::path& file : *unused) {
        boost::system::error_code error;
        if (boost::filesystem::remove(file, error)) {
            removed++;
        } else {
            logger_->get()->warn("the layer {} is not used, and cannot be removed: {}", file.string(), error.message());
        }
    }
    return removed;
}

/**
 **/
std::expected<void, v3d::type::Failure> Layers::addOthers(const boost::filesystem::path& document, std::set<boost::filesystem::path> documents,
    std::set<std::string>* names) const {
    for (const char* const directory : { "scenes", "autosave" }) {
        const std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> found =
            filesOf(project_ / directory, [](const boost::filesystem::path& file) { return file.extension() == ".v3d"; });
        if (!found) {
            return std::unexpected(found.error());
        }
        documents.insert(found->begin(), found->end());
    }
    for (const boost::filesystem::path& each : documents) {
        boost::system::error_code error;
        if (absent(each) || boost::filesystem::equivalent(each, document, error)) {
            continue;
        }
        scene::Scene other;
        if (std::expected<void, v3d::type::Failure> read = Scene(logger_).read(each.string(), &other); !read) {
            return read;
        }
        addNames(other, names);
    }
    return {};
}

};  // namespace v3d::editor::store
