/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>

// the mixer's handles, declared here and defined in SDL_mixer.h. Only this library's sources
// include SDL_mixer.h, so a consumer of these headers needs nothing from SDL3_mixer
struct MIX_Audio;
struct MIX_Mixer;
struct MIX_Track;

namespace v3d::audio {

/**
 * One loaded sound.
 *
 * A clip is loaded against no mixer, so it can be read through the asset manager without
 * an audio::Player and played through whichever mixer an app later opens. It holds a
 * MIX_Init reference for as long as it holds audio, because the library counts them.
 **/
class AudioClip final {
 public:
    AudioClip() = default;
    ~AudioClip();

    // the clip owns its MIX_Audio and the MIX_Init reference that came with it
    AudioClip(const AudioClip&) = delete;
    AudioClip& operator=(const AudioClip&) = delete;

    /**
     * Read a sound file, letting go of whatever the clip held before.
     *
     * @return why the file was not read, naming it, with the mixer's own message. The clip
     *         then holds nothing
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> load(const std::string_view & filename);
    void destroy();

    /**
     * @return what was loaded, or null for a clip that holds nothing
     **/
    MIX_Audio* audio() const noexcept;

 private:
    MIX_Audio* audio_ = nullptr;
};

};  // namespace v3d::audio
