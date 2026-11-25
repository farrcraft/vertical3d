/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/type/Failure.h>

#include <cstddef>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::image {

/**
 **/
Decoded Reader::read(std::string_view filename) {
    const std::string name(filename);
    std::ifstream file(name.c_str(), std::ifstream::in | std::ifstream::binary);
    if (!file) {
        return v3d::type::fail("the image " + name + " could not be opened");
    }
    file.seekg(0, std::ifstream::end);
    const std::streamoff length = file.tellg();
    file.seekg(0, std::ifstream::beg);
    if (length <= 0) {
        return v3d::type::fail("the image " + name + " holds nothing");
    }

    std::vector<unsigned char> encoded(static_cast<std::size_t>(length));
    file.read(reinterpret_cast<char*>(encoded.data()), length);
    if (!file) {
        return v3d::type::fail("the image " + name + " could not be read to the end");
    }

    Decoded decoded = read(encoded.data(), encoded.size());
    if (!decoded) {
        decoded.error().reason = "the image " + name + " does not decode: " + decoded.error().reason;
    }
    return decoded;
}

};  // namespace v3d::image
