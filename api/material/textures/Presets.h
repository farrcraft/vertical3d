/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/textures/Preset.h>

#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures {

/**
 * The presets a set can be read or written by: the defaults that are built into the library, and
 * those a project adds.
 **/
class Presets final {
 public:
    /**
     * The defaults alone, in the order a set is matched against them: Substance 3D Painter's
     * metallic and roughness export, its OpenPBR names, glTF's packing, and the names painters and
     * texture libraries commonly use.
     **/
    Presets();

    /**
     * Add the presets of a directory: each .json file directly in it, in the order of their names.
     * One with a default's name takes the default's place. A directory that does not exist adds
     * none.
     *
     * @return why each file that is not a preset was left out, which names the file
     **/
    std::vector<std::string> add(const boost::filesystem::path& directory);

    /**
     * The presets a set is matched against when none is named, in turn: the defaults, or what took
     * their places. A preset added under a name of its own is used only when it is named.
     **/
    const std::vector<Preset>& defaults() const noexcept;

    /** The preset of a name, or null for none. **/
    const Preset* named(std::string_view name) const;

    /** The name of every preset, the defaults first. **/
    std::vector<std::string> names() const;

 private:
    std::vector<Preset> defaults_;
    std::vector<Preset> added_;
};

};  // namespace v3d::material::textures
