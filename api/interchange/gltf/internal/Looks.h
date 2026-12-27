/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/interchange/Image.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <api/material/Material.h>

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Images.h"
#include "Look.h"

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

/** The member of a material's extras that says it is the plain one, which no slot has. **/
inline constexpr std::string_view PLAIN = "vertical3d:plain";

/** What a file the writer wrote says made it. **/
inline constexpr std::string_view GENERATOR = "Vertical3D";

/**
 * Makes the materials, textures, samplers and images of a glTF document from a scene's. Each of
 * the scene's materials keeps its index, and the plain one is after them.
 *
 * A surface that is not OpenPBR Surface is translated onto it first, against MaterialX's
 * libraries.
 **/
class Looks final {
 public:
    Looks(const Scene& scene, const MaterialTools& tools);

    /** Make every material of the scene. **/
    void run();

    /**
     * The index of the material of the faces with none, made the first time it is asked for: a
     * white matte surface, since glTF's own default is a metal.
     **/
    std::size_t plain();

    /**
     * Add the textures of a cut-out figure's images. This comes before finish().
     *
     * @param rig the figure's rig
     * @param notes gains a line for each that cannot be read or made. Its texture then has no image
     * @return by image of the rig: its texture
     **/
    std::vector<std::size_t> texturesOf(const v3d::animation::rig::Rig& rig, std::vector<std::string>* notes);

    /** What a material of the scene's reads of the meshes that wear it. **/
    const Look::Reads& reads(std::size_t material) const;

    /**
     * Put what was made into a document, all but its images, and give the extensions they use.
     **/
    std::set<std::string> finish(boost::json::object* document);

    const std::vector<Image>& images() const noexcept;

    const std::vector<std::string>& notes() const noexcept;

 private:
    /** The scene's materials, each with OpenPBR Surface as its surface or with none. **/
    std::vector<v3d::material::Material> translated();

    const Scene& scene_;
    const MaterialTools& tools_;
    Images images_;
    boost::json::array materials_;
    std::vector<Look::Reads> reads_;
    std::optional<std::size_t> plain_;
    std::set<std::string> extensions_;
    std::vector<std::string> notes_;
};

};  // namespace v3d::interchange::gltf::internal
