/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <OpenImageIO/typedesc.h>

namespace v3d::image::production::internal {

/** OpenImageIO's name for a channel type. **/
inline OIIO::TypeDesc typeDescOf(Image::ChannelType type) {
    switch (type) {
    case Image::ChannelType::Integer8:
        return OIIO::TypeUInt8;
    case Image::ChannelType::Integer16:
        return OIIO::TypeUInt16;
    case Image::ChannelType::Half:
        return OIIO::TypeHalf;
    case Image::ChannelType::Float:
        break;
    }
    return OIIO::TypeFloat;
}

};  // namespace v3d::image::production::internal
