/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/State.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::output {

/**
 * Writes a film's state to a checkpoint: an EXR file of one part, of floats, compressed without
 * loss, that any EXR reader opens. Every float a pixel holds is a channel. The beauty's weighted
 * sums are R, G and B, and a channel's are named as writeExr() names them. The floats after them
 * are moya.half.R, moya.half.G, moya.half.B and moya.half.weight, moya.sampleCount,
 * moya.moment.Y2, moya.moment.Y and moya.moment.weight2, and moya.weight. Each pixel's stop flag
 * is moya.stopped, of unsigned integers. The header's moya/passes holds the count of passes, and
 * moya/fingerprint the fingerprint given, as sixteen hexadecimal digits.
 *
 * A state that holds Cryptomatte coverage, deep lists or a guiding field is written as several
 * parts. The film's floats are the scanline part moya.film. The coverage is the deep part
 * moya.coverage, each of a pixel's entries a sample of unsigned channels: layer, id, and
 * weight.high and weight.low, the halves of its weight's 64 bits. The deep lists are the deep part
 * moya.deep, each entry's depth's bits as depth, then object, material, and the halves of its
 * weight, red, green and blue, then its back's bits as back and volume. The guiding field is the
 * last part, moya.guide, its words the unsigned channel word, 1024 to a row and the last row
 * filled by zeros, and their count the header's moya/guideWords. Every value is kept exactly.
 *
 * The file is written beside the path, with .partial added to its name, and then renamed over
 * the path, so a render stopped while it writes leaves the checkpoint before. When the rename
 * fails, the checkpoint before stays at the path, and the new one stays whole in the .partial
 * file.
 *
 * @param path the file, as UTF-8
 * @throws std::invalid_argument when the state's floats or flags do not fill its resolution
 * @return why the file was not written: two of the state's floats would take one name in the
 *         file, and nothing is written then; or what OpenEXR or the file system could not write
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> writeCheckpoint(const std::string & path, const film::State & state, std::uint64_t fingerprint);

/**
 * Reads a checkpoint writeCheckpoint() wrote, for a film of the channels given, with its
 * Cryptomatte coverage, deep lists and guiding field when it holds them.
 *
 * @param path the file, as UTF-8
 * @return the state, or why it cannot be resumed from. The file may not be a checkpoint, or
 *         its fingerprint not the one given. It may lack a channel the film's floats need, or
 *         OpenEXR may not read it
 **/
[[nodiscard]] std::expected<film::State, v3d::type::Failure> readCheckpoint(const std::string & path, const std::vector<film::Channel> & channels, std::uint64_t fingerprint);

};  // namespace v3d::moya::output
