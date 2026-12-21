/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::exports {

/*
 * Whether an export is the file committed from it. Two compilers or maths libraries may round a
 * sine, a cosine or an arc tangent apart in the last bit. The same scene exported on two platforms
 * is then not the same bytes. These compare everything but the numbers exactly, and each number
 * within a small tolerance of the other.
 */

/**
 * Compares the document, each number in it close. Compares the binary data, each float an
 * accessor names close and every other byte exact.
 *
 * @return nothing when the two .glb files match, otherwise where they first differ
 **/
std::optional<std::string> glbDiffers(const boost::filesystem::path& exported, const boost::filesystem::path& committed);

/**
 * @return nothing when the two .usda files are the same text, each number in it close to the
 *         other's; otherwise the line where they first differ
 **/
std::optional<std::string> usdaDiffers(const boost::filesystem::path& exported, const boost::filesystem::path& committed);

};  // namespace v3d::editor::exports
