/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Textures.h"

#include <api/asset/Writer.h>
#include <api/interchange/Image.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/material/Composition.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/file_status.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::interchange::usd::internal {

namespace {

namespace fs = boost::filesystem;

constexpr std::string_view SRGB = "srgb_rec709_scene";
constexpr std::string_view DATA = "data";

/** How many digits a tile's number has in its file name. **/
constexpr std::size_t DIGITS = 4;

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return text;
}

/** Copy a file, which can then be replaced whether or not the one it was copied from can. **/
bool copyFile(const fs::path& from, const fs::path& to) {
    boost::system::error_code error;
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, error);
    if (error) {
        return false;
    }
    fs::permissions(to, fs::add_perms | fs::owner_write, error);
    return true;
}

/**
 * The number of a tile among a set of them, from the file name of the tile and what the set's has
 * before and after the number. Empty for a file that is not of the set.
 **/
std::string tileOf(const std::string& name, const std::string& before, const std::string& after) {
    if (name.size() != before.size() + DIGITS + after.size() || !name.starts_with(before) || !name.ends_with(after)) {
        return {};
    }
    const std::string number = name.substr(before.size(), DIGITS);
    return std::ranges::all_of(number, [](unsigned char digit) { return std::isdigit(digit) != 0; }) ? number : std::string();
}

};  // namespace

Textures::Textures(const Scene& scene, const MaterialTools& tools, fs::path folder, bool packaged) :
    scene_(scene),
    tools_(tools),
    folder_(std::move(folder)),
    staged_(fs::path(folder_) += fs::unique_path(".%%%%-%%%%")),
    packaged_(packaged) {
}

Textures::~Textures() {
    boost::system::error_code ignored;
    fs::remove_all(staged_, ignored);
}

const std::vector<std::string>& Textures::notes() const noexcept {
    return notes_;
}

bool Textures::common(const std::string& file) {
    static const std::array<std::string, 4> kinds{ ".png", ".jpg", ".jpeg", ".exr" };
    return std::ranges::contains(kinds, lower(fs::path(file).extension().string()));
}

bool Textures::composes(const std::string& file) const {
    return tools_.compose && file.find(TILES) == std::string::npos;
}

std::string Textures::pathOf(const std::string& name) const {
    return "./" + folder_.filename().string() + "/" + name;
}

std::string Textures::nameFor(const std::string& wanted) {
    const fs::path path(wanted);
    std::string name = wanted;
    for (std::size_t suffix = 1; !taken_.insert(lower(name)).second; suffix++) {
        name = path.stem().string() + "_" + std::to_string(suffix) + path.extension().string();
    }
    return name;
}

std::optional<std::string> Textures::written(const std::string& name, std::string_view bytes) {
    boost::system::error_code ignored;
    fs::create_directories(staged_, ignored);
    const std::string chosen = nameFor(name);
    std::ofstream stream((staged_ / chosen).string(), std::ios::binary);
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    return stream ? std::optional<std::string>(chosen) : std::nullopt;
}

std::optional<std::string> Textures::copied(const std::string& file) {
    const auto within = std::ranges::find(scene_.images, file, &Image::name);
    if (within != scene_.images.end()) {
        return written(file, within->bytes);
    }
    boost::system::error_code error;
    fs::create_directories(staged_, error);
    const fs::path from(file);
    const std::string name = from.filename().string();
    const std::size_t tiles = name.find(TILES);
    if (tiles == std::string::npos) {
        const std::string chosen = nameFor(name);
        return copyFile(from, staged_ / chosen) ? std::optional<std::string>(chosen) : std::nullopt;
    }
    const std::string before = name.substr(0, tiles);
    const std::string after = name.substr(tiles + TILES.size());
    std::vector<std::pair<fs::path, std::string>> found;
    for (fs::directory_iterator each(from.parent_path(), error); !error && each != fs::directory_iterator(); each.increment(error)) {
        if (const std::string number = tileOf(each->path().filename().string(), before, after); !number.empty()) {
            found.emplace_back(each->path(), number);
        }
    }
    if (found.empty()) {
        return std::nullopt;
    }
    const std::string chosen = nameFor(name);
    const std::size_t at = chosen.find(TILES);
    const bool all = std::ranges::all_of(found, [&](const auto& tile) {
        return copyFile(tile.first, staged_ / std::string(chosen).replace(at, TILES.size(), tile.second));
    });
    return all ? std::optional<std::string>(chosen) : std::nullopt;
}

