/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/integrate/internal/Picturing.h>
#include <moya/libmoya/integrate/internal/Sampling.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::colour {
class Config;
};  // namespace v3d::moya::colour

namespace v3d::moya::integrate::internal {

/**
 * What a render session builds, samples and pictures, behind integrate::Session: the structures
 * it traces, the film it samples into, and the pictures it makes, with where the session stands.
 **/
struct State {
    State(device::CpuDevice & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger, const Checkpoints & checkpoints,
        Profile * profile, Trails * trails, std::unique_ptr<structures::Source> source) :
        builder(device, config, logger, std::move(source)), sampling(device, logger, checkpoints, profile, trails), picturing(device, config, logger) {
    }

    structures::Builder builder;
    Sampling sampling;
    Picturing picturing;

    /** The lock the checkpoints' stop is asked in. **/
    std::mutex asking{};

    /** The scene's version the session renders. **/
    std::uint64_t version { 0 };

    bool built { false };
    bool ended { false };

    /** What the last build rebuilt, and the seconds each structure took. **/
    Built lastBuild{};

    /** Whether the checkpoints' stop answered true in this pass. **/
    bool asked { false };

    /** Set by edited(), and taken by the next apply. **/
    std::atomic<bool> edited { false };
};

};  // namespace v3d::moya::integrate::internal
