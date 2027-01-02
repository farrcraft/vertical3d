/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

/** Rendering a scene through moya's integrator. Host code, which launches its kernel. **/
namespace v3d::moya::integrate {

/** The most samples one pass adds to each pixel. **/
inline constexpr std::uint32_t kSamplesPerPass = 16;

/**
 * The passes a render of the scene takes when no pixel stops early: the samples the options name,
 * rounded up to a power of two, in passes of kSamplesPerPass. A render whose noise threshold stops
 * every pixel takes fewer.
 **/
std::uint32_t passesOf(const scene::Scene & scene);

/**
 * The integrator's settings from a scene's options: its depth limits and how it finds the
 * lights. A depth below zero is taken as zero.
 **/
kernel::integrate::Settings settingsOf(const scene::Scene & scene);

/** Where a render keeps its checkpoints, and when it stops before its last pass. **/
struct Checkpoints {
    /** The checkpoint written, as UTF-8, or empty to write none. **/
    std::string path;

    /**
     * The least time between two writes, in seconds. At zero the checkpoint is written after every
     * pass. The pass that ends a render is written whatever the time.
     **/
    double interval { 0.0 };

    /** Whether the render continues from the checkpoint at the path, in place of starting. **/
    bool resume { false };

    /**
     * Asked with the passes the film holds, before each pass and before each tile of a pass, from
     * any thread but never from two at once. A render it answers true for before a pass stops
     * there. One it answers true for during a pass lets the tiles already running end, and drops
     * the pass, so the film holds the passes before it. Either writes its checkpoint and returns
     * what the film holds. A counted render's tallies and a render's trails keep what the dropped
     * pass's tiles added. Empty asks nothing.
     **/
    std::function<bool(std::uint32_t)> stop;
};

/** A render's picture, or why the render stopped. **/
using Rendered = std::expected<film::Snapshot, v3d::type::Failure>;

/**
 * The scene's fingerprint, which a checkpoint holds: a 64-bit FNV-1a hash of the scene's
 * description with its floats exact, the film's channels and kSamplesPerPass. A change to any
 * float, in any bit, changes the fingerprint.
 **/
std::uint64_t fingerprint(const scene::Scene & scene, const std::vector<film::Channel> & channels);

/**
 * A scene rendered through the integrator on the CPU, through the hierarchy. Each pixel takes the
 * samples the options name, rounded up to a power of two, in passes of at most kSamplesPerPass.
 * While the options' noiseThreshold is above zero, the film stops the pixels whose noise falls
 * below it, checked before each pass once the pixels hold minSamples, and a render whose pixels
 * have all stopped ends.
 * The pixel filter and its width, the frame that seeds the sampler, and the camera are the
 * options'. The picture is the same on any thread count and whatever the passes hold.
 *
 * A render whose options turn guiding on trains a guiding field on the CPU, and a pass ends at
 * each of the field's updates. Its checkpoint holds the field.
 *
 * A render that resumes reads the checkpoint, and continues at the pass after the last it holds.
 * Its picture is the same, byte for byte, as that of a render that never stopped.
 *
 * A render given a profile fills it. A counted render gives the same picture as one that is not.
 * A render given trails fills them, and gives the same picture as one that is not.
 *
 * @return the picture, or why the render stopped. The CPU device's library may not be usable, or
 *         a checkpoint may not be written. The checkpoint to resume from may not be readable, or
 *         not be one of this scene's
 **/
[[nodiscard]] Rendered render(device::Device & device, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger,
    const v3d::colour::Config & config, const Checkpoints & checkpoints = {}, Profile * profile = nullptr, Trails * trails = nullptr);

/**
 * A scene rendered as render() renders it, from the prototypes gathered from it, which the caller
 * may have changed since. It fails as render() fails.
 **/
[[nodiscard]] Rendered render(device::Device & device, const scene::Scene & scene, const geometry::Prototypes & prototypes,
    const boost::shared_ptr<log::Logger> & logger, const v3d::colour::Config & config, const Checkpoints & checkpoints = {}, Profile * profile = nullptr,
    Trails * trails = nullptr);

};  // namespace v3d::moya::integrate
