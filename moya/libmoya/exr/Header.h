/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OpenEXR/ImfHeader.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::exr {

/** The names EXR gives a colour's components, in order: red, green, blue and alpha. **/
inline constexpr std::array<const char *, 4> kRgba { "R", "G", "B", "A" };

/** The name EXR gives the one component of a grey image. **/
inline constexpr const char * kGrey = "Y";

/**
 * The name in a file of a component of a channel of several floats: the channel's name, a dot,
 * and the component's name in kRgba.
 **/
std::string componentOf(const std::string & channel, std::uint32_t component);

/**
 * The colour channels of a header that a picture reads: R, G and B when it holds any of them, or
 * else Y, followed by A when it holds A. Nothing when it holds neither R, G and B nor Y.
 **/
std::optional<std::vector<std::string>> pictureChannelsOf(const Imf::Header & header);

/**
 * The ID among v3d::colour::LINEAR_IDS of the linear space a header's chromaticities name. A header
 * with none is linear Rec. 709, and chromaticities of any other space give an empty ID.
 **/
std::string interopOf(const Imf::Header & header);

/**
 * Gives a header the chromaticities of a linear space, by its place in v3d::colour::LINEAR_IDS.
 **/
void addPrimaries(Imf::Header & header, std::size_t space);

};  // namespace v3d::moya::exr
