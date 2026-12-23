/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Look.h"

#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Opacity.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Images.h"

#include <boost/json.hpp>
#include <glm/common.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Node;
using v3d::material::Texture;
using Channel = Texture::Channel;

constexpr std::string_view LINEAR = "lin_rec709_scene";

/** The index glTF gives every surface with none of its own, and every coat. **/
constexpr float COMMON_INDEX = 1.5F;

/** glTF's dispersion is this over an Abbe number. **/
constexpr float DISPERSION = 20.0F;

constexpr float NANOMETRES = 1000.0F;

/** How far a colour may lie outside zero to one before it is said to be held to it. **/
constexpr float ROUNDING = 0.0001F;

boost::json::array arrayOf(const glm::vec3& colour) {
    return { colour.x, colour.y, colour.z };
}

/** The place of a name in the form TEXCOORD_n, as a set read from a glTF file is named. **/
std::size_t numbered(std::string_view name) {
    constexpr std::string_view SET = "TEXCOORD_";
    std::size_t place = 0;
    if (name.starts_with(SET)) {
        name.remove_prefix(SET.size());
        std::from_chars(name.data(), name.data() + name.size(), place);
    }
    return place;
}

};  // namespace

Look::Look(const v3d::material::Material& material, Wearers wearers, const MaterialTools& tools, Images* images) :
    material_(material),
    wearers_(std::move(wearers)),
    tools_(tools),
    images_(images) {
}

const Look::Reads& Look::reads() const noexcept {
    return reads_;
}

const std::set<std::string>& Look::extensions() const noexcept {
    return extensions_;
}

const std::vector<std::string>& Look::notes() const noexcept {
    return notes_;
}

boost::json::object Look::run() {
    if (!material_.name.empty()) {
        made_["name"] = material_.name;
    }
    // the editor and moya draw both sides of every surface
    made_["doubleSided"] = true;
    addCore();
    addNormal();
    addSpecular();
    addAnisotropy();
    addTransmission();
    addDiffuseTransmission();
    addCoat();
    addFuzz();
    addFilm();
    addEmission();
    noteLeft();
    if (!extended_.empty()) {
        made_["extensions"] = std::move(extended_);
    }
    return std::move(made_);
}

const Input* Look::input(const std::string& name) const {
    if (!material_.surface) {
        return nullptr;
    }
    const auto found = material_.surface->inputs.find(name);
    return found == material_.surface->inputs.end() ? nullptr : &found->second;
}

Look::Fed Look::defaultOf(const std::string& name) {
    Fed made;
    const v3d::material::Value fallback = v3d::material::openPbrInput(name)->value;
    if (const float* const number = std::get_if<float>(&fallback)) {
        made.value = glm::vec3(*number);
    } else if (const glm::vec3* const colour = std::get_if<glm::vec3>(&fallback)) {
        made.value = *colour;
    }
    return made;
}

Look::Fed Look::fed(const std::string& name) {
    held_.insert(name);
    const Input* const found = input(name);
    return found == nullptr ? defaultOf(name) : fedBy(*found, name);
}

Look::Fed Look::fedBy(const Input& input, const std::string& name) {
    Fed made = defaultOf(name);
    if (const Texture* const texture = std::get_if<Texture>(&input)) {
        made.texture = *texture;
    } else if (const Constant* const constant = std::get_if<Constant>(&input)) {
        if (const float* const number = std::get_if<float>(&constant->value)) {
            made.value = glm::vec3(*number);
        } else if (std::holds_alternative<glm::vec3>(constant->value)) {
            made.value = colourOf(*constant, name);
        }
    } else {
        const bool attribute = std::holds_alternative<Attribute>(input);
        note(name + " is read from " + (attribute ? "an attribute" : "a pattern") + ", which glTF cannot hold, so it is written as its default");
    }
    return made;
}

float Look::constant(const std::string& name) {
    const Fed found = fed(name);
    if (found.texture) {
        note(name + " is a texture, which glTF has no place for, so it is written as its default");
    }
    return found.value.x;
}

