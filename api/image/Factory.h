/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Reader.h"
#include "Writer.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::image {
/**
 * Readers and writers, each registered under a format key such as "png". It reads images from
 * files and from bytes, and encodes images to bytes.
 **/
class Factory {
 public:
    /**
     * A factory with a reader and a writer for each of tga, bmp, png, jpg and jpeg.
     *
     * @param depth what a file whose channels are wider than 8 bits is read as. Only a png can
     *        have such channels
     **/
    explicit Factory(Reader::Depth depth = Reader::Depth::Byte);
    ~Factory() = default;

    void add(const std::string & name, const boost::shared_ptr<Reader> & reader);
    void add(const std::string & name, const boost::shared_ptr<Writer> & writer);

    /**
     * Read an image file by the reader its extension names.
     *
     * @return the image, or why it was not read: nothing reads its format, or the reader
     *         refused it
     **/
    [[nodiscard]] Decoded read(std::string_view filename);

    /**
     * Decode an image that arrived as bytes rather than as a file.
     *
     * A buffer has no file name to take an extension from, so the caller names the format.
     * An embedded image's mime type or its container tells the caller which format it is.
     *
     * @param data the encoded image
     * @param size how many bytes data holds
     * @param kind the format's key, as the readers were registered under: "png", "jpg",
     *        "jpeg", "bmp", "tga"
     * @return the image, or why it was not read: nothing reads that format, or the bytes do not
     *         decode
     **/
    [[nodiscard]] Decoded read(const unsigned char* data, std::size_t size, std::string_view kind);

    /**
     * Encode an image in a format, for the caller to write.
     *
     * Nothing here writes a file. A caller writes the bytes through asset::writeFile, which
     * replaces a file atomically.
     *
     * @param img the image to encode
     * @param kind the format's key, as kind() gives it for a file name
     * @return the encoded file, or why it was not encoded: no writer has that key, or the image
     *         does not encode
     **/
    [[nodiscard]] Encoded encode(const boost::shared_ptr<Image> & img, std::string_view kind);

    /**
     * The key a file's format is registered under: its extension, lower case and without the
     * dot. A name with no extension gives an empty key, which nothing is under.
     **/
    static std::string kind(std::string_view filename);

    /**
     * @return the keys of the formats a reader is registered under, in order, as kind() gives
     *         them for a file name
     **/
    std::vector<std::string> readable() const;

    /**
     * @return whether a reader is registered under a format key
     **/
    bool reads(std::string_view kind) const;

 private:
    std::map<std::string, boost::shared_ptr<Reader> > readers_;
    std::map<std::string, boost::shared_ptr<Writer> > writers_;
};

};  // namespace v3d::image
