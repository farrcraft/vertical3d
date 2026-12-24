/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Factory.h"

#include <api/image/reader/Bmp.h>
#include <api/image/reader/Jpeg.h>
#include <api/image/reader/Png.h>
#include <api/image/reader/Tga.h>
#include <api/image/writer/Bmp.h>
#include <api/image/writer/Jpeg.h>
#include <api/image/writer/Png.h>
#include <api/image/writer/Tga.h>
#include <api/type/Failure.h>

#include "Image.h"
#include "Reader.h"
#include "Writer.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>

namespace v3d::image {

/**
 **/
std::string Factory::kind(std::string_view filename) {
    std::string ext = boost::filesystem::path(std::string(filename)).extension().string();
    if (!ext.empty()) {
        ext.erase(0, 1);
    }
    std::transform(ext.begin(), ext.end(), ext.begin(),
        [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return ext;
}

/**
 **/
Factory::Factory(Reader::Depth depth) {
    add("tga", boost::make_shared<reader::Tga>());
    add("bmp", boost::make_shared<reader::Bmp>());
    add("png", boost::make_shared<reader::Png>(depth));
    const boost::shared_ptr<Reader> jpegReader = boost::make_shared<reader::Jpeg>();
    add("jpg", jpegReader);
    add("jpeg", jpegReader);

    add("tga", boost::make_shared<writer::Tga>());
    add("bmp", boost::make_shared<writer::Bmp>());
    add("png", boost::make_shared<writer::Png>());
    const boost::shared_ptr<Writer> jpegWriter = boost::make_shared<writer::Jpeg>();
    add("jpg", jpegWriter);
    add("jpeg", jpegWriter);
}

std::vector<std::string> Factory::readable() const {
    std::vector<std::string> kinds;
    kinds.reserve(readers_.size());
    for (const auto& entry : readers_) {
        kinds.push_back(entry.first);
    }
    return kinds;
}

bool Factory::reads(std::string_view kind) const {
    return readers_.contains(std::string(kind));
}

void Factory::add(const std::string& name, const boost::shared_ptr<Reader>& reader) {
    readers_[name] = reader;
}

void Factory::add(const std::string& name, const boost::shared_ptr<Writer>& writer) {
    writers_[name] = writer;
}

Encoded Factory::encode(const boost::shared_ptr<Image>& img, std::string_view kind) {
    const std::map<std::string, boost::shared_ptr<Writer> >::iterator it = writers_.find(std::string(kind));
    if (it == writers_.end()) {
        return v3d::type::fail("nothing encodes the image format " + std::string(kind));
    }
    return it->second->encode(img);
}

Decoded Factory::read(std::string_view filename) {
    const boost::filesystem::path full_path = boost::filesystem::system_complete(static_cast<std::string>(filename));
    const std::string ext = kind(filename);
    const std::map<std::string, boost::shared_ptr<Reader> >::iterator it = readers_.find(ext);
    if (it == readers_.end()) {
        const std::string format = ext.empty() ? std::string(", which has no extension") : " of the format " + ext;
        return v3d::type::fail("nothing reads the image " + std::string(filename) + format);
    }
    return it->second->read(full_path.string());
}

Decoded Factory::read(const unsigned char* data, std::size_t size, std::string_view kind) {
    const std::map<std::string, boost::shared_ptr<Reader> >::iterator it = readers_.find(std::string(kind));
    if (it == readers_.end()) {
        return v3d::type::fail("nothing reads the image format " + std::string(kind));
    }
    return it->second->read(data, size);
}

};  // namespace v3d::image
