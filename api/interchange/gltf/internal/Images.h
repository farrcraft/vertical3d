/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Image.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/material/Composition.h>
#include <api/material/Texture.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * The images, samplers and textures of a glTF document being written.
 *
 * An image whose file is a PNG or a JPEG with each value where glTF reads it is held as it is. Any
 * other is composed through the writer's tools.
 **/
class Images final {
 public:
    /**
     * What one texture of a glTF material holds. colour feeds its red, green and blue, as a colour
     * or, when normal holds, as a normal map. channels feeds a channel each. numbers are what the
     * channels hold that glTF reads and no texture feeds, such as one where it multiplies a factor.
     * material and input are what a note calls it, and what a composed image is named after.
     **/
    struct Wanted {
        std::optional<v3d::material::Texture> colour {};
        bool normal = false;
        std::map<v3d::material::Texture::Channel, v3d::material::Texture> channels {};
        std::map<v3d::material::Texture::Channel, float> numbers {};
        std::string material {};
        std::string input {};
    };

    /**
     * A texture held: where a material names it, and the factors that make up what the image does
     * not. A channel with no factor is one whose texture could not be held beside the others.
     **/
    struct Held {
        boost::json::object info {};
        glm::vec3 colour { 1.0F };
        std::map<v3d::material::Texture::Channel, float> channels {};
    };

    /**
     * @param uvSet the number of the UV set a texture names, among those of the meshes that wear it
     **/
    using UvSet = std::function<std::size_t(const std::string& name)>;

    Images(const Scene& scene, const MaterialTools& tools);
    ~Images();
    Images(const Images&) = delete;
    Images& operator=(const Images&) = delete;

    /**
     * Add a texture.
     *
     * @return where it is, or nothing when no image can hold it, with a note
     **/
    std::optional<Held> add(const Wanted& asked, const UvSet& uvSet);

    /** The images added, each by a name of its own. **/
    const std::vector<Image>& images() const noexcept;

    boost::json::array& textures() noexcept;
    boost::json::array& samplers() noexcept;

    /** Whether a texture is placed by KHR_texture_transform. **/
    bool placed() const noexcept;

    const std::vector<std::string>& notes() const noexcept;

 private:
    /** The bytes of a texture's file, or none when it cannot be read. **/
    std::optional<std::string> bytesOf(const std::string& file) const;

    /** A file on disk that holds a texture's image, for one the scene holds within itself too. **/
    std::string onDisk(const std::string& file);

    /** The image that holds what is wanted as it is, or nothing when no file does. **/
    std::optional<std::size_t> asItIs(const Wanted& wanted);

    /** An image composed of what is wanted, or nothing when it cannot be, with a note. **/
    std::optional<std::size_t> composed(const Wanted& wanted);

    /** Where a material names an image, read through a texture's sampler and placement. **/
    boost::json::object infoOf(std::size_t image, const v3d::material::Texture& texture, const UvSet& uvSet);

    std::size_t samplerOf(const v3d::material::Texture& texture);

    const Scene& scene_;
    const MaterialTools& tools_;
    std::vector<Image> images_;
    std::map<std::string, std::size_t> files_;
    std::vector<std::pair<v3d::material::Composition, std::size_t>> made_;
    boost::json::array textures_;
    boost::json::array samplers_;
    std::vector<std::string> notes_;
    // holds the images within the scene that a composition reads, and is removed with this
    boost::filesystem::path held_;
    bool placed_ = false;
};

};  // namespace v3d::interchange::gltf::internal
