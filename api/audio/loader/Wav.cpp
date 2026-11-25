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

#include <string>
#include <string_view>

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
    if (!clip->load(name)) {
        return v3d::type::fail("the wav asset " + std::string(name) + " could not be read");
    }
    return boost::make_shared<kind::Sound>(std::string(name), clip);
}
};  // namespace v3d::audio::loader
