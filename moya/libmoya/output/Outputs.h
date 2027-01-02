/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/kernel/integrate/FirstHit.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::output {

/**
 * The scene's outputs, in the order the scene holds them. An EXR output of a render that denoises
 * its beauty starts with the denoised beauty, and each denoised channel it names is followed by
 * its denoised copy.
 **/
std::vector<Output> outputsOf(const scene::Scene & scene);

/**
 * The outputs a render writes: the scene's, with the first one's file replaced by a file given,
 * and its format then the one formatOfFile() gives. A scene with no output writes its beauty in
 * floats to the file given, or to the fallback when none is given, as EXR unless the file's name
 * gives PNG. An EXR output of a render that denoises its beauty starts with the denoised beauty,
 * as in outputsOf(), whichever format the scene named.
 *
 * @param file the file to write the first output to, or empty for the scene's own
 * @param fallback the file a scene with no output writes to when no file is given
 **/
std::vector<Output> outputsWritten(const scene::Scene & scene, const std::string & file, const std::string & fallback);

/** The format a file's name gives: PNG for a name ending in .png in any case, else EXR. **/
Format formatOfFile(const std::string & file);

/**
 * A snapshot whose beauty, and its denoised beauty where it holds one, is composited over a colour
 * in ACEScg by the beauty's alpha, and whose alpha is then one. Every other channel, coverage and
 * deep sample is the snapshot's.
 **/
film::Snapshot composited(const film::Snapshot & snapshot, const glm::vec3 & background);

/**
 * Writes an output from a snapshot. An EXR file holds the beauty and the output's channels, in
 * one part of its precision and compression. A PNG file holds one picture through the
 * configuration's default display and view: the denoised beauty where the snapshot holds one, and
 * the beauty otherwise. A framebuffer writes nothing, which is logged. An output with a background
 * writes the snapshot composited over it.
 *
 * @throws std::invalid_argument when the output names a channel the snapshot lacks
 * @return why the file could not be written, or a PNG encoded
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> write(const Output & output, const film::Snapshot & snapshot, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger);

};  // namespace v3d::moya::output
