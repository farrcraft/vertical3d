/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Transform.h>

#include <string>

/**
 * The tool that writes the display transform as a shader, for the realtime renderer, which links no
 * OpenColorIO.
 **/
namespace v3d::colour::tools::displaylight {

/**
 * The display transform up to the light a screen gives off, on the CPU. It takes linear Rec. 709
 * light through the default view of the built-in configuration's default display, and stops before
 * the display's clamp and its encoding. Its result is linear Rec. 709 light, and can be a little
 * outside 0 to 1.
 *
 * @throw OpenColorIO's exception, or std::runtime_error when the view holds no output transform
 **/
v3d::colour::Transform transform();

/**
 * The same conversion as GLSL that OpenColorIO writes: a function vec4 displayLight(vec4), which
 * leaves alpha as it is. The tables it reads are constant arrays, so it binds no texture.
 *
 * @throw OpenColorIO's exception, or std::runtime_error when the shader needs a texture that cannot
 *        be written as an array
 **/
std::string shader();

};  // namespace v3d::colour::tools::displaylight