glm::vec3 Look::colourOf(const Constant& constant, const std::string& name) {
    const glm::vec3 value = std::get<glm::vec3>(constant.value);
    glm::vec3 converted = value;
    if (tools_.convert && constant.colourSpace != LINEAR) {
        const auto made = tools_.convert(value, constant.colourSpace);
        if (made) {
            converted = *made;
        } else {
            note(name + " is written as its numbers are, because " + made.error().describe());
        }
    }
    const glm::vec3 within = glm::clamp(converted, 0.0F, 1.0F);
    if (glm::any(glm::greaterThan(glm::abs(within - converted), glm::vec3(ROUNDING)))) {
        note(name + " is outside the colours glTF holds, and is written as the nearest");
    }
    return within;
}

bool Look::shows(const std::string& weight) const {
    const Input* const found = input(weight);
    if (found == nullptr) {
        return std::get<float>(v3d::material::openPbrInput(weight)->value) != 0.0F;
    }
    const Constant* const constant = std::get_if<Constant>(found);
    const float* const number = constant == nullptr ? nullptr : std::get_if<float>(&constant->value);
    return number == nullptr || *number != 0.0F;
}

bool Look::lobeShows(std::string_view lobe) const {
    static const std::map<std::string_view, std::string> weights { { "Transmission", "transmission_weight" }, { "Subsurface", "subsurface_weight" },
        { "Fuzz", "fuzz_weight" }, { "Coat", "coat_weight" }, { "Thin Film", "thin_film_weight" }, { "Emission", "emission_luminance" } };
    const auto found = weights.find(lobe);
    return found == weights.end() || shows(found->second);
}

Images::Wanted Look::wanting(const std::string& name) const {
    Images::Wanted wanted;
    wanted.material = material_.name;
    wanted.input = name;
    return wanted;
}

std::optional<Images::Held> Look::hold(const Images::Wanted& wanted) {
    std::optional<Images::Held> held = images_->add(wanted, [this](const std::string& name) { return uvSet(name); });
    if (held) {
        const boost::json::value* const set = held->info.if_contains("texCoord");
        const std::size_t place = set == nullptr ? 0 : set->to_number<std::size_t>();
        reads_.uvSets = std::max(reads_.uvSets, place + 1);
        if (wanted.normal && !reads_.tangents) {
            reads_.tangents = place;
        }
    }
    return held;
}

std::optional<boost::json::object> Look::normal(const std::string& name) {
    const Input* const set = input(name);
    const Texture* const texture = set == nullptr ? nullptr : std::get_if<Texture>(set);
    if (texture == nullptr) {
        return std::nullopt;
    }
    held_.insert(name);
    Images::Wanted wanted = wanting(name);
    wanted.colour = *texture;
    wanted.normal = true;
    std::optional<Images::Held> held = hold(wanted);
    if (!held) {
        return std::nullopt;
    }
    if (texture->normalScale != 1.0F) {
        held->info["scale"] = texture->normalScale;
    }
    return std::move(held->info);
}

std::size_t Look::uvSet(const std::string& name) {
    if (name.empty()) {
        return 0;
    }
    std::optional<std::size_t> set;
    for (const Mesh* const mesh : wearers_) {
        const auto found = std::ranges::find(mesh->uvs, name, &mesh::Attribute<glm::vec2>::name);
        const std::size_t place = found == mesh->uvs.end() ? 0 : static_cast<std::size_t>(std::distance(mesh->uvs.begin(), found));
        if (set && *set != place) {
            note("reads the UV set " + name + ", which is not the same one of every mesh that wears it, so only some show it");
            break;
        }
        set = place;
    }
    return set ? *set : numbered(name);
}

float Look::thickness() const {
    float least = std::numeric_limits<float>::max();
    for (const Mesh* const mesh : wearers_) {
        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(std::numeric_limits<float>::lowest());
        for (const glm::vec3& point : mesh->points) {
            low = glm::min(low, point);
            high = glm::max(high, point);
        }
        for (const float side : { high.x - low.x, high.y - low.y, high.z - low.z }) {
            least = side > 0.0F ? std::min(least, side) : least;
        }
    }
    return least < std::numeric_limits<float>::max() ? least : 1.0F;
}

void Look::extend(std::string_view name, boost::json::object extension) {
    extended_[name] = std::move(extension);
    extensions_.emplace(name);
}

void Look::note(const std::string& text) {
    const std::string line = "material " + material_.name + "'s " + text;
    if (std::ranges::find(notes_, line) == notes_.end()) {
        notes_.push_back(line);
    }
}

