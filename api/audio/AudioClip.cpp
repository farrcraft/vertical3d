/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "AudioClip.h"

#include <api/type/Failure.h>

#include <SDL3/SDL_error.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace v3d::audio {

AudioClip::~AudioClip() {
    destroy();
}

void AudioClip::destroy() {
    if (audio_ == nullptr) {
        return;
    }
    MIX_DestroyAudio(audio_);
    audio_ = nullptr;
    // the reference this clip took in load()
    MIX_Quit();
}

std::expected<void, v3d::type::Failure> AudioClip::load(const std::string_view & filename) {
    destroy();
    const std::string str(filename);
    // MIX_Init counts its callers, so a clip loaded with no engine up initialises the
    // library itself and releases it again when it is destroyed
    if (!MIX_Init()) {
        return v3d::type::fail(str + " could not be read, because the mixer did not start: " + SDL_GetError());
    }
    // loaded with no mixer, so the clip outlives any one device, and the asset manager can
    // read it before an app has opened one. Predecoded, because these are short effects
    // played from a game tick, where decoding would stall the frame
    audio_ = MIX_LoadAudio(nullptr, str.c_str(), true);
    if (audio_ == nullptr) {
        // read before MIX_Quit, which may set an error of its own
        std::string reason = str + " could not be read: " + SDL_GetError();
        MIX_Quit();
        return v3d::type::fail(std::move(reason));
    }
    return {};
}

MIX_Audio* AudioClip::audio() const noexcept {
    return audio_;
}

};  // namespace v3d::audio
