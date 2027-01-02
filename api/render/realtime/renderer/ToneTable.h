/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/renderer/Services.h>
#include <api/render/realtime/resource/Handle.h>

namespace v3d::render::realtime::renderer {

/**
 * The tone table, which a float scene is shown through: the light a screen gives off for a
 * scene's light, both in linear Rec. 709. It is moya's own display transform, so a scene looks
 * the same in both renderers.
 *
 * The table is a 3D image of half floats that the device fills with the transform's shader. It
 * takes 16 MB of the device's memory and a pipeline to fill, so nothing is made until the first
 * texture() call. A context holds one, and every Grade of the context reads it.
 **/
class ToneTable final {
 public:
    /**
     * Nothing is made on the device here.
     *
     * @param services what the table is made on. Their own tone table is not read
     **/
    explicit ToneTable(const Services& services);

    ToneTable(const ToneTable&) = delete;
    ToneTable& operator=(const ToneTable&) = delete;

    /**
     * The table, filled by the first call. The fill is submitted ahead of the frame being built
     * and is not waited for. A fill that throws leaves nothing behind, and the next call tries
     * again.
     *
     * @return the 3D texture, read through a sampler that filters between its entries. It lives
     *         as long as the context, so a reader does not release it
     * @throw std::runtime_error if the table or the pipeline that fills it cannot be made
     **/
    resource::TextureHandle texture();

 private:
    /**
     * Draw the table's slices into a flat picture and copy them into a 3D image. A device may
     * refuse to draw into a slice of a 3D image, and every device can do this.
     **/
    resource::TextureHandle fill() const;

    Services services_;
    resource::TextureHandle texture_;  /**< unset until the table is filled **/
};

};  // namespace v3d::render::realtime::renderer
