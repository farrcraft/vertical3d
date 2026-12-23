/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <api/interchange/Image.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Looks.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/system/error_code.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

namespace {

using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Shader;
using v3d::material::Texture;
using v3d::material::Type;

/** The definition of glTF's own surface. **/
constexpr std::string_view GLTF_PBR = "ND_gltf_pbr_surfaceshader";
/** The space of a colour's factor, and that of a colour's texture. **/
constexpr std::string_view LINEAR = "lin_rec709_scene";
constexpr std::string_view SRGB = "srgb_rec709_scene";
constexpr std::string_view DATA = "data";

Constant constant(float value) {
    return { .type = Type::Float, .value = value, .colourSpace = {} };
}

Constant constant(const glm::vec3& value) {
    return { .type = Type::Color3, .value = value, .colourSpace = std::string(LINEAR) };
}

Texture::Wrap wrapOf(cgltf_wrap_mode mode) {
    if (mode == cgltf_wrap_mode_clamp_to_edge) {
        return Texture::Wrap::Clamp;
    }
    return mode == cgltf_wrap_mode_mirrored_repeat ? Texture::Wrap::Mirror : Texture::Wrap::Repeat;
}

/**
 * Whether light passes a material's surface into nothing, since glTF gives a volume its thickness.
 **/
bool thin(const cgltf_material& source) {
    return source.has_volume == 0 || !(source.volume.thickness_factor > 0.0F);
}

/**
 * The bytes of a data URI in base 64, or none when it holds none.
 **/
std::optional<std::string> decoded(std::string_view uri) {
    constexpr std::string_view MARK = ";base64,";
    const std::size_t mark = uri.find(MARK);
    if (mark == std::string_view::npos) {
        return std::nullopt;
    }
    std::string text(uri.substr(mark + MARK.size()));
    std::size_t digits = text.size();
    while (digits > 0 && text[digits - 1] == '=') {
        digits--;
    }
    const std::size_t size = digits * 3 / 4;
    const cgltf_options options{};
    void* bytes = nullptr;
    if (size == 0 || cgltf_load_buffer_base64(&options, size, text.c_str(), &bytes) != cgltf_result_success) {
        return std::nullopt;
    }
    // cgltf allocates with malloc when its options name no allocator
    const std::unique_ptr<void, decltype(&std::free)> owned(bytes, &std::free);
    return std::string(static_cast<const char*>(bytes), size);
}

};  // namespace

Materials::Materials(const cgltf_data& data, boost::filesystem::path directory) : data_(data), directory_(std::move(directory)) {
}

std::vector<Material>& Materials::materials() {
    return materials_;
}

std::vector<Image>& Materials::images() {
    return images_;
}

const std::vector<std::string>& Materials::notes() const {
    return notes_;
}

void Materials::read(const boost::filesystem::path& libraries) {
    std::vector<Material> previews;
    for (cgltf_size index = 0; index < data_.materials_count; index++) {
        if (plain(data_.materials[index])) {
            continue;
        }
        places_.emplace(&data_.materials[index], previews.size());
        previews.push_back(preview(data_.materials[index]));
        if (previews.back().name.empty()) {
            previews.back().name = "material " + std::to_string(index + 1);
        }
    }
    v3d::material::materialx::Read translated = v3d::material::materialx::onOpenPbr(previews, libraries);
    notes_.insert(notes_.end(), translated.notes.begin(), translated.notes.end());
    materials_ = std::move(translated.materials);
    for (const auto& [source, place] : places_) {
        addThin(*source, &materials_[place]);
    }
}

std::optional<std::size_t> Materials::placeOf(const cgltf_material& source) const {
    const auto found = places_.find(&source);
    return found == places_.end() ? std::nullopt : std::optional<std::size_t>(found->second);
}

bool Materials::plain(const cgltf_material& source) {
    if (source.extras.data == nullptr) {
        return false;
    }
    boost::system::error_code error;
    const boost::json::value extras = boost::json::parse(source.extras.data, error);
    if (error || !extras.is_object()) {
        return false;
    }
    const boost::json::value* const marked = extras.as_object().if_contains(PLAIN);
    return marked != nullptr && marked->is_bool() && marked->as_bool();
}

