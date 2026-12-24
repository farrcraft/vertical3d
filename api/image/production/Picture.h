/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/image/production/Header.h>

#include <boost/shared_ptr.hpp>

namespace v3d::image::production {

/** An image read from a file, which is never null, and what the file says of it. **/
struct Picture {
    Header header;
    boost::shared_ptr<Image> image;
};

};  // namespace v3d::image::production