std::string Textures::place(const std::string& file, std::string* space) {
    if (packaged_ && !common(file) && composes(file)) {
        const auto known = converted_.find({ file, *space });
        const bool data = *space == DATA;
        std::optional<std::string> made = known == converted_.end() ? std::nullopt : std::optional<std::string>(known->second);
        if (!made) {
            v3d::material::Texture texture;
            texture.file = file;
            texture.colourSpace = *space;
            v3d::material::Texture alpha = texture;
            alpha.channel = v3d::material::Texture::Channel::Alpha;
            made = compose({ .colour = texture, .normal = false, .channels = { { alpha.channel, alpha } }, .colourSpace = std::string(data ? DATA : SRGB) },
                fs::path(file).stem().string());
        }
        if (made) {
            converted_[{ file, *space }] = *made;
            *space = data ? DATA : SRGB;
            return *made;
        }
    }
    return asItIs(file);
}

std::string Textures::asItIs(const std::string& file) {
    const auto found = placed_.find(file);
    if (found != placed_.end()) {
        return found->second;
    }
    std::string made;
    if (const std::optional<std::string> name = copied(file)) {
        made = pathOf(*name);
    } else {
        notes_.push_back("the image " + file + " cannot be read, and is named where it is");
        made = file;
    }
    placed_.emplace(file, made);
    return made;
}

std::string Textures::onDisk(const std::string& file) {
    if (std::ranges::find(scene_.images, file, &Image::name) == scene_.images.end()) {
        return file;
    }
    return (staged_ / fs::path(asItIs(file)).filename()).generic_string();
}

std::optional<std::string> Textures::compose(v3d::material::Composition composition, const std::string& name) {
    if (!tools_.compose) {
        return std::nullopt;
    }
    if (composition.colour) {
        composition.colour->file = onDisk(composition.colour->file);
    }
    for (auto& [channel, input] : composition.channels) {
        if (auto* const texture = std::get_if<v3d::material::Texture>(&input)) {
            texture->file = onDisk(texture->file);
        }
    }
    const auto same = std::ranges::find(composed_, composition, [](const auto& each) { return each.first; });
    if (same != composed_.end()) {
        return same->second;
    }
    const auto bytes = tools_.compose(composition);
    const std::optional<std::string> made = bytes ? written(name + ".png", *bytes) : std::nullopt;
    if (!made) {
        notes_.push_back("no image could be made for " + name + (bytes ? std::string() : ", because " + bytes.error().describe()));
        return std::nullopt;
    }
    composed_.emplace_back(std::move(composition), pathOf(*made));
    return composed_.back().second;
}

std::expected<void, v3d::type::Failure> Textures::finish() {
    boost::system::error_code error;
    if (!fs::exists(staged_, error)) {
        return {};
    }
    fs::create_directories(folder_, error);
    if (error) {
        return v3d::type::fail("could not make " + folder_.string() + ": " + error.message());
    }
    for (fs::directory_iterator each(staged_, error); !error && each != fs::directory_iterator(); each.increment(error)) {
        const fs::path to = folder_ / each->path().filename();
        if (const std::expected<void, v3d::type::Failure> replaced = asset::replaceFile(each->path(), to); !replaced) {
            return v3d::type::fail("could not write " + to.string() + ": " + replaced.error().reason);
        }
    }
    return {};
}

};  // namespace v3d::interchange::usd::internal
