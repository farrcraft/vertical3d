/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/channel/Raw.h>

#include <string_view>

namespace v3d::moya::channel {

const Raw * rawNamed(std::string_view name) {
    for (const Raw & raw : kRaws) {
        if (raw.name == name) {
            return &raw;
        }
    }
    return nullptr;
}

};  // namespace v3d::moya::channel
