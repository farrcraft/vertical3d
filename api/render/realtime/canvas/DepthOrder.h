/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/PolygonClip.h>
#include <api/render/realtime/resource/Handle.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "World.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::canvas {

/**
 * World quads and triangle lists collected with a depth key and handed to a canvas furthest
 * first.
 *
 * The caller supplies the key. In an isometric projection it is how far up the ground plane a
 * sprite's feet are, which nothing here can compute. A larger key is further away and is drawn
 * first. At equal keys, effects drawn from distance fields come first, by their layer, so that
 * they lie beneath the glyphs they belong to. Otherwise equal keys are drawn grouped by
 * texture, then by the pipeline a picture's paint draws it with, and glyphs by their bands,
 * and otherwise in the order they were added. A caller
 * that needs fewer batch cuts quantises its key, to a tile row for example, and lets
 * the tie-break merge them. A key that is not a number is drawn last.
 *
 * **A group keeps a figure whole.** Entries added between group() and close() are sorted as one
 * item under the group's key and drawn in the order they were added, whatever their textures.
 * Nothing at that key, a second group included, is drawn between them. At equal keys a group
 * sorts by its first entry's texture, as a quad would, and never as a field. Inside it, fields
 * are not put before glyphs and nothing is grouped by texture, so a caller adds a label's effects
 * before its glyphs. A group's batches merge with those beside it only where they meet and share
 * a texture.
 *
 * A clip lives in one group. It cuts the group's entries from where it opens to unclip() or the
 * group's end, as World::clip() cuts them, and never reaches an entry outside the group.
 *
 * World itself still draws in submission order. This is one way of choosing that order.
 **/
class DepthOrder final {
 public:
    /**
     * Drop everything collected, and any group left open, keeping the capacity.
     **/
    void clear();

    /**
     * An untextured quad, drawn against the renderer's white texture.
     * @param key how far away the quad is, in whatever measure the caller sorts by
     * @param corners the quad's corners in perimeter order
     * @param colour the fill colour
     **/
    void quad(float key, const World::Corners& corners, const glm::vec4& colour);

    /**
     * A quad sampling a region of a texture, with World::quad's meaning for the rest.
     * @param key how far away the quad is, in whatever measure the caller sorts by
     * @param corners the quad's corners in perimeter order
     * @param uv0 the texture coordinate at the first corner
     * @param uv1 the texture coordinate at the third
     * @param colour multiplied with what is sampled, so white leaves the texture alone
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void quad(float key, const World::Corners& corners, const glm::vec2& uv0,
        const glm::vec2& uv1, const glm::vec4& colour, const resource::TextureHandle& texture);

    /**
     * A quad sampling a region of a texture, with its own blend mode and dark colour, with
     * World::quad's meaning for the rest.
     * @param key how far away the quad is, in whatever measure the caller sorts by
     * @param corners the quad's corners in perimeter order
     * @param uv0 the texture coordinate at the first corner
     * @param uv1 the texture coordinate at the third
     * @param paint the quad's colour, dark colour and blend mode
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void quad(float key, const World::Corners& corners, const glm::vec2& uv0,
        const glm::vec2& uv1, const World::Paint& paint, const resource::TextureHandle& texture);

    /**
     * A triangle list sampling a texture, with World::triangles' meaning for the rest. A list
     * that World would refuse is dropped here.
     * @param key how far away the list is, in whatever measure the caller sorts by
     * @param points the list's points, copied rather than kept
     * @param indices three per triangle, each naming one of these points
     * @param colour multiplied with what is sampled, so white leaves the texture alone
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void triangles(float key, std::span<const World::Point> points, std::span<const uint32_t> indices,
        const glm::vec4& colour, const resource::TextureHandle& texture);

    /**
     * A triangle list with its own blend mode and dark colour, with World::triangles' meaning for
     * the rest. A list that World would refuse is dropped here.
     * @param key how far away the list is, in whatever measure the caller sorts by
     * @param points the list's points, copied rather than kept
     * @param indices three per triangle, each naming one of these points
     * @param paint the list's colour, dark colour and blend mode
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void triangles(float key, std::span<const World::Point> points, std::span<const uint32_t> indices,
        const World::Paint& paint, const resource::TextureHandle& texture);

    /**
     * Open a group under a key. Every entry added until close() belongs to it, and the group's
     * key stands for the key each of them is given. Groups do not nest: opening a group while
     * one is open closes the first.
     * @param key how far away the group is, in whatever measure the caller sorts by
     **/
    void group(float key);

    /**
     * Close the open group, so the entries after it sort by their own keys. Nothing happens
     * when no group is open.
     **/
    void close() noexcept;

