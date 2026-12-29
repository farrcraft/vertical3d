/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pictures.h"

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>

#include <optional>
#include <string>
#include <vector>

#include "Paint.h"

namespace v3d::editor::scene::figure {

/**
 **/
Pictures::Pictures(const Locate& locate) :
    locate_(locate) {
}

/**
 **/
const std::optional<Paint::Picture>& Pictures::of(const std::string& path) {
    const auto [found, added] = pictures_.try_emplace(path);
    if (added) {
        const std::string file = locate_ ? locate_(path) : path;
        if (const v3d::image::Decoded image = v3d::image::Factory().read(file)) {
            found->second = Paint::Picture{ .file = file, .premultiplied = (*image)->alpha() == v3d::image::Image::Alpha::Premultiplied };
        } else {
            faults_.push_back("the image " + file + " cannot be read, so what shows it is plain: " + image.error().describe());
        }
    }
    return found->second;
}

/**
 **/
const std::vector<std::string>& Pictures::faults() const noexcept {
    return faults_;
}

};  // namespace v3d::editor::scene::figure