void Look::put(boost::json::object* into, const std::string& name, std::string_view stem, Channel channel) {
    const Fed number = fed(name);
    float value = number.value.x;
    if (number.texture) {
        Images::Wanted wanted = wanting(name);
        wanted.channels.emplace(channel, *number.texture);
        if (const std::optional<Images::Held> held = hold(wanted)) {
            value = held->channels.at(channel);
            (*into)[std::string(stem) + "Texture"] = held->info;
        }
    }
    const float within = std::clamp(value, 0.0F, 1.0F);
    if (within != value) {
        note(name + " is outside zero to one, and is written as the nearest");
    }
    (*into)[std::string(stem) + "Factor"] = within;
}

void Look::putColour(boost::json::object* into, const Fed& colour, const std::string& name, std::string_view stem) {
    glm::vec3 value = colour.value;
    if (colour.texture) {
        Images::Wanted wanted = wanting(name);
        wanted.colour = colour.texture;
        if (const std::optional<Images::Held> held = hold(wanted)) {
            value = held->colour;
            (*into)[std::string(stem) + "Texture"] = held->info;
        }
    }
    (*into)[std::string(stem) + "Factor"] = arrayOf(value);
}

void Look::weigh(Fed* colour, float weight) {
    colour->value *= weight;
    if (colour->texture) {
        colour->texture->scale *= glm::vec4(glm::vec3(weight), 1.0F);
        colour->texture->bias *= glm::vec4(glm::vec3(weight), 1.0F);
    }
}

bool Look::thin() const {
    const Input* const set = input("geometry_thin_walled");
    const Constant* const constant = set == nullptr ? nullptr : std::get_if<Constant>(set);
    const bool* const walled = constant == nullptr ? nullptr : std::get_if<bool>(&constant->value);
    return walled != nullptr && *walled;
}

Look::Fed Look::scattered(const Fed& colour) {
    note("subsurface has no place in glTF, so its colour is written as the base's");
    held_.insert({ "subsurface_weight", "subsurface_color", "subsurface_radius", "subsurface_radius_scale", "subsurface_scatter_anisotropy" });
    const float weight = std::clamp(constant("subsurface_weight"), 0.0F, 1.0F);
    if (weight <= 0.0F) {
        return colour;
    }
    Fed under = fed("subsurface_color");
    if (weight >= 1.0F) {
        return under;
    }
    // two images are not mixed, and the one that weighs more stands for both
    if (colour.texture || under.texture) {
        return weight > 0.5F ? under : colour;
    }
    return { .value = glm::mix(colour.value, under.value, weight) };
}

Look::Fed Look::base() {
    const Input* const set = input("base_color");
    const Attribute* const attribute = set == nullptr ? nullptr : std::get_if<Attribute>(set);
    const auto first = [attribute](const Mesh* mesh) { return !mesh->colors.empty() && mesh->colors.front().name == attribute->name; };
    reads_.tinted = attribute != nullptr && !wearers_.empty() && std::ranges::all_of(wearers_, first);
    Fed colour;
    if (reads_.tinted) {
        held_.insert("base_color");
        colour.value = glm::vec3(1.0F);
    } else {
        colour = fed("base_color");
    }
    weigh(&colour, constant("base_weight"));
    if (shows("subsurface_weight") && !thin()) {
        colour = scattered(colour);
    }

    const Input* const metal = input("base_metalness");
    const bool metallic = metal != nullptr && *metal != Input(Constant{});
    const Input* const through = input("transmission_weight");
    const Constant* const passes = through == nullptr ? nullptr : std::get_if<Constant>(through);
    const float* const whole = passes == nullptr ? nullptr : std::get_if<float>(&passes->value);
    if (!shows("transmission_weight")) {
        return colour;
    }
    const float depth = thin() ? 0.0F : constant("transmission_depth");
    const bool same = set != nullptr && input("transmission_color") != nullptr && *set == *input("transmission_color");
    if (whole != nullptr && *whole >= 1.0F && !metallic) {
        // nothing of the base shows, and glTF tints what passes through by its colour
        if (depth > 0.0F) {
            return { .value = glm::vec3(1.0F) };
        }
        return fed("transmission_color");
    }
    if (depth <= 0.0F) {
        held_.insert("transmission_color");
        if (!same) {
            note("transmission_color is left out, because glTF tints what passes through by the base colour");
        }
    } else if (colour.texture || colour.value != glm::vec3(1.0F)) {
        note("base_color tints what passes through too in glTF");
    }
    return colour;
}

