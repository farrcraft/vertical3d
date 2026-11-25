/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Image.h"

#include <api/asset/File.h>
#include <api/asset/Loader.h>
#include <api/asset/media/kind/Image.h>
#include <api/image/Factory.h>
#include <api/image/Reader.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <optional>
#include <string>
#include <string_view>

#include <boost/make_shared.hpp>

namespace v3d::asset::media::loader {

/**
 **/
Image::Image(const boost::shared_ptr<v3d::log::Logger>& logger) : Loader(typeid(kind::Image), logger) {
}

/**
 **/
Loaded Image::load(std::string_view name) {
    logger()->get()->info("Looking for image asset at: {}", name);
    const std::optional<std::string> encoded = readFile(name);
    if (!encoded) {
        return v3d::type::fail("the image asset " + std::string(name) + " could not be read");
    }
    // the format is the one the extension names, the same as for a file read directly
    v3d::image::Factory factory;
    const v3d::image::Decoded image = factory.read(
        reinterpret_cast<const unsigned char*>(encoded->data()), encoded->size(), v3d::image::Factory::kind(name));
    if (!image) {
        return v3d::type::fail("the image asset " + std::string(name) + " does not decode: " + image.error().reason);
    }
    return boost::make_shared<kind::Image>(std::string(name), *image);
}
};  // namespace v3d::asset::media::loader
