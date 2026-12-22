/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/image/production/Header.h>
#include <api/material/textures/internal/Grouping.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Set.h>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures::internal {

/**
 * Reads one set's images into the inputs its preset maps them to.
 **/
class Reader final {
 public:
    /**
     * @param colours the configuration whose file rules are followed
     **/
    Reader(const Grouping::Group& group, const v3d::colour::Config& colours);

    /** The set, with no inputs when no image of it feeds one. **/
    Set read();

 private:
    /**
     * An image of the set, as the files that hold it: one, or one for each tile, by the tile's
     * number, with zero for a file that has none. An image is one file name with its tiles taken
     * out.
     **/
    struct Source {
        boost::filesystem::path file {};
        std::optional<Texture::Green> green {};
        std::map<int, Grouping::Member> tiles {};
        std::map<int, v3d::image::production::Header> headers {};
    };

    /**
     * The files that hold an image, or nothing when none can be read. When files of several names
     * do, those of the name with the most tiles are taken, and the others noted.
     **/
    std::optional<Source> sourceOf(std::size_t image);

    /** Read what each file says of itself, and drop one that cannot be read. **/
    void readHeaders(Source* source);

    /** Feed the inputs of one image's channels. **/
    void feed(const Preset::Image& image, const Source& source);
    void feed(const Preset::Channel& channel, const Source& source);

    /** The space a colour's file is in, and a note when it may be in another. **/
    std::string spaceOf(const Preset::Channel& channel, const Source& source);

    /** Note each tile an image lacks that another has, and a lone tile that may be a size. **/
    void noteTiles();

    /** Note each image whose size is not the first one's. **/
    void noteSizes();

    const Grouping::Group* group_;
    const v3d::colour::Config* colours_;
    Set set_;
    std::vector<Source> sources_;
};

};  // namespace v3d::material::textures::internal