Look::Opacity Look::opacity() {
    const std::string name = "geometry_opacity";
    held_.insert(name);
    const interchange::Opacity opaque = opacityOf(material_);
    if (!opaque.alpha) {
        return { .alpha = { .value = glm::vec3(1.0F) }, .cutoff = opaque.cutoff };
    }
    // one that a pattern gives is written as opaque, which nothing cuts out
    const bool written = std::holds_alternative<Constant>(*opaque.alpha) || std::holds_alternative<Texture>(*opaque.alpha);
    return { .alpha = fedBy(*opaque.alpha, name), .cutoff = written ? opaque.cutoff : std::nullopt };
}

void Look::addCore() {
    boost::json::object core;
    const Fed colour = base();
    const Opacity opaque = opacity();
    const bool clear = opaque.alpha.texture || opaque.alpha.value.x < 1.0F || opaque.cutoff;
    glm::vec3 factor = colour.value;
    float alpha = opaque.alpha.texture ? 1.0F : std::clamp(opaque.alpha.value.x, 0.0F, 1.0F);
    Images::Wanted wanted = wanting("base_color");
    wanted.colour = colour.texture;
    if (opaque.alpha.texture) {
        wanted.channels.emplace(Channel::Alpha, *opaque.alpha.texture);
    } else if (clear) {
        wanted.numbers.emplace(Channel::Alpha, 1.0F);
    }
    if (!wanted.colour) {
        wanted.numbers.insert({ { Channel::Red, 1.0F }, { Channel::Green, 1.0F }, { Channel::Blue, 1.0F } });
    }
    if (const std::optional<Images::Held> held = hold(wanted)) {
        core["baseColorTexture"] = held->info;
        factor = colour.texture ? held->colour : factor;
        if (opaque.alpha.texture) {
            const auto found = held->channels.find(Channel::Alpha);
            alpha = found == held->channels.end() ? 1.0F : found->second;
        }
    }
    core["baseColorFactor"] = boost::json::array{ factor.x, factor.y, factor.z, alpha };
    if (clear) {
        made_["alphaMode"] = opaque.cutoff ? "MASK" : "BLEND";
        if (opaque.cutoff) {
            made_["alphaCutoff"] = *opaque.cutoff;
        }
    }

    const Fed metal = fed("base_metalness");
    const Fed rough = fed("specular_roughness");
    float metallic = metal.value.x;
    float roughness = rough.value.x;
    Images::Wanted packed = wanting("metallic_roughness");
    const auto want = [&packed](const Fed& number, Channel channel) {
        if (number.texture) {
            packed.channels.emplace(channel, *number.texture);
        } else if (number.value.x != 0.0F) {
            packed.numbers.emplace(channel, 1.0F);
        }
    };
    want(metal, Channel::Blue);
    want(rough, Channel::Green);
    if (const std::optional<Images::Held> held = hold(packed)) {
        core["metallicRoughnessTexture"] = held->info;
        const auto factorOf = [&held](Channel channel, float otherwise) {
            const auto found = held->channels.find(channel);
            return found == held->channels.end() ? otherwise : found->second;
        };
        metallic = factorOf(Channel::Blue, metallic);
        roughness = factorOf(Channel::Green, roughness);
    }
    core["metallicFactor"] = std::clamp(metallic, 0.0F, 1.0F);
    core["roughnessFactor"] = std::clamp(roughness, 0.0F, 1.0F);
    made_["pbrMetallicRoughness"] = std::move(core);
}

void Look::addNormal() {
    if (std::optional<boost::json::object> map = normal("geometry_normal")) {
        made_["normalTexture"] = std::move(*map);
    }
}

