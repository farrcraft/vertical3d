/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/texture/Cache.h>

#include <api/type/Failure.h>
#include <moya/libmoya/exr/Header.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/texture/internal/Opened.h>
#include <moya/libmoya/texture/internal/Tile.h>
#include <moya/libmoya/texture/internal/TileKey.h>
#include <moya/libmoya/texture/internal/Tiles.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfTileDescription.h>
#include <OpenEXR/ImfTiledInputFile.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec4.hpp>

namespace v3d::moya::texture {

namespace {

/** The channels a texel is held as. **/
constexpr std::size_t kHeld = 4;

/** The channels of a header a texture reads: R, G, B and A, or Y and A, each where it has them. **/
std::expected<std::vector<std::string>, v3d::type::Failure> channelsOf(const Imf::Header & header, const std::string & path) {
    std::optional<std::vector<std::string>> held = exr::pictureChannelsOf(header);
    if (!held) {
        return v3d::type::fail(path + " holds neither R, G and B nor Y");
    }
    return std::move(*held);
}

};  // namespace

Cache::Cache(std::size_t bytes) : limit_(bytes), tiles_(std::make_unique<internal::Tiles>()) {
}

Cache::~Cache() = default;

std::expected<std::uint32_t, v3d::type::Failure> Cache::open(const std::string & path) {
    auto opened = boost::make_shared<internal::Opened>();
    opened->path = path;
    try {
        opened->file = boost::make_shared<Imf::TiledInputFile>(path.c_str());
    } catch (const std::exception & error) {
        return v3d::type::fail(path + " cannot be read as a tiled file: " + error.what());
    }
    const Imf::Header & header = opened->file->header();
    const Imf::TileDescription & tiles = header.tileDescription();
    if (tiles.mode != Imf::MIPMAP_LEVELS || tiles.roundingMode != Imf::ROUND_DOWN) {
        return v3d::type::fail(path + " is not a texture of every level rounded down");
    }
    std::expected<std::vector<std::string>, v3d::type::Failure> channels = channelsOf(header, path);
    if (!channels) {
        return std::unexpected(channels.error());
    }
    opened->channels = std::move(*channels);
    opened->tileWidth = tiles.xSize;
    opened->tileHeight = tiles.ySize;
    const Imath::Box2i & window = header.dataWindow();
    const kernel::texture::Texture texture { .width = static_cast<std::uint32_t>(window.max.x - window.min.x + 1),
        .height = static_cast<std::uint32_t>(window.max.y - window.min.y + 1),
        .levels = static_cast<std::uint32_t>(opened->file->numLevels()) };
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto closed = std::ranges::find(files_, nullptr);
    const auto number = static_cast<std::size_t>(closed - files_.begin());
    if (closed == files_.end()) {
        files_.push_back(opened);
        textures_.push_back(texture);
    } else {
        *closed = opened;
        textures_[number] = texture;
    }
    return static_cast<std::uint32_t>(number);
}

void Cache::fetch(void * cache, std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row, float * out) noexcept {
    auto * const held = static_cast<Cache *>(cache);
    try {
        held->read(texture, level, column, row, out);
    } catch (const std::exception & error) {
        std::fill(out, out + kHeld, 0.0F);
        try {
            const std::lock_guard<std::mutex> lock(held->mutex_);
            if (held->files_.at(texture)) {
                held->failures_.insert(held->files_.at(texture)->path + ": " + error.what());
            }
        } catch (...) {  // NOLINT(bugprone-empty-catch) - a failure that cannot be recorded leaves the texel zero
        }
    }
}

std::vector<std::string> Cache::failures() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return { failures_.begin(), failures_.end() };
}

void Cache::close(std::uint32_t texture) {
    const std::scoped_lock lock(mutex_);
    files_.at(texture).reset();
    textures_.at(texture) = kernel::texture::Texture {};
    for (auto it = tiles_->held.begin(); it != tiles_->held.end();) {
        if (it->first.texture != texture) {
            ++it;
            continue;
        }
        held_ -= it->second.texels.size() * sizeof(float);
        tiles_->used.erase(it->second.used);
        it = tiles_->held.erase(it);
    }
}

std::size_t Cache::opened() const {
    return static_cast<std::size_t>(std::ranges::count_if(files_, [](const boost::shared_ptr<internal::Opened> & file) { return file != nullptr; }));
}

