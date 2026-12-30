/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Image.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/Import.h>

#include <expected>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::document {

/**
 * Write the images a file held within itself into a folder, and make the materials and the figures'
 * pictures that name them name the files written, each by its whole path. An image none of them
 * names is not written.
 *
 * A file's name for an image is not trusted. Each is written in the folder itself, whatever its
 * name says: a character that a file name cannot have, or that parts directories, becomes an
 * underscore.
 *
 * A file already there with the same bytes is used as it is, so a file read twice writes its
 * images once. One with other bytes is left alone, and the image's name gains _1, _2 and so on.
 *
 * @return nothing, or why an image was not written, which leaves what names it as it was
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> keepImages(const std::vector<v3d::interchange::Image>& images,
    const boost::filesystem::path& folder, std::vector<v3d::material::Material>* materials,
    std::vector<scene::exchange::Import::Picture>* pictures);

};  // namespace v3d::editor::document
