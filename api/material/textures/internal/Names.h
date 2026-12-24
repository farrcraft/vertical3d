/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Texture.h>
#include <api/material/textures/Preset.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::material::textures::internal {

/** What stands for a set's name in the names a preset writes. **/
inline constexpr std::string_view SET = "<set>";

/** What stands for an image's name in the names a preset writes. **/
inline constexpr std::string_view IMAGE = "<image>";

/** What stands for a tile's number in a file's name. **/
inline constexpr std::string_view UDIM = "<UDIM>";

/**
 * A text in lower case, in ASCII alone.
 **/
std::string lowered(std::string_view text);

/**
 * A name with something in it replaced, wherever it is.
 **/
std::string replaced(std::string name, std::string_view what, const std::string& with);

/**
 * The name a preset writes an image's file with.
 *
 * @param tile the tile's number, or 0 for an image with no tiles
 **/
std::string fileNameOf(const Preset& preset, const Preset::Image& image, const std::string& set, int tile);

/**
 * Places files among a preset's images by their names.
 *
 * A name is parted into words at each underscore, dash, dot and space. The words nearest its end
 * that make an image's name or a tag, as many as do, name the image. A number from 1001 to 1100 is
 * a tile. A word that names a normal map's convention, such as dx or opengl, is neither. What is
 * left is the set's name.
 **/
class Names final {
 public:
    /**
     * Where a file belongs. set is empty when the name holds nothing but the image and the tile.
     * pattern is the file's name with `<UDIM>` in place of its tile. green is the convention the
     * name gives, for an image that is a normal map.
     **/
    struct Place {
        std::size_t image = 0;
        std::string set {};
        std::optional<int> tile {};
        std::string pattern {};
        std::optional<Texture::Green> green {};
    };

    explicit Names(const Preset& preset);

    /**
     * @param filename a file's name, with its extension and no directory
     * @return where the file belongs, or nothing when its name holds no image of the preset's
     **/
    std::optional<Place> place(const std::string& filename) const;

 private:
    /** A word of a name, in lower case, and where it starts. **/
    struct Word {
        std::string text {};
        std::size_t at = 0;
    };

    /** The image a run of words names, and the convention it gives. **/
    struct Tag {
        std::size_t image = 0;
        std::optional<Texture::Green> green {};
    };

    /** The words from start to before end, which name an image. **/
    struct Run {
        std::size_t start = 0;
        std::size_t end = 0;
        Tag tag {};
    };

    static constexpr std::string_view PARTING = "_-. ";
    static constexpr int FIRST_TILE = 1001;
    static constexpr int LAST_TILE = 1100;

    static std::vector<Word> wordsOf(std::string_view name);
    static std::optional<int> tileOf(const std::string& word);

    /** The words that name an image: those nearest the end, and the most of them. **/
    std::optional<Run> imageIn(const std::vector<Word>& words) const;

    static std::optional<Texture::Green> greenOf(std::string_view word);

    // by each name and tag in lower case, with nothing parting its words
    std::map<std::string, Tag> tags_;
    std::vector<bool> normals_;
};

};  // namespace v3d::material::textures::internal
