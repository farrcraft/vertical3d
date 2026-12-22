/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/image/Image.h>
#include <api/image/production/Picture.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/textures/Destination.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Written.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::material::textures::internal {

/**
 * Writes the textures of one surface as a preset's images.
 **/
class Writer final {
 public:
    Writer(const Material& material, const Preset& preset, const v3d::colour::Config& colours);

    [[nodiscard]] std::expected<Written, v3d::type::Failure> write(const Destination& destination);

 private:
    /** A texture's files by the tile's number, with zero for one that has no tiles. **/
    using Tiles = std::map<int, boost::filesystem::path>;

    /** The textures that feed one image's channels, by the input. **/
    using Fed = std::map<std::string, Tiles>;

    /** The pictures one tile of an image is made from, by the input each feeds. **/
    using Pictures = std::map<std::string, v3d::image::production::Picture>;

    /** One file, encoded and not yet written. **/
    struct Encoded {
        boost::filesystem::path file {};
        std::string bytes {};
    };

    /** The texture that feeds an input, or null for none. **/
    const Texture* textureOf(const std::string& input) const;

    /** The files a texture reads, which a name with `<UDIM>` in it lists its folder for. **/
    [[nodiscard]] static std::expected<Tiles, v3d::type::Failure> tilesOf(const Texture& texture);

    /** The textures an image is made from. An input an earlier image holds is not among them. **/
    [[nodiscard]] std::expected<Fed, v3d::type::Failure> fedInto(const Preset::Image& image) const;

    /** Encode one image, once for each tile. One that no texture feeds is not encoded. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> encode(const Preset::Image& image, const Destination& destination);

    /**
     * An image as a file of it is written. A colour is in the space the configuration's file rules
     * name for the file, which it is read back in, and otherwise in the preset's.
     **/
    Preset::Image ruledFor(const Preset::Image& image, const boost::filesystem::path& file) const;

    /**
     * The space a file states: its colour's, or data when it holds none. It is empty for a space
     * the file rules name that has no Color Interop Forum ID, which a file has no other way to
     * state.
     **/
    std::string statedFor(const Preset::Image& image, const boost::filesystem::path& file) const;

    /** Read the pictures of one tile. A texture with no such tile has none. **/
    [[nodiscard]] static std::expected<Pictures, v3d::type::Failure> picturesOf(const Fed& fed, int tile);

    /** Make one tile of an image. **/
    [[nodiscard]] std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> compose(const Preset::Image& image, const Pictures& pictures) const;

    /** An image to put channels in, as wide and deep as the pictures need. **/
    [[nodiscard]] std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> blank(const Preset::Image& image, const Pictures& pictures) const;

    /**
     * One channel's values in the preset's terms, three floats a pixel for a colour or a normal
     * and one for a number.
     * @param picture what feeds it, or null for the input's constant
     **/
    [[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> valuesOf(const Preset::Channel& channel,
        const v3d::image::production::Picture* picture, std::size_t pixels) const;

    /** Scale a normal map by the texture's normal scale, and turn its green to the preset's. **/
    void turn(const Texture& texture, std::vector<float>* normals) const;

    /** The values of an input with no picture: its constant, or its default. **/
    [[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> constantOf(const Preset::Channel& channel, std::size_t pixels) const;

    /** The values a texture reads, before a normal is turned or a colour converted. **/
    static std::vector<float> readBy(const Texture& texture, const v3d::image::production::Picture& picture, std::size_t width);

    /** Convert colours from one space to another, unless either is data. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> convert(const std::string& from, const std::string& to, std::vector<float>* values) const;

    /** Note each input the set does not hold. **/
    void noteLeft();

    const Material* material_;
    // null for a material with no surface, which write() refuses
    const std::map<std::string, Input>* inputs_;
    const Preset* preset_;
    const v3d::colour::Config* colours_;
    std::vector<Encoded> encoded_;
    std::set<std::string> held_;
    Written written_;
};

};  // namespace v3d::material::textures::internal
