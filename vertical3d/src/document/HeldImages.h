/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Image.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::document {

/**
 * Write the images a file held within itself into a folder, and make the materials that name them
 * name the files written, each by its whole path. An image no material names is not written.
 *
 * A file already there with the same bytes is used as it is, so a file read twice writes its
 * images once. One with other bytes is left alone, and the image's name gains _1, _2 and so on.
 *
 * @return nothing, or why an image was not written, which leaves the materials as they were
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> keepImages(const std::vector<v3d::interchange::Image>& images,
    const boost::filesystem::path& folder, std::vector<v3d::material::Material>* materials);

};  // namespace v3d::editor::document
