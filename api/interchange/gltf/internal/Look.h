/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Images.h"

#include <boost/json.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * Makes glTF's form of one material whose surface is OpenPBR Surface: the core material and each
 * ratified extension that holds an input of it. An input that has no place in glTF, and that is
 * set to other than its default on a lobe that shows, is noted. A look runs once.
 **/
class Look final {
 public:
    using Wearers = std::vector<const Mesh*>;

    /**
     * @param wearers the meshes with a slot of the material, whose UV sets its textures read
     **/
    Look(const v3d::material::Material& material, Wearers wearers, const MaterialTools& tools, Images* images);

    boost::json::object run();

    /**
     * What the material reads of a mesh. tinted holds when its base colour is the first colour of
     * every mesh that wears it. uvSets is how many of its UV sets it reads, up to the last.
     * tangents is the UV set its tangents run along, when a normal map or a stretched highlight
     * needs them.
     **/
    struct Reads {
        bool tinted = false;
        std::size_t uvSets = 0;
        std::optional<std::size_t> tangents {};
    };

    const Reads& reads() const noexcept;

    /** The extensions the material uses. **/
    const std::set<std::string>& extensions() const noexcept;

    const std::vector<std::string>& notes() const noexcept;

 private:
    /** What an input holds: a value, and the texture that feeds it in place of the value. **/
    struct Fed {
        glm::vec3 value { 0.0F };
        std::optional<v3d::material::Texture> texture {};
    };

    /** An opacity: what feeds it, and the cutoff of one that masks the surface. **/
    struct Opacity {
        Fed alpha {};
        std::optional<float> cutoff {};
    };

    const v3d::material::Input* input(const std::string& name) const;

    /**
     * What feeds an input, which is then held. One fed by a pattern or an attribute has its
     * default, with a note. A colour is in linear Rec. 709.
     **/
    Fed fed(const std::string& name);

    /** What an input that is set feeds the one of a name, as fed() gives it. **/
    Fed fedBy(const v3d::material::Input& input, const std::string& name);

    /** An input's default. **/
    static Fed defaultOf(const std::string& name);

    /** The constant of an input that glTF has no texture for. A texture is noted. **/
    float constant(const std::string& name);

    /** Whether an input is not zero everywhere, as a lobe's weight is when the lobe shows. **/
    bool shows(const std::string& weight) const;

    /** Whether a lobe of OpenPBR's shows, so that what it sets matters. **/
    bool lobeShows(std::string_view lobe) const;

    glm::vec3 colourOf(const v3d::material::Constant& constant, const std::string& name);

    void addCore();
    void addNormal();
    void addSpecular();
    void addAnisotropy();
    void addTransmission();
    void addDiffuseTransmission();
    void addCoat();
    void addFuzz();
    void addFilm();
    void addEmission();

    /** Note what the material holds that is not written. **/
    void noteLeft();

    /**
     * The base colour, with its weight, a subsurface and a tint of what passes through worked in.
     **/
    Fed base();
    Opacity opacity();

    /** A base colour as a subsurface that is not thin walled leaves it, with a note. **/
    Fed scattered(const Fed& colour);

    /** Whether the surface is a thin wall, with nothing within it. **/
    bool thin() const;

    /** Multiply a colour, or the texture that feeds it. **/
    static void weigh(Fed* colour, float weight);

    /**
     * Put a number in an object as its stem with Factor after it, and the channel of the texture
     * that feeds it as the stem with Texture after it.
     **/
    void put(boost::json::object* into, const std::string& name, std::string_view stem, v3d::material::Texture::Channel channel);

    /** Put a colour in an object, and the texture that feeds it, as put() does. **/
    void putColour(boost::json::object* into, const Fed& colour, const std::string& name, std::string_view stem);

    Images::Wanted wanting(const std::string& name) const;
    std::optional<Images::Held> hold(const Images::Wanted& wanted);

    /** Where a normal map is, with its scale, or nothing for an input that is no texture. **/
    std::optional<boost::json::object> normal(const std::string& name);

    /** The number of the UV set a texture names, in the meshes that wear the material. **/
    std::size_t uvSet(const std::string& name);

    /** The least side of the meshes that wear the material, or 1 with none. **/
    float thickness() const;

    void extend(std::string_view name, boost::json::object extension);
    void note(const std::string& text);

    const v3d::material::Material& material_;
    const Wearers wearers_;
    const MaterialTools& tools_;
    Images* images_;
    boost::json::object made_;
    boost::json::object extended_;
    std::set<std::string> extensions_;
    std::set<std::string> held_;
    std::vector<std::string> notes_;
    Reads reads_;
};

};  // namespace v3d::interchange::gltf::internal
