/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/texture/Textures.h>

#include <api/colour/Chromaticities.h>
#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/exr/Header.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Image.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Maker.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Shape.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfStandardAttributes.h>
#include <OpenEXR/ImfTestFile.h>
#include <OpenEXR/ImfTileDescription.h>
#include <OpenEXR/ImfTiledInputFile.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::texture {

namespace {

/** The token a UDIM image's path holds in place of its tile's number. **/
constexpr const char * kUdim = "<UDIM>";

/** A UDIM grid's columns, its most rows, and the number of its first tile. **/
constexpr std::uint32_t kUdimColumns = 10;
constexpr std::uint32_t kUdimRows = 10;
constexpr std::uint32_t kFirstUdim = 1001;

/** FNV-1a's 64-bit offset basis and prime. **/
constexpr std::uint64_t kFnvOffset = 0xCBF29CE484222325ULL;
constexpr std::uint64_t kFnvPrime = 0x100000001B3ULL;

/** How many times an image that keeps changing is read for one texture before it is given up. **/
constexpr int kReadings = 4;

/** How a request is read, as the key a texture made from it is named by. **/
std::string readingOf(const Request & request) {
    return request.colour ? "colour " + request.colourSpace : std::string("data");
}

/** A hash of a file's bytes and how it is read, or nothing for a file that does not open. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file, then how it is read
std::optional<std::uint64_t> hashOf(const std::string & path, const std::string & reading) {
    std::ifstream stream(boost::filesystem::path(path).c_str(), std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    std::uint64_t hash = kFnvOffset;
    const auto add = [&hash](char letter) {
        hash ^= static_cast<unsigned char>(letter);
        hash *= kFnvPrime;
    };
    for (std::istreambuf_iterator<char> it(stream), end; it != end; ++it) {
        add(*it);
    }
    add('\n');
    for (const char letter : reading) {
        add(letter);
    }
    return hash;
}

/** A hash as sixteen hexadecimal digits. **/
std::string hexOf(std::uint64_t value) {
    constexpr const char * kDigits = "0123456789abcdef";
    constexpr std::size_t kNibbles = 16;
    constexpr std::uint64_t kNibble = 0xFU;
    constexpr std::uint64_t kNibbleBits = 4U;
    std::string out(kNibbles, '0');
    for (std::size_t i = kNibbles; i > 0; --i) {
        out[i - 1U] = kDigits[value & kNibble];
        value >>= kNibbleBits;
    }
    return out;
}

/**
 * Whether a file is a texture read as it is: a tiled EXR file of every level rounded down, read
 * as data or with ACEScg's chromaticities. It throws what OpenEXR throws.
 **/
bool readyAs(const std::string & path, const Request & request) {
    bool tiled = false;
    if (!Imf::isOpenExrFile(path.c_str(), tiled) || !tiled) {
        return false;
    }
    const Imf::TiledInputFile file(path.c_str());
    const Imf::Header & header = file.header();
    const Imf::TileDescription & tiles = header.tileDescription();
    if (tiles.mode != Imf::MIPMAP_LEVELS || tiles.roundingMode != Imf::ROUND_DOWN) {
        return false;
    }
    if (!request.colour) {
        return true;
    }
    return Imf::hasChromaticities(header) && exr::interopOf(header) == v3d::colour::LINEAR_IDS[v3d::colour::AP1];
}

/**
 * Whether a file is a texture read as it is. A file OpenEXR cannot open is not, and is made into
 * one, which reports why it cannot be read.
 **/
bool ready(const std::string & path, const Request & request) {
    try {
        return readyAs(path, request);
    } catch (const std::exception &) {
        return false;
    }
}

/** A number no set of textures has been stamped with before. **/
std::uint64_t nextStamp() {
    static std::atomic<std::uint64_t> last { 0 };  // process-wide: a stamp differs from every other in the run
    return ++last;
}

};  // namespace

std::optional<Shape> shapeOf(const Request & request, const Options & options) {
    const std::size_t token = request.file.find(kUdim);
    if (token == std::string::npos) {
        const std::optional<std::string> path = scene::found(request.file, options.searchPath);
        if (!path) {
            return std::nullopt;
        }
        const std::expected<Shape, v3d::type::Failure> shape = texture::shapeOf(*path, !request.colour);
        return shape ? std::optional<Shape>(*shape) : std::nullopt;
    }
    for (std::uint32_t tile = kFirstUdim; tile < kFirstUdim + (kUdimColumns * kUdimRows); ++tile) {
        std::string file = request.file;
        file.replace(token, std::string(kUdim).size(), std::to_string(tile));
        if (scene::found(file, options.searchPath)) {
            return Shape {};
        }
    }
    return std::nullopt;
}

Textures::Textures(device::Device & device, const std::vector<Request> & images, const Options & options, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger) :
    options_(options), config_(config), logger_(logger), cache_(boost::make_shared<Cache>(options.memory)) {
    update(device, images);
}

