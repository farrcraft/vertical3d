/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Image.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>

#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Reads a file's materials as gltf::read() describes them.
 *
 * Each is first a material whose surface is MaterialX's glTF PBR, which has an input for nearly
 * all that glTF gives, and is then translated onto OpenPBR Surface as moya translates one. What
 * glTF PBR has no input for is set on the translated surface: a surface that transmits with no
 * thickness is thin walled, and one that transmits diffusely is OpenPBR's thin-walled subsurface.
 **/
class Materials final {
 public:
    /**
     * @param directory the file's directory, which its images' paths are relative to
     **/
    Materials(const cgltf_data& data, boost::filesystem::path directory);

    /**
     * Read every material of the file, in the file's order, but the plain one the writer adds.
     *
     * @param libraries the directory of MaterialX's standard libraries
     * @param left materials that are not read
     **/
    void read(const boost::filesystem::path& libraries, const std::set<const cgltf_material*>& left);

    /**
     * The file or the scene's image that holds an image, or none, with a note, for one that
     * cannot be read.
     **/
    std::optional<std::string> file(const cgltf_image& image);

    std::vector<v3d::material::Material>& materials();

    /**
     * @return where a material of the file is among materials(), or nothing for one left out
     **/
    std::optional<std::size_t> placeOf(const cgltf_material& source) const;

    /**
     * Whether a material's base colour is the mesh's first colour alone: it is white, and every
     * primitive with the material has COLOR_0, which glTF multiplies it by.
     **/
    bool tinted(const cgltf_material& source) const;
    std::vector<Image>& images();
    const std::vector<std::string>& notes() const;

 private:
    /**
     * A material as glTF PBR.
     **/
    v3d::material::Material preview(const cgltf_material& source);
    void addBase(const cgltf_material& source, v3d::material::Shader* surface);
    void addSpecular(const cgltf_material& source, v3d::material::Shader* surface);
    void addLayers(const cgltf_material& source, v3d::material::Shader* surface);
    void addTransmission(const cgltf_material& source, v3d::material::Shader* surface);
    /**
     * Set on a translated surface what glTF PBR has no input for.
     **/
    void addThin(const cgltf_material& source, v3d::material::Material* material);
    /**
     * Note what a material holds that is read nowhere.
     **/
    void noteDropped(const cgltf_material& source);

    /**
     * A number, or the channel of a texture it scales. A texture scaled by nothing is the number.
     **/
    v3d::material::Input number(const cgltf_texture_view& view, v3d::material::Texture::Channel channel, float factor, float bias = 0.0F);
    /**
     * A linear Rec. 709 colour, or the sRGB texture whose components it scales.
     **/
    v3d::material::Input colour(const cgltf_texture_view& view, const glm::vec3& factor);
    /**
     * A normal map, or none when there is no texture.
     **/
    std::optional<v3d::material::Input> normal(const cgltf_texture_view& view);
    /**
     * A texture with its image, its sampler and its placement, or none when it has no image that
     * is read.
     **/
    std::optional<v3d::material::Texture> texture(const cgltf_texture_view& view, std::string_view colourSpace);
    std::optional<std::string> resolve(const cgltf_image& image);

    /**
     * Whether a material is the one the writer gives the faces that wear none.
     **/
    static bool plain(const cgltf_material& source);

    const cgltf_data& data_;
    boost::filesystem::path directory_;
    std::vector<v3d::material::Material> materials_;
    std::unordered_map<const cgltf_material*, std::size_t> places_;
    std::vector<Image> images_;
    std::vector<std::string> notes_;
    std::unordered_map<const cgltf_image*, std::optional<std::string>> files_;
};

};  // namespace v3d::interchange::gltf::internal
