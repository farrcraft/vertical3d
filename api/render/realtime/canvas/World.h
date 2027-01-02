/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/PolygonClip.h>
#include <api/render/realtime/resource/Handle.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "TransformStack.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::canvas {

/**
 * Everything the engine draws as textured quads and triangle lists standing in the world,
 * accumulated as one stream.
 *
 * The CPU side of the world space quad primitive. It draws the same quads as Canvas, but in
 * world space as Line does. A quad here has four world corners and is drawn through
 * the camera its pass carries at set 0, so a pass whose camera was never set draws it in
 * clip space.
 *
 * Nothing here calls Vulkan.
 *
 * **The caller sets the draw order.** Quads are drawn in the order they were added, because
 * a quad's depth means something only to the caller. In an isometric projection a sprite is
 * behind another when its feet are further up the ground plane, not when it is further from
 * the camera. Depth testing hides a quad behind solid geometry and never behind another
 * quad.
 *
 * Batching follows Canvas: the stream cuts where the bound texture changes, and an
 * untextured quad names no texture and is drawn against the renderer's 1x1 white one.
 *
 * **Every entry blends premultiplied.** A picture, which is a quad or a triangle list, is painted
 * with a blend mode and may take a dark colour. Normal and additive pictures share a batch.
 * Multiply and screen each cut one, and so does a picture with a dark colour, whose vertices
 * are in a second stream of their own format. Text is always drawn normal.
 *
 * A clip cuts what is added while it is open to a polygon, as it is added, keeping what lies
 * inside the polygon or what lies outside. What is left is ordinary triangles, batched as any
 * other.
 **/
class World final {
 public:
    /**
     * How a picture is put on what is already drawn.
     **/
    enum class Blend : std::uint8_t {
        /**
         * Over what is there, by the picture's alpha.
         **/
        Normal,

        /**
         * Added to what is there, so it only lightens: a flame, a spark, a flash. Two additive
         * pictures give the same result in either order. It is drawn by the normal pipeline with
         * its alpha written as 0, so it shares a batch with normal pictures.
         **/
        Additive,

        /**
         * What is there multiplied by the picture's colour, by its alpha, so a colour up to white
         * only darkens: a shadow, a stain. In a floating-point target a colour above white
         * brightens.
         **/
        Multiply,

        /**
         * What is there lightened by the picture's colour as the inverse of multiply, so a colour
         * up to white takes nothing past white: a glow, a mist. In a floating-point target a
         * colour above white replaces what is there. Light there that is already above white can
         * come out darker, and additive never does that.
         **/
        Screen
    };

    /**
     * How a picture is coloured and blended.
     **/
    struct Paint final {
        glm::vec4 colour{1.0F};  /**< multiplied with what is sampled, so white leaves the texture alone **/

        /**
         * The colour a picture takes where its texture is black, rising to colour where the
         * texture is white: a two-colour tint. Unset leaves a dark texel dark, and costs nothing.
         **/
        std::optional<glm::vec3> dark;

        Blend blend = Blend::Normal;
    };

    /**
     * One vertex of the stream, in the layout the world quad pipeline declares.
     **/
    struct Vertex final {
        glm::vec3 position;
        glm::vec2 uv;
        /**
         * A picture's colour times its alpha, with an additive picture's alpha 0, both after the
         * tint. Text's colour as it was given, times the tint.
         **/
        glm::vec4 colour;
        uint32_t glyph = 0;  /**< where a curve glyph's data starts among its bands, or a distance field's ramp. Every other quad leaves it 0 **/
        float contrast = -1.0F;  /**< for text, how much its coverage is strengthened, from 0 to 1. Below 0 for what is not text **/
    };

    /**
     * One vertex of a picture with a dark colour, in the layout the two-colour pipeline declares.
     **/
    struct DarkVertex final {
        glm::vec3 position;
        glm::vec2 uv;
        glm::vec4 colour;  /**< as a picture's Vertex::colour **/
        glm::vec3 dark;    /**< the dark colour times the tint and times the alpha colour had before an additive picture's was set to 0 **/
    };

    /**
     * A glyph drawn from its curves, as Canvas::curves() draws one: the place in the em square
     * each corner of its quad carries, with y upwards, and where its data starts among the bands.
     **/
    struct Glyph final {
        std::array<glm::vec2, 4> em{};
        uint32_t bands = 0;
        resource::TextureHandle curveTexture;  /**< the float texture of the glyph's curves **/
        resource::TextureHandle bandTexture;   /**< and of its bands **/
        float contrast = 0.0F;       /**< how much its coverage is strengthened, from 0 to 1 **/
    };

    /**
     * A run of indices that can be drawn with one call, because everything in it samples
     * the same texture.
     **/
    struct Batch final {
        Batch() noexcept;

