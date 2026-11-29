/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembler.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/denoise/Denoiser.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/output/Channel.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/libmoya/volume/Volumes.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include <glm/vec2.hpp>

#include "Crop.h"
#include "FirstHits.h"
#include "Kept.h"
#include "LightPaths.h"
#include "Records.h"
#include "Tallies.h"
#include "TrailSteps.h"

namespace v3d::moya::integrate::internal {

/**
 * What a Session keeps between calls: the structures it built from the scene, the film and what
 * reads it, how it makes pictures, its thread, and where the version it renders has got to.
 **/
struct State {
    /** The prototypes given, which an assembly is built over once, or an assembler. **/
    std::optional<geometry::Prototypes> given{};
    std::optional<accel::Assembly> assembly{};
    std::optional<accel::Assembler> assembler{};

    std::optional<view::Tracing> tracing{};
    std::optional<geometry::Surfaces> surfaces{};
    std::optional<volume::Volumes> volumes{};
    std::optional<texture::Textures> textures{};
    std::optional<light::Lights> lights{};
    std::optional<film::Filter> filter{};
    std::optional<kernel::sample::ZSobol> sampler{};
    std::vector<output::Channel> outputs{};

    // what reads the film is declared after it, so that it is destroyed first
    std::optional<film::Film> film{};
    std::optional<FirstHits> firstHits{};
    std::optional<LightPaths> lightPaths{};
    std::optional<Kept> kept{};
    std::optional<Records> records{};
    std::optional<Tallies> tallies{};
    std::optional<TrailSteps> trail{};

    /** The lock the checkpoints' stop is asked in. **/
    std::mutex asking{};

    /** How pictures are made, and the transform to their display. **/
    std::optional<Pictures> pictures{};
    std::optional<colour::Transform> display{};

    /** The denoiser of every picture the session makes, and of each picture() it gives. **/
    std::optional<denoise::Denoiser> denoiser{};

    /** The session's thread, and what it shares with the threads that call it. **/
    std::thread thread{};
    std::mutex mutex{};
    std::condition_variable woken{};
    std::exception_ptr failed{};
    std::optional<v3d::type::Failure> refused{};

    std::uint64_t version { 0 };
    std::uint64_t print { 0 };
    double passing { 0.0 };
    std::chrono::steady_clock::time_point last{};

    /** When the last picture was made. **/
    std::chrono::steady_clock::time_point pictured{};

    kernel::camera::Camera camera{};
    glm::uvec2 image { 0U };
    Window window{};
    kernel::integrate::Settings settings{};
    float threshold { 0.0F };
    std::uint32_t least { 0 };
    std::uint32_t written { 0 };
    std::uint32_t first { 0 };

    /** The frame the sampler is seeded from. **/
    std::uint32_t frame { 0 };

    /** The side of the next coarse pass's blocks, or one once none is left. **/
    std::uint32_t block { 1 };

    bool built { false };
    bool madeFilm { false };

    /** What the last build rebuilt, and the seconds each structure took. **/
    Built lastBuild{};
    bool ended { false };

    /** Whether the checkpoints' stop answered true in this pass. **/
    bool asked { false };

    /** Whether no picture shows this version yet. **/
    bool fresh { false };

    /** Whether the film holds samples that no picture shows. **/
    bool unseen { false };

    /** Whether the last picture is the last of its version. **/
    bool settled { false };

    /** Set by edited(), and taken by the next apply. **/
    std::atomic<bool> edited { false };

    /** Set while stop() waits for the session's thread, which drops the pass in progress. **/
    std::atomic<bool> quitting { false };

    /** What the session's thread shares with the threads that call it, under the mutex. **/
    bool running { false };
    bool quit { false };
    bool idle { false };
    bool told { false };
};

};  // namespace v3d::moya::integrate::internal