void Look::addSpecular() {
    const float index = constant("specular_ior");
    if (index != COMMON_INDEX) {
        // glTF's index is at least one, or zero for a mirror
        extend("KHR_materials_ior", { { "ior", index == 0.0F ? 0.0F : std::max(index, 1.0F) } });
        if (index != 0.0F && index < 1.0F) {
            note("specular_ior is below one, which glTF cannot hold, and is written as one");
        }
    }
    const Input whole = Constant{ .type = v3d::material::Type::Float, .value = 1.0F, .colourSpace = {} };
    const Input* const weight = input("specular_weight");
    const Input* const colour = input("specular_color");
    held_.insert({ "specular_weight", "specular_color" });
    if ((weight == nullptr || *weight == whole) && colour == nullptr) {
        return;
    }
    boost::json::object specular;
    put(&specular, "specular_weight", "specular", Channel::Alpha);
    putColour(&specular, fed("specular_color"), "specular_color", "specularColor");
    extend("KHR_materials_specular", std::move(specular));
}

void Look::addAnisotropy() {
    held_.insert("specular_roughness_anisotropy");
    if (!shows("specular_roughness_anisotropy")) {
        return;
    }
    const Fed strength = fed("specular_roughness_anisotropy");
    boost::json::object made;
    float value = strength.value.x;
    if (strength.texture) {
        // the texture's red and green say which way the highlight runs, and one and a half are
        // along the first UV axis
        Images::Wanted wanted = wanting("specular_roughness_anisotropy");
        wanted.channels.emplace(Channel::Blue, *strength.texture);
        wanted.numbers = { { Channel::Red, 1.0F }, { Channel::Green, 0.5F } };
        if (const std::optional<Images::Held> held = hold(wanted)) {
            value = held->channels.at(Channel::Blue);
            made["anisotropyTexture"] = held->info;
        }
    }
    if (value > 0.0F) {
        made["anisotropyStrength"] = std::clamp(value, 0.0F, 1.0F);
        extend("KHR_materials_anisotropy", std::move(made));
        reads_.tangents = reads_.tangents.value_or(0);
    }
}

void Look::addTransmission() {
    held_.insert({ "transmission_weight", "geometry_thin_walled" });
    if (!shows("transmission_weight")) {
        return;
    }
    boost::json::object transmission;
    put(&transmission, "transmission_weight", "transmission", Channel::Red);
    extend("KHR_materials_transmission", std::move(transmission));
    if (thin()) {
        return;
    }
    // a volume is closed, and glTF asks that it have one side
    made_["doubleSided"] = false;
    boost::json::object volume{ { "thicknessFactor", thickness() } };
    const float depth = constant("transmission_depth");
    if (depth > 0.0F) {
        const Fed colour = fed("transmission_color");
        if (colour.texture) {
            note("transmission_color is a texture, which glTF has no place for in a volume, so it is written as its default");
        }
        volume["attenuationDistance"] = depth;
        volume["attenuationColor"] = arrayOf(colour.value);
    }
    extend("KHR_materials_volume", std::move(volume));
    held_.insert({ "transmission_dispersion_scale", "transmission_dispersion_abbe_number" });
    if (shows("transmission_dispersion_scale")) {
        const float scale = constant("transmission_dispersion_scale");
        const float abbe = constant("transmission_dispersion_abbe_number");
        if (scale > 0.0F && abbe > 0.0F) {
            extend("KHR_materials_dispersion", { { "dispersion", DISPERSION * scale / abbe } });
        }
    }
}

void Look::addDiffuseTransmission() {
    if (!shows("subsurface_weight") || !thin()) {
        return;
    }
    // a thin wall sends part of its subsurface through and the rest back, and glTF's holds what
    // goes through
    const float anisotropy = constant("subsurface_scatter_anisotropy");
    const float part = std::clamp((1.0F + anisotropy) / 2.0F, 0.0F, 1.0F);
    if (part < 1.0F) {
        note("subsurface is reflected in part by its thin wall, which glTF cannot hold, so that part is left out");
    }
    boost::json::object diffuse;
    put(&diffuse, "subsurface_weight", "diffuseTransmission", Channel::Alpha);
    diffuse["diffuseTransmissionFactor"] = diffuse["diffuseTransmissionFactor"].to_number<float>() * part;
    putColour(&diffuse, fed("subsurface_color"), "subsurface_color", "diffuseTransmissionColor");
    held_.insert({ "subsurface_radius", "subsurface_radius_scale" });
    extend("KHR_materials_diffuse_transmission", std::move(diffuse));
}

