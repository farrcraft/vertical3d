/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>

#include "Pictures.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::figure {

/**
 * Read the pixels of a part that an attachment shows, from the file as it is now.
 *
 * A part that is a rectangle covers the same share of a file that has been painted at another size.
 *
 * @param part the id of the image::Part
 * @param locate where the files are, as Pictures takes it
 * @return the part's pixels alone, or why there are none: the scene has no such part, or its file
 *         cannot be read
 **/
[[nodiscard]] std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> pixelsOf(const Scene& scene, std::int64_t part,
    const Pictures::Locate& locate);

};  // namespace v3d::editor::scene::figure
