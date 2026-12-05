/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Wav.h"

#include <api/asset/Loader.h>
#include <api/audio/AudioClip.h>
#include <api/audio/kind/Sound.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>
#include <utility>

#include <boost/make_shared.hpp>

namespace v3d::audio::loader {

/**
 **/
Wav::Wav(const boost::shared_ptr<v3d::log::Logger>& logger) : v3d::asset::Loader(typeid(kind::Sound), logger) {
}

/**
 **/
v3d::asset::Loaded Wav::load(std::string_view name) {
    logger()->get()->info("Looking for wav asset at: {}", name);
    const boost::shared_ptr<AudioClip> clip = boost::make_shared<AudioClip>();
    if (std::expected<void, v3d::type::Failure> read = clip->load(name); !read) {
        return std::unexpected(std::move(read.error()));
    }
    return boost::make_shared<kind::Sound>(std::string(name), clip);
}
};  // namespace v3d::audio::loader