        resource::TextureHandle texture;  /**< unset for the untextured quads drawn against white **/
        resource::TextureHandle bands;    /**< set for a run of curve glyphs, whose curves are in texture **/
        bool field;             /**< whether the run samples a distance field **/
        Blend blend;            /**< Normal for a run of normal and additive pictures and for text, else Multiply or Screen **/
        bool dark;              /**< whether the run's vertices are in darkVertices(), and are drawn two-coloured **/
        uint32_t firstIndex;    /**< where the run starts in indices() **/
        uint32_t indices;       /**< how long the run is **/
    };

    /**
     * One point of a triangle list: where it is and where it samples its texture. The list's
     * colour is the same at every point.
     **/
    struct Point final {
        glm::vec3 position;
        glm::vec2 uv;
    };

    /**
     * The four corners of a quad, in order around its perimeter so that consecutive corners
     * share an edge. grid::tileCorners returns them in this order.
     **/
    typedef std::array<glm::vec3, 4> Corners;

    /**
     **/
    World();

    /**
     * Drop everything accumulated, reset the transform stack and the tint, and close any clip,
     * keeping the capacity. Called at the start of a tick, since the stream is rebuilt every
     * frame.
     **/
    void clear();

    /**
     * Push a copy of the current transform onto the modelview stack.
     **/
    void push();

    /**
     * Pop the modelview stack, back to the transform push() saved.
     **/
    void pop();

    /**
     * Apply a transform on top of the current one, so geometry can be described at the
     * origin and placed where it is drawn.
     **/
    void transform(const glm::mat4& applied);  // NOLINT(build/include_what_you_use) - the name, not std::transform

    /**
     * Translate the current transform.
     **/
    void translate(const glm::vec3& offset);

    /**
     * @return the transform vertices are being written through
     **/
    const glm::mat4& transform() const noexcept;

    /**
     * Multiply every quad added from here on by a colour, until the tint is set again. It is
     * a light over the whole world, such as dusk or an act's palette, set once rather than by
     * every caller. White leaves the colours alone.
     *
     * It is baked into the quads, so it suits a canvas built every frame, or part of one. A
     * canvas kept across frames is lit by the tint renderer::World::submit() takes instead,
     * which changes without building the canvas again.
     **/
    void tint(const glm::vec4& colour);

    /**
     * @return the colour quads are being multiplied by
     **/
    const glm::vec4& tint() const noexcept;

    /**
     * Cut everything added from here on to a polygon, until unclip(). A clip opened while one is
     * open replaces it, since clips do not nest.
     *
     * The polygon lies in the plane z = 0 of the current transform times plane, and what is added
     * is cut by where it falls along that plane's z axis. A figure drawn in its own 2D space
     * gives its polygon in that space, so its parts are cut wherever the figure stands.
     *
     * @param polygon the corners in order around its edge, either way round, concave or not
     * @param keep whether the polygon's inside or its outside is drawn
     * @param plane places the polygon's plane within the current transform
     * @return false, leaving nothing clipped, when the polygon crosses itself or has no area, or
     *         the plane has no inverse
     **/
    bool clip(std::span<const glm::vec2> polygon, animation::rig::PolygonClip::Keep keep, const glm::mat4& plane = glm::mat4(1.0F));

    /**
     * Stop cutting what is added. Nothing happens when no clip is open.
     **/
    void unclip() noexcept;

    /**
     * An untextured quad, drawn against the renderer's white texture.
     **/
    void quad(const Corners& corners, const glm::vec4& colour);

    /**
     * A quad sampling a region of a texture, painted normal.
     *
     * The uv rectangle is laid over the corners in the order they are given, so the first
     * corner takes uv0 and the third takes uv1 and the other two take one of each.
     *
     * @param corners the quad's corners in perimeter order, placed through the current transform
     * @param uv0 the texture coordinate at the first corner
     * @param uv1 the texture coordinate at the third
     * @param colour multiplied with what is sampled, so white leaves the texture alone
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void quad(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
        const glm::vec4& colour, const resource::TextureHandle& texture);

    /**
     * A quad sampling a region of a texture, with its own blend mode and dark colour.
     *
     * @param corners the quad's corners in perimeter order, placed through the current transform
     * @param uv0 the texture coordinate at the first corner
     * @param uv1 the texture coordinate at the third
     * @param paint the quad's colour, dark colour and blend mode
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void quad(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1,
        const Paint& paint, const resource::TextureHandle& texture);

    /**
     * Triangles sampling a texture, such as a mesh bent across a figure's joints.
     *
     * The points are placed through the current transform and the colour is multiplied by the
     * tint, as a quad's corners are. The list joins the open batch when it samples the same
     * texture, so a quad and a list from one sheet are one draw. A list with no points, or with an
     * index that names no point of its own, or whose indices are not whole triangles, draws
     * nothing.
     *
     * @param points the list's points, copied rather than kept
     * @param indices three per triangle, each naming one of these points
     * @param colour multiplied with what is sampled, so white leaves the texture alone
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void triangles(std::span<const Point> points, std::span<const uint32_t> indices, const glm::vec4& colour,
        const resource::TextureHandle& texture);

    /**
     * Triangles sampling a texture, as above, with their own blend mode and dark colour. A list
     * with a dark colour joins only a batch of the same texture and blend that has one too.
     *
     * @param points the list's points, copied rather than kept
     * @param indices three per triangle, each naming one of these points
     * @param paint the list's colour, dark colour and blend mode
     * @param texture the texture to sample. An unset handle samples the renderer's white texture
     **/
    void triangles(std::span<const Point> points, std::span<const uint32_t> indices, const Paint& paint,
        const resource::TextureHandle& texture);

