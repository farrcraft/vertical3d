/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include "Image.h"

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::image {

/**
 * An encoded file's bytes, or why the image could not be encoded.
 **/
using Encoded = std::expected<std::string, v3d::type::Failure>;

/**
 * One image format, encoded.
 *
 * A writer encodes to bytes and writes no file. The caller writes them, through
 * asset::writeFile for a file that has to be replaced atomically.
 **/
class Writer {
 public:
    virtual ~Writer() = default;

    /**
     * Encode the image in this format. Each format implements it.
     *
     * @return the encoded file, or why the image cannot be encoded in this format
     **/
    [[nodiscard]] virtual Encoded encode(const boost::shared_ptr<Image> & img) = 0;
};

};  // namespace v3d::image
