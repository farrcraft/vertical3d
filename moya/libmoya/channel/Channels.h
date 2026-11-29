/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/** The channels a render's film is made with, from what the scene's outputs ask for. **/
namespace v3d::moya::channel {

/** The name the beauty goes by among a film's outputs, beside its channels' names. **/
inline constexpr std::string_view kBeauty = "beauty";

/** The name each pixel's count of samples goes by among a film's outputs. **/
inline constexpr std::string_view kSampleCount = "sampleCount";

/**
 * Every channel a scene's outputs name, each once, in the order the outputs name them. A channel
 * no output names is not rendered. A render that denoises anything ends with the albedo and the
 * normal that guide it, kDenoiseAlbedo and kDenoiseNormal, unless the scene names its own.
 *
 * A channel's filter names its combine: `mean`, `sum`, `closest`, `min` or `max`. Its
 * default is its raw value's, as kRaws gives it, and the mean for a channel of no raw value.
 **/
std::vector<Channel> channelsOf(const scene::Scene & scene);

/**
 * The film channels of channelsOf(), the channels a film is made with. A Cryptomatte layer is the
 * channels of its ranks, and a denoised channel is followed by its denoised copy, of three
 * components. A render that denoises its beauty ends with the denoised beauty's channel.
 **/
std::vector<film::Channel> filmChannelsOf(const scene::Scene & scene);

/** What a denoised copy's name adds to the name of the channel it copies, or to the beauty's. **/
inline constexpr std::string_view kDenoised = "_denoised";

/**
 * Where the first float of a raw channel of three components that reads a value sits in a pixel
 * of a snapshot, as film::Snapshot::offset() gives it.
 *
 * @param reading a raw channel's source name, such as `albedo` or `denoisingNormal`
 * @return the offset, or none when the channels hold no such channel
 **/
std::optional<std::uint32_t> guideOf(const film::Snapshot & snapshot, const std::vector<Channel> & channels, const std::string & reading);

/** Whether the scene's options ask for the beauty denoised. **/
bool denoisesBeauty(const scene::Scene & scene);

/** The name of a channel's denoised copy. **/
std::string denoisedOf(const std::string & channel);

};  // namespace v3d::moya::channel
