/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Writer.h>
#include <api/colour/Config.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/production/Read.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <glm/vec2.hpp>

namespace v3d::material::textures::test {

/** A directory of a case's own, empty when the case begins and removed when it ends. **/
class Folder final {
 public:
    explicit Folder(const std::string& name) : path_(boost::filesystem::temp_directory_path() / ("v3d_textures_" + name)) {
        boost::filesystem::remove_all(path_);
        boost::filesystem::create_directories(path_);
    }

    ~Folder() {
        boost::system::error_code error;
        boost::filesystem::remove_all(path_, error);
    }

    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    const boost::filesystem::path& path() const {
        return path_;
    }

    /** Write a file that is not an image. **/
    void text(const std::string& name, const std::string& bytes) const {
        if (!v3d::asset::writeFile(path_ / name, bytes)) {
            throw std::runtime_error("a file the case needs was not written");
        }
    }

    /**
     * Write an image, every pixel of which is one value, in the format its extension names.
     * @param pixel one, three or four channels
     **/
    void image(const std::string& name, const std::vector<std::uint8_t>& pixel, const glm::uvec2& size = { 2U, 2U }, const std::string& space = "") const {
        v3d::image::Image made(size, static_cast<v3d::image::Image::Format>(pixel.size()), v3d::image::Image::ChannelType::Integer8);
        const std::span<std::uint8_t> values = made.values<std::uint8_t>();
        for (std::size_t at = 0; at < values.size(); at++) {
            values[at] = pixel[at % pixel.size()];
        }
        const v3d::image::Encoded bytes = v3d::image::production::encode(made, name.substr(name.rfind('.') + 1), space);
        if (!bytes) {
            throw std::runtime_error(bytes.error().reason);
        }
        text(name, *bytes);
    }

    /**
     * A studio's configuration, whose one file rule puts an exr with acescg in its name in ACEScg,
     * which has no Color Interop Forum ID here.
     **/
    v3d::colour::Config studio() const {
        text("rules.ocio", R"(ocio_profile_version: 2
roles:
  default: raw
  scene_linear: ACEScg
  aces_interchange: ACES2065-1
file_rules:
  - !<Rule> {name: acescg, colorspace: ACEScg, pattern: "*_acescg_*", extension: exr}
  - !<Rule> {name: Default, colorspace: raw}
displays:
  sRGB:
    - !<View> {name: Raw, colorspace: raw}
colorspaces:
  - !<ColorSpace>
    name: raw
    isdata: true
  - !<ColorSpace>
    name: ACES2065-1
  - !<ColorSpace>
    name: ACEScg
    to_scene_reference: !<BuiltinTransform> {style: ACEScg_to_ACES2065-1}
  - !<ColorSpace>
    name: lin_rec709_scene
    to_scene_reference: &rec709 !<MatrixTransform> {matrix: [0.4396328, 0.3829887, 0.1773785, 0, 0.0897764, 0.8134394, 0.0967842, 0, 0.0175412, 0.1115466, 0.8709123, 0, 0, 0, 0, 1]}
  - !<ColorSpace>
    name: srgb_rec709_scene
    to_scene_reference: !<GroupTransform>
      children:
        - !<ExponentWithLinearTransform> {gamma: [2.4, 2.4, 2.4, 1], offset: [0.055, 0.055, 0.055, 0]}
        - *rec709
)");
        const std::expected<v3d::colour::Config, v3d::type::Failure> colours = v3d::colour::Config::open((path_ / "rules.ocio").string());
        if (!colours) {
            throw std::runtime_error(colours.error().reason);
        }
        return *colours;
    }

    /** The first pixel of an image of 8 bit channels. **/
    static std::vector<int> pixel(const boost::filesystem::path& file) {
        const auto picture = v3d::image::production::read(file.string());
        if (!picture || picture->image->channelType() != v3d::image::Image::ChannelType::Integer8) {
            throw std::runtime_error("an image the case reads is missing, or is not of 8 bit channels");
        }
        const std::span<const std::uint8_t> values = picture->image->values<std::uint8_t>();
        return { values.begin(), values.begin() + static_cast<std::ptrdiff_t>(picture->image->format()) };
    }

    /** The shader of a material's surface. **/
    static Shader& surface(Material* material) {
        if (!material->surface) {
            throw std::runtime_error("the material has no surface");
        }
        return *material->surface;
    }

    /** The texture on an input. **/
    static Texture texture(const std::map<std::string, Input>& inputs, const std::string& name) {
        const auto found = inputs.find(name);
        if (found == inputs.end() || !std::holds_alternative<Texture>(found->second)) {
            throw std::runtime_error("no texture feeds " + name);
        }
        return std::get<Texture>(found->second);
    }

    /** The name of the file a texture reads. **/
    static std::string file(const std::map<std::string, Input>& inputs, const std::string& name) {
        return boost::filesystem::path(texture(inputs, name).file).filename().string();
    }

    /** Whether some note holds each of some texts. **/
    static bool noted(const std::vector<std::string>& notes, const std::vector<std::string_view>& texts) {
        return std::ranges::any_of(notes, [&texts](const std::string& note) {
            return std::ranges::all_of(texts, [&note](std::string_view text) { return note.contains(text); });
        });
    }

 private:
    boost::filesystem::path path_;
};

};  // namespace v3d::material::textures::test