    /**
     * A glyph drawn from its curves over a quad, sharp at any distance and angle. Its corners
     * take the glyph's em corners in the order they are given. A run of glyphs never merges with
     * quads drawn another way.
     **/
    void glyph(const Corners& corners, const Glyph& glyph, const glm::vec4& colour);

    /**
     * An effect drawn from a glyph's distance field over a quad, such as an outline, a shadow
     * or a glow, with quad()'s meaning for the corners and the uv rectangle. A run of fields
     * never merges with quads drawn another way.
     *
     * @param corners the quad's corners in perimeter order, placed through the current transform
     * @param uv0 the field's texture coordinate at the first corner
     * @param uv1 the field's texture coordinate at the third
     * @param colour the effect's colour, whose alpha is multiplied by the effect's coverage
     * @param texture the atlas holding the glyph's distance field
     * @param ramp where the effect is whole and where it is gone, from fieldRamp()
     * @param contrast how much its coverage is strengthened, as text's is
     **/
    void field(const Corners& corners, const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec4& colour,
        const resource::TextureHandle& texture, uint32_t ramp, float contrast = 0.0F);

    /**
     * @return the vertex stream, in the layout the world quad pipeline declares
     **/
    const std::vector<Vertex>& vertices() const noexcept;

    /**
     * @return the vertex stream of pictures with a dark colour, in the layout the two-colour
     *         pipeline declares. A batch whose dark is set indexes into this one
     **/
    const std::vector<DarkVertex>& darkVertices() const noexcept;

    /**
     * @return the index stream every batch indexes into, each into its own vertex stream
     **/
    const std::vector<uint32_t>& indices() const noexcept;

    /**
     * @return the runs the stream is cut into, in the order they are drawn
     **/
    const std::vector<Batch>& batches() const noexcept;

    /**
     * @return whether there is anything to draw
     **/
    bool empty() const noexcept;

 private:
    // two triangles
    static constexpr uint32_t QUAD_INDICES = 6;

    /**
     * Start a batch, or extend the open one when nothing about the draw changes. That is the
     * texture, the bands, whether it is a field, the pipeline and the vertex stream.
     **/
    void open(const resource::TextureHandle& texture, const resource::TextureHandle& bands = resource::TextureHandle(), bool field = false,
        Blend blend = Blend::Normal, bool dark = false);

    /**
     * Add a vertex of text with the current transform and tint applied.
     **/
    void vertex(const Vertex& untransformed);

    /**
     * A picture's colours once the tint is applied, as its vertices carry them.
     **/
    struct Shade final {
        glm::vec4 colour;
        std::optional<glm::vec3> dark;
    };

    /**
     * @return the colours a picture painted so is drawn with under the current tint
     **/
    Shade shade(const Paint& paint) const;

    /**
     * Add a vertex of a picture, placed through the current transform, to the stream its shade
     * goes in.
     **/
    void picture(const glm::vec3& position, const glm::vec2& uv, const Shade& shade);

    /**
     * Index the four vertices starting at first as two triangles, fanned from the first
     * corner so that any convex quad given in perimeter order comes out whole.
     **/
    void fan(uint32_t first);

    /**
     * Where an entry starts in the vertex and index streams.
     **/
    struct Start final {
        std::size_t vertex = 0;
        std::size_t index = 0;
    };

    /**
     * @return where the next entry starts, in the vertex stream of the open batch
     **/
    Start start() const noexcept;

    /**
     * Cut the triangles added since a start to the open clip, putting what the clip keeps in
     * their place. Nothing happens when no clip is open.
     **/
    void cut(const Start& from);

    /**
     * cut() on the vertex stream the open batch indexes.
     **/
    template <typename Stream>
    void cut(const Start& from, std::vector<Stream>* stream);

    TransformStack transforms_;
    animation::rig::PolygonClip clip_;
    glm::mat4 toClip_;  /**< from the world into the clip polygon's plane **/
    glm::vec4 tint_;
    std::vector<Vertex> vertices_;
    std::vector<DarkVertex> darkVertices_;
    std::vector<uint32_t> indices_;
    std::vector<Batch> batches_;
};

};  // namespace v3d::render::realtime::canvas