bool Materials::tinted(const cgltf_material& source) const {
    const cgltf_pbr_metallic_roughness& base = source.pbr_metallic_roughness;
    if (base.base_color_texture.texture != nullptr || glm::make_vec3(base.base_color_factor) != glm::vec3(1.0F)) {
        return false;
    }
    bool worn = false;
    for (cgltf_size mesh = 0; mesh < data_.meshes_count; mesh++) {
        for (cgltf_size index = 0; index < data_.meshes[mesh].primitives_count; index++) {
            const cgltf_primitive& primitive = data_.meshes[mesh].primitives[index];
            if (primitive.material != &source) {
                continue;
            }
            if (cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0) == nullptr) {
                return false;
            }
            worn = true;
        }
    }
    return worn;
}

Material Materials::preview(const cgltf_material& source) {
    Material material = Material::make(source.name != nullptr ? source.name : "");
    material.surface = Shader { .definition = std::string(GLTF_PBR), .version = {}, .inputs = {} };
    Shader* surface = &*material.surface;
    addBase(source, surface);
    addSpecular(source, surface);
    addLayers(source, surface);
    addTransmission(source, surface);
    noteDropped(source);
    return material;
}

void Materials::addBase(const cgltf_material& source, Shader* surface) {
    const cgltf_pbr_metallic_roughness& base = source.pbr_metallic_roughness;
    surface->inputs["base_color"] = tinted(source) ? Input(v3d::material::Attribute { .name = "COLOR_0" }) :
        colour(base.base_color_texture, glm::make_vec3(base.base_color_factor));
    surface->inputs["metallic"] = number(base.metallic_roughness_texture, Texture::Channel::Blue, base.metallic_factor);
    surface->inputs["roughness"] = number(base.metallic_roughness_texture, Texture::Channel::Green, base.roughness_factor);
    if (source.alpha_mode != cgltf_alpha_mode_opaque) {
        surface->inputs["alpha"] = number(base.base_color_texture, Texture::Channel::Alpha, base.base_color_factor[3]);
        const int mode = source.alpha_mode == cgltf_alpha_mode_mask ? 1 : 2;
        surface->inputs["alpha_mode"] = Constant { .type = Type::Integer, .value = mode, .colourSpace = {} };
        surface->inputs["alpha_cutoff"] = constant(source.alpha_cutoff);
    }
    if (const std::optional<Input> map = normal(source.normal_texture)) {
        surface->inputs["normal"] = *map;
    }
    if (source.occlusion_texture.texture != nullptr) {
        surface->inputs["occlusion"] = number(source.occlusion_texture, Texture::Channel::Red, 1.0F);
    }
    surface->inputs["emissive"] = colour(source.emissive_texture, glm::make_vec3(source.emissive_factor));
    if (source.has_emissive_strength != 0) {
        surface->inputs["emissive_strength"] = constant(source.emissive_strength.emissive_strength);
    }
}

void Materials::addSpecular(const cgltf_material& source, Shader* surface) {
    if (source.has_ior != 0) {
        surface->inputs["ior"] = constant(source.ior.ior);
    }
    if (source.has_specular != 0) {
        surface->inputs["specular"] = number(source.specular.specular_texture, Texture::Channel::Alpha, source.specular.specular_factor);
        surface->inputs["specular_color"] = colour(source.specular.specular_color_texture, glm::make_vec3(source.specular.specular_color_factor));
    }
    if (source.has_anisotropy != 0) {
        surface->inputs["anisotropy_strength"] = number(source.anisotropy.anisotropy_texture, Texture::Channel::Blue,
            source.anisotropy.anisotropy_strength);
        surface->inputs["anisotropy_rotation"] = constant(source.anisotropy.anisotropy_rotation);
        if (source.anisotropy.anisotropy_texture.texture != nullptr) {
            notes_.push_back("material " + std::string(source.name != nullptr ? source.name : "") +
                "'s anisotropy texture turns its highlight, which is left out, and its strength is read");
        }
    }
    if (source.has_dispersion != 0) {
        surface->inputs["dispersion"] = constant(source.dispersion.dispersion);
    }
}