std::uint32_t Cache::channels(std::uint32_t texture) const {
    return texture < files_.size() && files_[texture] ? static_cast<std::uint32_t>(files_[texture]->channels.size()) : 0U;
}

std::uint64_t Cache::loads() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return loads_;
}

void Cache::read(std::uint32_t texture, std::uint32_t level, std::uint32_t column, std::uint32_t row, float * out) {
    if (!files_.at(texture)) {
        std::fill(out, out + kHeld, 0.0F);
        return;
    }
    const internal::Opened & opened = *files_.at(texture);
    const internal::TileKey key { .texture = texture, .level = level, .column = column / opened.tileWidth, .row = row / opened.tileHeight };
    const std::uint32_t across = column % opened.tileWidth;
    const std::uint32_t down = row % opened.tileHeight;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto found = tiles_->held.find(key);
        if (found != tiles_->held.end()) {
            copyOut(found->second, across, down, out);
            return;
        }
    }
    internal::Tile loaded = load(key);
    const std::lock_guard<std::mutex> lock(mutex_);
    ++loads_;
    auto found = tiles_->held.find(key);
    if (found == tiles_->held.end()) {
        // another thread may have loaded the same tile meanwhile, and its copy is kept
        held_ += loaded.texels.size() * sizeof(float);
        tiles_->used.push_front(key);
        loaded.used = tiles_->used.begin();
        found = tiles_->held.emplace(key, std::move(loaded)).first;
        while (held_ > limit_ && tiles_->used.size() > 1U) {
            const auto dropped = tiles_->held.find(tiles_->used.back());
            held_ -= dropped->second.texels.size() * sizeof(float);
            tiles_->held.erase(dropped);
            tiles_->used.pop_back();
        }
    }
    copyOut(found->second, across, down, out);
}

void Cache::copyOut(internal::Tile & tile, std::uint32_t column, std::uint32_t row, float * out) {
    tiles_->used.splice(tiles_->used.begin(), tiles_->used, tile.used);
    const float * const texel = &tile.texels[((static_cast<std::size_t>(row) * tile.width) + column) * kHeld];
    std::copy(texel, texel + kHeld, out);
}

internal::Tile Cache::load(const internal::TileKey & key) {
    internal::Opened & opened = *files_.at(key.texture);
    const std::lock_guard<std::mutex> lock(opened.reading);
    Imf::TiledInputFile & file = *opened.file;
    const Imath::Box2i box = file.dataWindowForTile(static_cast<int>(key.column), static_cast<int>(key.row), static_cast<int>(key.level));
    const auto width = static_cast<std::uint32_t>(box.max.x - box.min.x + 1);
    const auto height = static_cast<std::uint32_t>(box.max.y - box.min.y + 1);
    const auto channels = static_cast<std::uint32_t>(opened.channels.size());
    std::vector<float> read(static_cast<std::size_t>(width) * height * channels, 0.0F);
    // a slice is addressed by the level's coordinates, so its base lies before the tile's values
    const std::size_t stride = sizeof(float) * channels;
    const std::ptrdiff_t origin = -static_cast<std::ptrdiff_t>(box.min.x) - (static_cast<std::ptrdiff_t>(box.min.y) * width);
    char * const base = reinterpret_cast<char *>(read.data()) + (origin * static_cast<std::ptrdiff_t>(stride));
    Imf::FrameBuffer buffer;
    for (std::size_t i = 0; i < opened.channels.size(); ++i) {
        buffer.insert(opened.channels[i], Imf::Slice(Imf::FLOAT, base + (i * sizeof(float)), stride, stride * width, 1, 1, 0.0));
    }
    file.setFrameBuffer(buffer);
    file.readTile(static_cast<int>(key.column), static_cast<int>(key.row), static_cast<int>(key.level));

    internal::Tile out;
    out.width = width;
    out.texels.resize(static_cast<std::size_t>(width) * height * kHeld);
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(width) * height; ++texel) {
        const glm::vec4 value = kernel::texture::expanded(&read[texel * channels], channels);
        for (std::size_t channel = 0; channel < kHeld; ++channel) {
            out.texels[(texel * kHeld) + channel] = value[static_cast<int>(channel)];
        }
    }
    return out;
}

};  // namespace v3d::moya::texture
