/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Loader.h>

/**
 * The loader for WAV files.
 **/
namespace v3d::audio::loader {
/**
 * Reads a WAV file into an AudioClip and gives a kind::Sound. A file that cannot be read gives
 * the reason instead.
 **/
class Wav final : public v3d::asset::Loader {
 public:
    /**
     **/
    explicit Wav(const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     **/
    [[nodiscard]] v3d::asset::Loaded load(std::string_view name) override;
};
};  // namespace v3d::audio::loader
