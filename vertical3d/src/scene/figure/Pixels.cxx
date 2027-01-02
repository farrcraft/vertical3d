/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pixels.h"

#include <api/image/Crop.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <string>

#include "Pictures.h"
#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::figure {

/**
 **/
std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> pixelsOf(const Scene& scene, std::int64_t part, const Pictures::Locate& locate) {
    const boost::shared_ptr<const image::File> file = scene.imageOf(part);
    if (!file) {
        return v3d::type::fail("the image it shows is not in the scene");
    }
    const Source::Image shown = Source::Image::of(*file, part);
    const std::string path = locate ? locate(shown.path) : shown.path;
    const v3d::image::Decoded image = v3d::image::Factory().read(path);
    if (!image) {
        return v3d::type::fail("the image " + path + " cannot be read: " + image.error().describe());
    }
    const glm::vec2 size((*image)->width(), (*image)->height());
    const glm::uvec2 low(glm::round(shown.min * size));
    const glm::uvec2 high(glm::round(shown.max * size));
    boost::shared_ptr<v3d::image::Image> cut = v3d::image::crop(**image, low.x, low.y, high.x - low.x, high.y - low.y);
    if (!cut) {
        return v3d::type::fail("the image " + path + " is too small to have the part shown");
    }
    return cut;
}

};  // namespace v3d::editor::scene::figure
