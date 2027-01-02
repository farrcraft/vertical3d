/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Image.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Shape.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::colour {
class Config;
};  // namespace v3d::colour

namespace v3d::moya::device {
class Device;
};  // namespace v3d::moya::device

namespace v3d::moya::texture {

/**
 * The shape of the texture an image's file is made into, found as Textures finds it, before any
 * texture is made. A UDIM image has no one shape, and gives an empty shape when any of its tiles
 * is found.
 *
 * @return nothing for a file that is not found or cannot be read, or a UDIM image of no tile
 **/
std::optional<Shape> shapeOf(const Request & request, const Options & options);

/**
 * The textures of every image a scene's programs read, found, made and opened in a cache.
 *
 * - **A file is found** as found() says, along the options' search path.
 * - **A UDIM image** holds `<UDIM>` in its path. Each tile from 1001 to 1100 that is found is read,
 *   ten to a row of v, and a tile not found reads as nothing. A UDIM image of no tile is logged.
 * - **A tiled EXR file of every level rounded down is read as it is**, when it is read as data or
 *   its chromaticities are ACEScg's. Any other image is made into one by texture::make(), in the
 *   options' directory, named by a hash of its bytes, its colour space and whether it is data. A
 *   texture made before from the same image is read again, and so is one that another render makes
 *   at the same time. An image saved while its texture is made is read again, and gives the
 *   texture of the image as it was saved. One that changes at every reading cannot be made.
 * - **An image that is not found, or cannot be made or opened, is logged**, and reads as nothing,
 *   so its node gives its default.
 *
 * Images of one file, colour space and kind share their texture.
 *
 * Textures can be kept from one version of a scene to the next, under the same options. An update
 * opens only the textures no image read before, and closes each texture no image reads any more,
 * so its tiles leave the cache. A texture kept is read from its file as it was when it was opened.
 **/
class Textures final {
 public:
    /**
     * @param images every image the programs read, by the number its node names it with
     **/
    Textures(device::Device & device, const std::vector<Request> & images, const Options & options, const v3d::colour::Config & config,
        const boost::shared_ptr<log::Logger> & logger);
    Textures(const Textures &) = delete;
    Textures & operator=(const Textures &) = delete;

    /**
     * Brings the textures up to another set of images, under the options they were made with.
     * No texel may be read meanwhile.
     **/
    void update(device::Device & device, const std::vector<Request> & images);

    const Options & options() const {
        return options_;
    }

    /**
     * The catalog of images, grids and textures, in the device's memory. Valid while this object
     * lives.
     **/
    kernel::texture::Catalog catalog() const;

    /** The cache a lookup reads its tiles through, which loads a tile it does not hold. **/
    Cache & reader() const {
        return *cache_;
    }

    /** Logs each file a texel could not be read from while rendering. **/
    void report() const;

    const Cache & cache() const {
        return *cache_;
    }

    /**
     * A number that names the textures as they are now. No other set of textures and no other
     * update of these has had it, so a device that holds what it read of them can tell they
     * changed.
     **/
    std::uint64_t stamp() const {
        return stamp_;
    }

 private:
    /** The texture of one file, found, made and opened, or kNoTexture. **/
    std::uint32_t textureOf(const std::string & file, const Request & request);

    /**
     * The path of the texture an image is made into, made when it is not there, or why it cannot
     * be made.
     **/
    std::expected<std::string, v3d::type::Failure> madeFrom(const std::string & path, const Request & request);

    Options options_;
    const v3d::colour::Config & config_;
    boost::shared_ptr<log::Logger> logger_;
    boost::shared_ptr<Cache> cache_;

    /** Each texture opened, by its file and how it is read. **/
    std::map<std::pair<std::string, std::string>, std::uint32_t> opened_;

    /** The textures the images of the update in progress read, by their file and how. **/
    std::set<std::pair<std::string, std::string>> read_;

    std::vector<kernel::texture::Image> images_;
    std::vector<std::uint32_t> tiles_;
    boost::shared_ptr<device::Buffer> imageBuffer_;
    boost::shared_ptr<device::Buffer> tileBuffer_;
    boost::shared_ptr<device::Buffer> textureBuffer_;
    std::uint64_t stamp_ { 0 };
};

};  // namespace v3d::moya::texture