void Materials::addLayers(const cgltf_material& source, Shader* surface) {
    if (source.has_clearcoat != 0) {
        const cgltf_clearcoat& coat = source.clearcoat;
        surface->inputs["clearcoat"] = number(coat.clearcoat_texture, Texture::Channel::Red, coat.clearcoat_factor);
        surface->inputs["clearcoat_roughness"] = number(coat.clearcoat_roughness_texture, Texture::Channel::Green, coat.clearcoat_roughness_factor);
        // a coat with no map of its own keeps the surface's shape, not the base's map
        if (const std::optional<Input> map = normal(coat.clearcoat_normal_texture)) {
            surface->inputs["clearcoat_normal"] = *map;
        }
    }
    if (source.has_sheen != 0) {
        surface->inputs["sheen_color"] = colour(source.sheen.sheen_color_texture, glm::make_vec3(source.sheen.sheen_color_factor));
        surface->inputs["sheen_roughness"] = number(source.sheen.sheen_roughness_texture, Texture::Channel::Alpha, source.sheen.sheen_roughness_factor);
    }
    if (source.has_iridescence != 0) {
        const cgltf_iridescence& film = source.iridescence;
        surface->inputs["iridescence"] = number(film.iridescence_texture, Texture::Channel::Red, film.iridescence_factor);
        surface->inputs["iridescence_ior"] = constant(film.iridescence_ior);
        // the texture runs from the least thickness to the greatest, and is the greatest with none
        surface->inputs["iridescence_thickness"] = film.iridescence_thickness_texture.texture == nullptr ?
            Input(constant(film.iridescence_thickness_max)) :
            number(film.iridescence_thickness_texture, Texture::Channel::Green, film.iridescence_thickness_max - film.iridescence_thickness_min,
                film.iridescence_thickness_min);
    }
}

void Materials::addTransmission(const cgltf_material& source, Shader* surface) {
    if (source.has_transmission != 0) {
        surface->inputs["transmission"] = number(source.transmission.transmission_texture, Texture::Channel::Red, source.transmission.transmission_factor);
    }
    // cgltf gives the greatest float for a distance the file leaves out, which attenuates nothing
    if (!thin(source) && std::isfinite(source.volume.attenuation_distance) && source.volume.attenuation_distance < std::numeric_limits<float>::max()) {
        surface->inputs["attenuation_distance"] = constant(source.volume.attenuation_distance);
        surface->inputs["attenuation_color"] = constant(glm::make_vec3(source.volume.attenuation_color));
    }
}

void Materials::addThin(const cgltf_material& source, Material* material) {
    if (!material->surface) {
        return;
    }
    std::map<std::string, Input>& inputs = material->surface->inputs;
    const cgltf_diffuse_transmission& diffuse = source.diffuse_transmission;
    const bool diffuses = source.has_diffuse_transmission != 0 && diffuse.diffuse_transmission_factor > 0.0F;
    const bool transmits = source.has_transmission != 0 && source.transmission.transmission_factor > 0.0F;
    if (!thin(source)) {
        if (diffuses) {
            notes_.push_back("material " + material->name + " transmits diffusely through a volume, which is left out");
        }
        return;
    }
    if (!diffuses && !transmits) {
        return;
    }
    inputs["geometry_thin_walled"] = Constant { .type = Type::Boolean, .value = true, .colourSpace = {} };
    if (diffuses) {
        // OpenPBR's subsurface of a thin wall is part reflected and part transmitted, and with an
        // anisotropy of one it is all transmitted
        inputs["subsurface_weight"] = number(diffuse.diffuse_transmission_texture, Texture::Channel::Alpha, diffuse.diffuse_transmission_factor);
        inputs["subsurface_color"] = colour(diffuse.diffuse_transmission_color_texture, glm::make_vec3(diffuse.diffuse_transmission_color_factor));
        inputs["subsurface_scatter_anisotropy"] = constant(1.0F);
    }
}

