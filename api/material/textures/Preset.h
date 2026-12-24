/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Texture.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

/**
 * Texture sets: the images a painter or a bake writes for one surface, read into a material's
 * inputs and written from them by presets, which say how a set's files are named and packed.
 **/
namespace v3d::material::textures {

/**
 * How a texture set's files are named and packed, the colour space of each channel, and the
 * convention of the set's normal maps. One preset both reads a set and writes one.
 *
 * file and tiled are the names a set is written with, without an extension, for a set with no
 * tiles and for one tile. In them `<set>` stands for the set's name, `<image>` for the image's and
 * `<UDIM>` for the tile's number. type is the format the images are written in, by a key
 * image::production::writes() takes. Neither is needed to read: a set is read in any format, and
 * its files are told apart by their images' names wherever they stand in the file's name.
 **/
struct Preset {
    /**
     * One channel of an image, or the whole of it, and the input of OpenPBR Surface it feeds.
     *
     * part All is the whole image: a colour or a normal of three channels, or a number read from
     * the first. A colour's space is a Color Interop Forum ID or a name of the colour
     * configuration's own. An inverted channel holds one minus the input, as a gloss does of a
     * roughness. A channel OpenPBR has no input for names none, and holds says what it is.
     **/
    struct Channel {
        Texture::Channel part = Texture::Channel::All;
        std::string input {};
        std::string holds {};
        std::string colourSpace {};
        bool inverted = false;

        bool operator==(const Channel&) const = default;
    };

    /**
     * One image of a set. It is written by its name, and read by its name or any of its tags,
     * whatever their case and however their words are parted. constants are inputs that take a
     * value when the set has the image and the material gives them none, such as the luminance an
     * emission's colour needs to be seen.
     **/
    struct Image {
        std::string name {};
        std::vector<std::string> tags {};
        std::vector<Channel> channels {};
        std::map<std::string, float> constants {};

        bool operator==(const Image&) const = default;
    };

    std::string name {};
    std::string description {};
    std::string file {};
    std::string tiled {};
    std::string type = "png";
    Texture::Green green = Texture::Green::Up;
    std::vector<Image> images {};

    bool operator==(const Preset&) const = default;
};

/** The version of the documents presets are written as. **/
inline constexpr int kPresetVersion = 1;

/**
 * Read a preset from its document's text.
 *
 * @param text the JSON document
 * @return the preset, or why it is not one, or the first fault check() finds in it
 **/
[[nodiscard]] std::expected<Preset, v3d::type::Failure> parsePreset(std::string_view text);

/** The document a preset is written as, which parsePreset() reads back as the same preset. **/
boost::json::object documentOf(const Preset& preset);

/**
 * What is wrong with a preset, as a sentence for each fault, or nothing when it is sound.
 *
 * A preset has a name, images, and a type that can be written. A channel feeds an input of OpenPBR
 * Surface that an image can feed, and no other channel of its image feeds the same one. A colour
 * has a space, which is lin_rec709_scene in an hdr. Each image reads back as itself from the name
 * it is written with.
 **/
std::vector<std::string> check(const Preset& preset);

};  // namespace v3d::material::textures
