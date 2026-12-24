/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/Header.h>
#include <api/image/production/internal/Selection.h>
#include <OpenImageIO/imageio.h>

#include <memory>

namespace v3d::image::production::internal {

/** An open file, what it says of its image, and where the image's channels are in it. **/
struct Source {
    std::unique_ptr<OIIO::ImageInput> input;
    Header header;
    Selection selection;
};

};  // namespace v3d::image::production::internal
