/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::textures {

/**
 * A texture set as a preset read it: the inputs its images feed, and what is to be told of it.
 *
 * inputs holds a Texture for each input an image feeds, and a Constant for each value the preset
 * gives with an image. files are the files the textures read, each tile's among them. notes says,
 * as a sentence each, what was left out and what does not agree.
 **/
struct Set {
    std::string name {};
    std::string preset {};
    std::map<std::string, Input> inputs {};
    std::vector<boost::filesystem::path> files {};
    std::vector<std::string> notes {};
};

/**
 * Set a texture set's inputs on a material's surface. A texture replaces what fed its input. A
 * constant is set only on an input the material does not set. Every other input is left alone.
 *
 * @return nothing, or why the material is not changed: its surface is not OpenPBR Surface
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> apply(const Set& set, Material* material);

};  // namespace v3d::material::textures
