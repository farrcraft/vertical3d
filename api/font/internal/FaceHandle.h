/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H

#include <hb.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace v3d::font::internal {

class SvgDocuments;

/**
 * Owns one FreeType face from construction to destruction, and the HarfBuzz face that shapes
 * text over it. face and shaping are null when the file could not be opened or has no Unicode
 * character map, and opening then says which.
 **/
class FaceHandle final {
 public:
    /**
     * @param library the library the face is opened through, which has to outlive it
     **/
    FaceHandle(FT_Library library, const char* filename);
    ~FaceHandle();
    FaceHandle(const FaceHandle&) = delete;
    FaceHandle& operator=(const FaceHandle&) = delete;

    /**
     * Set the size glyphs are loaded at, in pixels. A face has one size at a time, so a font
     * sets its size before each load that may follow another font's.
     *
     * The face's transform is cleared, so a load that moves its glyph by a fraction of a pixel
     * sets its own. A hinted load asks for light hinting, which fits outlines to whole pixels
     * vertically only, and leaves them where they fall horizontally.
     *
     * @return whether FreeType took the size
     **/
    bool size(float pixels);

    /**
     * Set the normalized coordinates glyphs are loaded at, in 2.14 fixed point, or none for
     * every axis's default. A face has one set at a time, so every load sets those of its own
     * glyph first. Setting the coordinates already set costs nothing.
     *
     * @return whether FreeType took them. A face with no axes takes only none
     **/
    bool vary(const std::vector<std::int32_t>& coordinates);

    // metrics and advances are 26.6 fixed point, 64 units to the pixel
    static constexpr float FIXED_POINT_SCALE = 64.0F;

    FT_Face face = nullptr;
    FT_Error opening = 0;  /**< FreeType's error when the file did not open, and 0 when it opened **/
    hb_face_t* shaping = nullptr;
    std::unique_ptr<SvgDocuments> documents;  /**< the face's SVG documents, as they are parsed **/
    std::vector<std::int32_t> varied;         /**< the coordinates FreeType holds, set only by vary() **/

 private:
    // the resolution FT_Set_Char_Size is given, in dots per inch, at which one point is one pixel
    static constexpr FT_UInt RESOLUTION_DPI = 72;
};

};  // namespace v3d::font::internal
