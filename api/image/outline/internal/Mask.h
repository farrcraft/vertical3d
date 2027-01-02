/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::image::outline::internal {

/**
 * Which pixels of an image are painted. A border of one unpainted pixel surrounds the image, so the
 * neighbours of every pixel can be asked for.
 **/
class Mask final {
 public:
    /**
     * A mask with nothing painted.
     * @param size the image's size in pixels
     **/
    explicit Mask(const glm::ivec2& size);

    /** The image's size, without the border. **/
    const glm::ivec2& size() const;

    /**
     * Whether a pixel is painted.
     * @param pixel the pixel, from -1 to the image's size on each axis
     **/
    bool at(const glm::ivec2& pixel) const;

    void paint(const glm::ivec2& pixel);
    void paintAll();

    /**
     * Clear each island with too few pixels. Pixels that touch at a side or a corner are one
     * island.
     * @param fewest how many pixels an island needs to stay
     **/
    void dropIslands(std::size_t fewest);

    /**
     * Paint every pixel with a point nearer than this to a painted pixel, inside the image.
     **/
    void grow(std::int64_t pixels);

    /**
     * Clear every pixel with a point nearer than this to an unpainted pixel or to the outside of
     * the image.
     **/
    void shrink(std::int64_t pixels);

    /**
     * Paint every unpainted pixel that no path through the sides of unpainted pixels joins to the
     * outside of the image.
     **/
    void fillHoles();

 private:
    std::size_t index(const glm::ivec2& pixel) const;

    /** Paint every cell, the border's too, with a point nearer than this to a painted one. **/
    void spread(std::int64_t pixels);

    /** The row of the first painted cell at or below a cell in its column, or the row count. **/
    int nextPainted(const glm::ivec2& cell) const;

    /** Exchange painted and unpainted cells, the border's too. **/
    void invert();

    void clearBorder();

    glm::ivec2 size_;
    glm::ivec2 cells_;                  // the size with the border
    std::vector<std::uint8_t> painted_;  // 1 for a painted cell and 0 for any other
};

};  // namespace v3d::image::outline::internal
