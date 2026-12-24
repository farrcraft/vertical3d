/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Transform.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::hydra {

/**
 * A render buffer the render's thread fills with a channel of the film.
 *
 * **Rows run from the bottom.** Its first row is the picture's bottom row, as Hydra's hosts read
 * a buffer.
 *
 * **What a pixel holds depends on the format.** A float buffer holds the film's values with no
 * view applied. An 8-bit buffer holds the beauty through the colour configuration's default
 * display and view, as a PNG output does, with its alpha scaled to 0 to 255. A 32-bit integer
 * buffer holds a channel's values rounded, as an ID is. A buffer of another format is left as it
 * was allocated.
 *
 * **Map() holds the buffer's lock until Unmap().** The render's thread writes under the same lock,
 * so a host never reads half a picture, and Resolve() has nothing to do.
 **/
class RenderBuffer final : public PXR_NS::HdRenderBuffer {
 public:
    /**
     * How a camera's view depth becomes Hydra's clip-space depth, from 0 at its near plane to 1
     * at its far one, as an OpenGL projection of its clipping distances gives it.
     **/
    struct Clip {
        bool perspective { true };
        // the clipping distances, named as RI names them, since Windows defines near and far
        float hither { 0.0F };
        float yon { 1.0F };

        /** The clip-space depth of a view depth, from 0 to 1, or 1 for a depth not finite. **/
        float operator()(float depth) const;
    };

    explicit RenderBuffer(const PXR_NS::SdfPath & id);
    ~RenderBuffer() override;

    RenderBuffer(const RenderBuffer &) = delete;
    RenderBuffer & operator=(const RenderBuffer &) = delete;
    RenderBuffer(RenderBuffer &&) = delete;
    RenderBuffer & operator=(RenderBuffer &&) = delete;

    /**
     * Allocates a buffer of zeroes. Only two dimensions are taken, and a buffer is never
     * multisampled.
     *
     * @return whether the dimensions and the format make a buffer
     **/
    bool Allocate(const PXR_NS::GfVec3i & dimensions, PXR_NS::HdFormat format, bool multiSampled) override;

    unsigned int GetWidth() const override;
    unsigned int GetHeight() const override;
    unsigned int GetDepth() const override;
    PXR_NS::HdFormat GetFormat() const override;
    bool IsMultiSampled() const override;

    /** Locks the buffer until Unmap(), and gives its first byte. **/
    void * Map() override;
    void Unmap() override;
    bool IsMapped() const override;

    /** Nothing: the render's thread writes each pixel as a host reads it. **/
    void Resolve() override;

    bool IsConverged() const override;

    /** Says whether the render that fills the buffer has ended. **/
    void converge(bool converged);

    /**
     * Writes the film's beauty, its top left pixel at the buffer's top left. A float buffer takes
     * its values, and an 8-bit buffer the bytes the display gives.
     *
     * @param linear the conversion a float buffer's red, green and blue take out of ACEScg, or
     *        null to keep them in ACEScg
     * @param colour false to leave an 8-bit buffer's colour as it is, as a denoised picture left it
     **/
    void beauty(const film::Snapshot & snapshot, const v3d::colour::Transform & display, const v3d::colour::Transform * linear = nullptr, bool colour = true);

    /**
     * Writes one of the film's channels, its top left pixel at the buffer's top left, as many of
     * its components as the buffer holds. A component the channel does not hold is zero. A snapshot
     * that holds no channel of the name, or an 8-bit buffer, is left as it is.
     *
     * @param clip how a depth becomes clip-space depth, or nothing to write the values as they are
     **/
    void channel(const film::Snapshot & snapshot, const std::string & name, const std::optional<Clip> & clip);

    /** Writes a picture's denoised colour into an 8-bit buffer, and leaves any other as it was. **/
    void denoised(const integrate::Picture & picture);

    /**
     * Writes a coarse picture's colour into an 8-bit buffer, and leaves its alpha and any other
     * buffer as they were, since a coarse picture holds no alpha.
     **/
    void coarse(const integrate::Picture & picture);

 protected:
    void _Deallocate() override;  // NOLINT(bugprone-reserved-identifier) - Hydra names the method

 private:
    /** The bytes of one pixel's component, or zero for a format the buffer does not write. **/
    std::size_t componentSize() const;

    /** Writes 8-bit colour, row by row from the top left, into an 8-bit buffer. **/
    void showColour(const std::vector<std::uint8_t> & rgb, const glm::uvec2 & resolution);

    /** The offset of a pixel's first byte, for a pixel counted from the top left. **/
    std::size_t at(const glm::uvec2 & pixel) const;

    // held by Map() until Unmap(), and by each write of the render's thread
    std::mutex mutex_;
    std::atomic<int> mapped_ { 0 };
    std::atomic<bool> converged_ { false };

    std::uint32_t width_ { 0 };
    std::uint32_t height_ { 0 };
    PXR_NS::HdFormat format_ { PXR_NS::HdFormatInvalid };
    std::vector<std::uint8_t> data_;
};

};  // namespace v3d::moya::hydra
