/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include "Image.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string_view>

#include <boost/shared_ptr.hpp>

namespace v3d::image {

/**
 * An image read, which is never null, or why it could not be.
 **/
using Decoded = std::expected<boost::shared_ptr<Image>, v3d::type::Failure>;

/**
 * One image format, decoded.
 *
 * A format's reader implements the buffer overload of read(). The path overload reads the
 * whole file into memory and passes it to the buffer overload. An image is not always a file:
 * one embedded in a .glb arrives as a span of the model's buffer, with no name to open.
 *
 * Reading a file whole costs little, because the decoded image a reader allocates is larger
 * than the encoded file.
 **/
class Reader {
 public:
        /**
         * The depth a reader gives a file whose channels are wider than 8 bits. Byte gives 8
         * bits a channel, as a game's textures have. Stored gives the depth the file holds. A
         * file of 8 bits or fewer reads as 8 bits either way.
         **/
        enum class Depth : std::uint8_t {
            Byte,
            Stored
        };

        virtual ~Reader() = default;

        /**
         * Read an encoded image out of a file.
         *
         * @return the image, or why it was not read: the file cannot be opened, holds nothing,
         *         or does not decode. The reason names the file
         **/
        [[nodiscard]] Decoded read(std::string_view filename);

        /**
         * Read an encoded image out of memory.
         *
         * The buffer has only to outlive the call - what comes back owns its own pixels.
         *
         * @param data the encoded bytes, which are not modified
         * @param size how many of them there are
         * @return the image, or why the bytes do not decode as this format
         **/
        [[nodiscard]] virtual Decoded read(const unsigned char* data, std::size_t size) = 0;
};

};  // namespace v3d::image