void Materials::noteDropped(const cgltf_material& source) {
    const std::string name = "material " + std::string(source.name != nullptr ? source.name : "");
    if (source.has_pbr_specular_glossiness != 0) {
        notes_.push_back(name + " has KHR_materials_pbrSpecularGlossiness, which is left out");
    }
    if (source.unlit != 0) {
        notes_.push_back(name + " has KHR_materials_unlit, which is left out, so it is lit");
    }
    for (cgltf_size index = 0; index < source.extensions_count; index++) {
        if (source.extensions[index].name != nullptr) {
            notes_.push_back(name + " has " + source.extensions[index].name + ", which is left out");
        }
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - a texture's scale, then its bias
Input Materials::number(const cgltf_texture_view& view, Texture::Channel channel, float factor, float bias) {
    std::optional<Texture> read = factor != 0.0F ? texture(view, DATA) : std::nullopt;
    if (!read) {
        return constant(factor + bias);
    }
    // the alpha of a colour's texture is data whatever space its colour is in, and the space is
    // the image's
    read->channel = channel;
    read->scale.x = factor;
    read->bias.x = bias;
    return *read;
}

Input Materials::colour(const cgltf_texture_view& view, const glm::vec3& factor) {
    std::optional<Texture> read = factor != glm::vec3(0.0F) ? texture(view, SRGB) : std::nullopt;
    if (!read) {
        return constant(factor);
    }
    read->scale = glm::vec4(factor, 1.0F);
    return *read;
}

std::optional<Input> Materials::normal(const cgltf_texture_view& view) {
    std::optional<Texture> read = texture(view, DATA);
    if (!read) {
        return std::nullopt;
    }
    read->normalScale = view.scale;
    return *read;
}

std::optional<Texture> Materials::texture(const cgltf_texture_view& view, std::string_view colourSpace) {
    if (view.texture == nullptr) {
        return std::nullopt;
    }
    const cgltf_image* image = view.texture->image;
    if (image == nullptr) {
        image = view.texture->has_webp != 0 ? view.texture->webp_image : view.texture->basisu_image;
    }
    const std::optional<std::string> found = image != nullptr ? file(*image) : std::nullopt;
    if (!found) {
        return std::nullopt;
    }
    Texture out;
    out.file = *found;
    out.colourSpace = std::string(colourSpace);
    if (const cgltf_sampler* sampler = view.texture->sampler) {
        out.wrapU = wrapOf(sampler->wrap_s);
        out.wrapV = wrapOf(sampler->wrap_t);
        out.filter = sampler->mag_filter == cgltf_filter_type_nearest ? Texture::Filter::Closest : Texture::Filter::Linear;
    }
    cgltf_int set = view.texcoord;
    if (view.has_transform != 0) {
        const cgltf_texture_transform& placed = view.transform;
        if (placed.has_texcoord != 0) {
            set = placed.texcoord;
        }
        out.rotation = placed.rotation;
        out.uvScale = glm::vec2(placed.scale[0], placed.scale[1]);
        // glTF places UVs whose v runs down from the top left. With v turned to run up, the same
        // turn and scale land the image where these offsets do
        out.offset = glm::vec2(placed.offset[0] + (placed.scale[1] * std::sin(placed.rotation)),
            1.0F - placed.offset[1] - (placed.scale[1] * std::cos(placed.rotation)));
    }
    if (set > 0) {
        out.uvs = "TEXCOORD_" + std::to_string(set);
    }
    return out;
}

std::optional<std::string> Materials::file(const cgltf_image& image) {
    const auto found = files_.find(&image);
    if (found != files_.end()) {
        return found->second;
    }
    std::optional<std::string> read = resolve(image);
    if (!read) {
        const std::string index = std::to_string(&image - data_.images + 1);
        notes_.push_back("image " + (image.name != nullptr ? std::string(image.name) : index) + " cannot be read, and is left out of its materials");
    }
    files_.emplace(&image, read);
    return read;
}

std::optional<std::string> Materials::resolve(const cgltf_image& image) {
    const std::string name = image.name != nullptr ? image.name : "";
    if (image.buffer_view != nullptr) {
        const std::uint8_t* bytes = cgltf_buffer_view_data(image.buffer_view);
        if (bytes == nullptr) {
            return std::nullopt;
        }
        return addImage(&images_, name, std::string(reinterpret_cast<const char*>(bytes), image.buffer_view->size));
    }
    if (image.uri == nullptr) {
        return std::nullopt;
    }
    std::string uri = image.uri;
    if (uri.starts_with("data:")) {
        std::optional<std::string> bytes = decoded(uri);
        return bytes ? std::optional<std::string>(addImage(&images_, name, std::move(*bytes))) : std::nullopt;
    }
    if (uri.find("://") != std::string::npos) {
        return std::nullopt;
    }
    uri.resize(cgltf_decode_uri(uri.data()));
    return boost::filesystem::absolute(directory_ / uri).lexically_normal().generic_string();
}

};  // namespace v3d::interchange::gltf::internal