void Look::addCoat() {
    held_.insert({ "coat_weight", "coat_roughness" });
    if (!shows("coat_weight")) {
        return;
    }
    boost::json::object coat;
    put(&coat, "coat_weight", "clearcoat", Channel::Red);
    put(&coat, "coat_roughness", "clearcoatRoughness", Channel::Green);
    if (std::optional<boost::json::object> map = normal("geometry_coat_normal")) {
        coat["clearcoatNormalTexture"] = std::move(*map);
    }
    if (input("coat_ior") != nullptr && constant("coat_ior") != COMMON_INDEX) {
        note("coat_ior is written as glTF's one index, 1.5");
    }
    extend("KHR_materials_clearcoat", std::move(coat));
}

void Look::addFuzz() {
    held_.insert({ "fuzz_weight", "fuzz_color", "fuzz_roughness" });
    if (!shows("fuzz_weight")) {
        return;
    }
    // a sheen of any colour is a fuzz of weight one, and the translation's node says so of one
    // whose colour is a texture
    const Node* const node = translationOf(material_, "fuzz_weight");
    const float weight = node != nullptr && node->definition == FROM_GLTF ? 1.0F : constant("fuzz_weight");
    if (weight <= 0.0F) {
        return;
    }
    Fed colour = fed("fuzz_color");
    weigh(&colour, weight);
    boost::json::object sheen;
    putColour(&sheen, colour, "fuzz_color", "sheenColor");
    put(&sheen, "fuzz_roughness", "sheenRoughness", Channel::Alpha);
    extend("KHR_materials_sheen", std::move(sheen));
}

void Look::addFilm() {
    held_.insert({ "thin_film_weight", "thin_film_thickness", "thin_film_ior" });
    if (!shows("thin_film_weight")) {
        return;
    }
    boost::json::object film;
    put(&film, "thin_film_weight", "iridescence", Channel::Red);
    film["iridescenceIor"] = std::max(constant("thin_film_ior"), 1.0F);
    const Fed thickness = fed("thin_film_thickness");
    float most = thickness.value.x;
    if (thickness.texture) {
        // the image runs from the least thickness to the greatest
        Images::Wanted wanted = wanting("thin_film_thickness");
        Texture plain = *thickness.texture;
        plain.scale = glm::vec4(1.0F);
        plain.bias = glm::vec4(0.0F);
        wanted.channels.emplace(Channel::Green, plain);
        if (const std::optional<Images::Held> held = hold(wanted)) {
            film["iridescenceThicknessTexture"] = held->info;
            film["iridescenceThicknessMinimum"] = std::max(thickness.texture->bias.x, 0.0F) * NANOMETRES;
            most = thickness.texture->bias.x + thickness.texture->scale.x;
        }
    }
    film["iridescenceThicknessMaximum"] = std::max(most, 0.0F) * NANOMETRES;
    extend("KHR_materials_iridescence", std::move(film));
}

void Look::addEmission() {
    held_.insert({ "emission_color", "emission_luminance" });
    if (!shows("emission_luminance")) {
        return;
    }
    float strength = constant("emission_luminance");
    if (strength <= 0.0F) {
        return;
    }
    putColour(&made_, fed("emission_color"), "emission_color", "emissive");
    if (strength != 1.0F) {
        extend("KHR_materials_emissive_strength", { { "emissiveStrength", strength } });
    }
}

void Look::noteLeft() {
    for (const auto& [terminal, name] : { std::pair(&material_.displacement, "displacement"), std::pair(&material_.volume, "volume") }) {
        if (terminal->has_value()) {
            note(std::string(name) + " has no place in glTF, and is left out");
        }
    }
    if (!material_.surface) {
        note("surface is not one glTF can hold, so it is written plain");
        return;
    }
    for (const auto& [name, input] : material_.surface->inputs) {
        const v3d::material::Parameter* const parameter = v3d::material::openPbrInput(name);
        if (held_.contains(name) || parameter == nullptr || !lobeShows(parameter->lobe)) {
            continue;
        }
        const Constant* const constant = std::get_if<Constant>(&input);
        if (constant == nullptr || constant->value != parameter->value) {
            note(name + " has no place in glTF, and is left out");
        }
    }
}

};  // namespace v3d::interchange::gltf::internal
