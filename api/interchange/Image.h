/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace v3d::interchange {

/**
 * An image a file holds within itself, as a .glb, a .usdz or a data URI does.
 *
 * name is a file name with an extension and no directory, unique among the scene's images. A
 * material's texture names the image by it, where one with a file of its own names the file by
 * its whole path. bytes is the image as its file would hold it.
 **/
struct Image {
    std::string name;
    std::string bytes;
};

/**
 * Add an image to a scene's, named after the name its file gives it. A character that cannot be
 * in a file name is made an underscore. The extension is that of the format the bytes are in. A
 * name that is taken gains _1, _2 and so on.
 *
 * @return the image's name, for a texture to name it by
 **/
std::string addImage(std::vector<Image>* images, std::string_view name, std::string bytes);

};  // namespace v3d::interchange
