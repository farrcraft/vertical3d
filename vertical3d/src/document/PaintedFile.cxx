/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PaintedFile.h"

#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/Read.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layers.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::document {

/**
 **/
std::expected<PaintedFile, v3d::type::Failure> PaintedFile::read(const boost::filesystem::path& file) {
    const std::expected<v3d::image::production::layer::Painting, v3d::type::Failure> painting = v3d::image::production::layer::read(file.string());
    if (!painting) {
        return std::unexpected(painting.error());
    }
    PaintedFile made{ .size = painting->size };
    made.layers = scene::exchange::painted::layersOf(*painting, &made.notes);
    if (made.layers.empty()) {
        std::string why = file.filename().string() + " has no layer with pixels that is not ignored";
        for (const std::string& note : made.notes) {
            why.append(". ").append(note);
        }
        return v3d::type::fail(why);
    }
    return made;
}

};  // namespace v3d::editor::document
