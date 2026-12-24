/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/material/Texture.h>

#include <cstddef>
#include <span>
#include <vector>

namespace v3d::material::textures::internal {

/**
 * One channel of an image being written, by its place among the image's own, and how many floats
 * apart its pixels' values are.
 **/
struct Plane {
    std::size_t channel = 0;
    std::size_t stride = 1;
};

/**
 * Read one channel of every pixel as floats, an integer as 0 to 1. A grey image's one channel is
 * its red, green and blue, and an image with no alpha has one of 1.
 *
 * @param channel 0 to 3 for red, green, blue and alpha
 * @param into where the first pixel's goes, with the others a stride apart
 **/
void readChannel(const v3d::image::Image& image, std::size_t channel, std::span<float> into, std::size_t stride);

/**
 * Write one channel of every pixel from floats. An integer channel holds 0 to 1, rounded to its
 * nearest value, and a value outside is held to the nearer end.
 *
 * @param plane the channel, and where its values are
 **/
void writeChannel(std::span<const float> from, const Plane& plane, v3d::image::Image* image);

/** The channel of a pixel that a part of an image is. The whole of it starts at the first. **/
std::size_t placeOf(Texture::Channel part);

/**
 * The values a texture reads at every pixel, scaled and biased, before a normal is turned or a
 * colour converted.
 *
 * @param width how many floats a pixel gives: one, of the texture's channel, or three
 **/
std::vector<float> readTexture(const Texture& texture, const v3d::image::Image& image, std::size_t width);

/**
 * Scale a normal map's x and y by the texture's normal scale, and turn its green to a convention.
 *
 * @param normals three floats a pixel
 **/
void turnNormals(const Texture& texture, Texture::Green green, std::vector<float>* normals);

};  // namespace v3d::material::textures::internal
