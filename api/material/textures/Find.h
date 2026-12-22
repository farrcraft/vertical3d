/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/material/textures/Found.h>
#include <api/material/textures/Preset.h>
#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures {

/**
 * Find the texture sets in a folder, or the set that one file belongs to.
 *
 * The folder's images are grouped by what is left of their names once the image's name and the
 * tile are taken out. Folders within it are not read. A set is read by the preset that places the
 * most of its files, and by the first of those when several place as many. An image's tiles become
 * one file name with `<UDIM>` in it.
 *
 * A colour is in the space the configuration's file rules name for its file, or else the one the
 * file states, or else its preset's. A built-in configuration has no rules to follow. A note says
 * where another space replaces the preset's.
 *
 * A normal map points as its preset says, unless a word of its name, such as dx or opengl, says
 * otherwise.
 *
 * @param from the folder, or one image of a set
 * @param presets what to read by, in turn
 * @param colours the configuration whose file rules are followed
 * @return the sets, or the one set of a file, or why there is none: nothing can be read there, or
 *         no preset places an image
 **/
[[nodiscard]] std::expected<Found, v3d::type::Failure> find(const boost::filesystem::path& from, const std::vector<Preset>& presets,
    const v3d::colour::Config& colours);

};  // namespace v3d::material::textures