void Textures::update(device::Device & device, const std::vector<Request> & images) {
    images_.clear();
    tiles_.clear();
    read_.clear();
    for (const Request & request : images) {
        kernel::texture::Image grid;
        grid.first = static_cast<std::uint32_t>(tiles_.size());
        const std::size_t token = request.file.find(kUdim);
        if (token == std::string::npos) {
            tiles_.push_back(textureOf(request.file, request));
            images_.push_back(grid);
            continue;
        }
        std::vector<std::uint32_t> udims(static_cast<std::size_t>(kUdimColumns) * kUdimRows, kernel::texture::kNoTexture);
        std::uint32_t rows = 0;
        for (std::uint32_t row = 0; row < kUdimRows; ++row) {
            for (std::uint32_t column = 0; column < kUdimColumns; ++column) {
                std::string file = request.file;
                file.replace(token, std::string(kUdim).size(), std::to_string(kFirstUdim + column + (row * kUdimColumns)));
                if (!scene::found(file, options_.searchPath)) {
                    continue;
                }
                udims[(static_cast<std::size_t>(row) * kUdimColumns) + column] = textureOf(file, request);
                rows = row + 1U;
            }
        }
        if (rows == 0U) {
            logger_->get()->warn("no tiles found for UDIM image {}, using the node's default value", request.file);
            rows = 1U;
        }
        grid.columns = kUdimColumns;
        grid.rows = rows;
        tiles_.insert(tiles_.end(), udims.begin(), udims.begin() + (static_cast<std::ptrdiff_t>(rows) * kUdimColumns));
        images_.push_back(grid);
    }
    // a texture no image reads any more is closed
    for (auto it = opened_.begin(); it != opened_.end();) {
        if (read_.contains(it->first)) {
            ++it;
            continue;
        }
        if (it->second != kernel::texture::kNoTexture) {
            cache_->close(it->second);
        }
        it = opened_.erase(it);
    }
    imageBuffer_ = device::uploaded(device, images_);
    tileBuffer_ = device::uploaded(device, tiles_);
    textureBuffer_ = device::uploaded(device, cache_->textures());
    stamp_ = nextStamp();
}

kernel::texture::Catalog Textures::catalog() const {
    return kernel::texture::Catalog { .images = device::view<kernel::texture::Image>(*imageBuffer_),
        .tiles = device::view<std::uint32_t>(*tileBuffer_),
        .textures = device::view<kernel::texture::Texture>(*textureBuffer_) };
}

void Textures::report() const {
    for (const std::string & failure : cache_->failures()) {
        logger_->get()->error("could not read a texel, using zero: {}", failure);
    }
}

std::uint32_t Textures::textureOf(const std::string & file, const Request & request) {
    const std::optional<std::string> path = scene::found(file, options_.searchPath);
    if (!path) {
        logger_->get()->warn("image {} not found, using the node's default value", file);
        return kernel::texture::kNoTexture;
    }
    const std::pair<std::string, std::string> key { *path, readingOf(request) };
    read_.insert(key);
    const auto held = opened_.find(key);
    if (held != opened_.end()) {
        return held->second;
    }
    const std::expected<std::string, v3d::type::Failure> texture = ready(*path, request) ? std::expected<std::string, v3d::type::Failure>(*path) : madeFrom(*path, request);
    const std::expected<std::uint32_t, v3d::type::Failure> opened = texture.and_then([this](const std::string & made) { return cache_->open(made); });
    if (!opened) {
        logger_->get()->warn("could not read image {}, using the node's default value: {}", *path, opened.error().describe());
    }
    const std::uint32_t out = opened.value_or(kernel::texture::kNoTexture);
    opened_.emplace(key, out);
    return out;
}

std::expected<std::string, v3d::type::Failure> Textures::madeFrom(const std::string & path, const Request & request) {
    std::string directory;
    try {
        const boost::filesystem::path named =
            options_.directory.empty() ? boost::filesystem::temp_directory_path() / "moya-textures" : boost::filesystem::path(options_.directory);
        boost::filesystem::create_directories(named);
        directory = named.string();
    } catch (const std::exception & error) {
        return v3d::type::fail("the directory of made textures cannot be made: " + std::string(error.what()));
    }
    Making making;
    making.colourSpace = request.colourSpace;
    making.data = !request.colour;
    const std::string reading = readingOf(request);
    for (int attempt = 0; attempt < kReadings; ++attempt) {
        const std::optional<std::uint64_t> hash = hashOf(path, reading);
        if (!hash) {
            return v3d::type::fail(path + " cannot be opened");
        }
        std::string made = (boost::filesystem::path(directory) / (hexOf(*hash) + ".exr")).string();
        boost::system::error_code ignored;
        if (boost::filesystem::exists(made, ignored)) {
            return made;
        }
        logger_->get()->debug("making the texture {} from {}", made, path);
        // the image can be saved again once it is hashed. Its texture is made only when the file
        // still has the hash after it is read, so a texture's name is always that of its own image
        const auto unchanged = [&path, &reading, &hash]() { return hashOf(path, reading) == hash; };
        const std::expected<void, v3d::type::Failure> written = make(path, made, making, config_, logger_, unchanged);
        // another render may have made the texture meanwhile and hold it open. A file of this name
        // is moved into place whole, and is made from the same image read in the same way
        if (written || boost::filesystem::exists(made, ignored)) {
            logger_->get()->debug("{} the texture {} from {}", written ? "made" : "found", made, path);
            return made;
        }
        // an image that changed is read again, also when it did not read, since it may have been
        // half saved
        if (unchanged()) {
            return std::unexpected(written.error());
        }
    }
    return v3d::type::fail(path + " cannot be made into a texture: it changed each time it was read");
}

};  // namespace v3d::moya::texture