    /**
     * Cut the open group's entries from here on to a polygon, with World::clip's meaning for the
     * rest. The clip ends at unclip() or at the group's end. A clip opened while one is open
     * replaces it.
     * @return false, adding nothing, when no group is open or World::clip would refuse the polygon
     **/
    bool clip(std::span<const glm::vec2> polygon, animation::rig::PolygonClip::Keep keep, const glm::mat4& plane = glm::mat4(1.0F));

    /**
     * End the open group's clip. Nothing happens when no group is open.
     **/
    void unclip();

    /**
     * A glyph drawn from its curves, with World::glyph's meaning for the rest.
     * @param key how far away the glyph is, in whatever measure the caller sorts by
     * @param corners the quad's corners in perimeter order
     * @param glyph the glyph's em corners, bands and textures
     * @param colour the glyph's colour
     **/
    void glyph(float key, const World::Corners& corners, const World::Glyph& glyph, const glm::vec4& colour);

    /**
     * An effect drawn from a distance field, with World::field's meaning for the rest.
     * @param key how far away the effect is, in whatever measure the caller sorts by
     * @param layer the effect's place among a glyph's effects. At equal keys a lower layer is
     *        drawn first, and every field before anything else
     * @param corners the quad's corners in perimeter order
     * @param uv0 the field's texture coordinate at the first corner
     * @param uv1 the field's texture coordinate at the third
     * @param colour the effect's colour, whose alpha is multiplied by the effect's coverage
     * @param texture the atlas holding the glyph's distance field
     * @param ramp where the effect is whole and where it is gone, from fieldRamp()
     * @param contrast how much its coverage is strengthened, as text's is
     **/
    void field(float key, uint32_t layer, const World::Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
        const glm::vec4& colour, const resource::TextureHandle& texture, uint32_t ramp, float contrast = 0.0F);

    /**
     * Add everything collected to a canvas, furthest first. The canvas's current transform
     * applies to it as it would to quads added directly.
     **/
    void into(World* canvas) const;

    /**
     * @return how many entries have been collected, each entry of a group counted
     **/
    std::size_t size() const noexcept;

 private:
    struct Entry {
        float key;
        World::Corners corners;
        glm::vec2 uv0;
        glm::vec2 uv1;
        World::Paint paint;               /**< a picture's paint, or text's colour in paint.colour **/
        resource::TextureHandle texture;  /**< unset for an untextured quad **/
        std::optional<World::Glyph> glyph;  /**< set for a glyph drawn from its curves **/
        std::optional<uint32_t> ramp;       /**< set for an effect drawn from a distance field **/
        uint32_t layer = 0;                 /**< an effect's place among its glyph's effects **/
        float contrast = 0.0F;              /**< an effect's contrast **/
        std::size_t firstPoint = 0;         /**< a triangle list's first point in points_ **/
        std::size_t pointCount = 0;         /**< and how many it has. 0 for any other entry **/
        std::size_t firstIndex = 0;         /**< its first index in indices_ **/
        std::size_t indexCount = 0;         /**< and how many it has **/
        std::optional<std::size_t> group;   /**< the group the entry belongs to **/
        std::optional<animation::rig::PolygonClip::Keep> clip;  /**< set where a clip opens, its polygon at firstPoint in polygons_ **/
        glm::mat4 plane{1.0F};              /**< the clip polygon's plane **/
        bool unclip = false;                /**< where a clip ends **/
    };

    /**
     * @return what the sort moves: each entry outside a group, and the first entry of each
     *         group, standing for the group
     **/
    std::vector<std::size_t> items() const;

    /**
     * @return whether the item an entry stands for is drawn before the other's
     **/
    static bool before(const Entry& first, const Entry& second);

    /**
     * @return an order over the pipelines a picture's paint draws it with, so that pictures
     *         drawn the same way sort together
     **/
    static int pipeline(const World::Paint& paint) noexcept;

    /**
     * Key an entry by the open group, and add it.
     **/
    void add(Entry entry);

    /**
     * Hand one entry to a canvas.
     **/
    void draw(const Entry& entry, World* canvas) const;

    std::vector<Entry> entries_;
    std::vector<World::Point> points_;
    std::vector<uint32_t> indices_;
    std::vector<glm::vec2> polygons_;  /**< the corners of every clip polygon **/
    std::size_t marks_ = 0;            /**< how many entries open or end a clip rather than draw **/
    std::optional<float> open_;   /**< the key of the open group **/
    std::size_t groups_ = 0;      /**< how many groups have been opened **/
};

};  // namespace v3d::render::realtime::canvas
