/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Images.h"

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <optional>
#include <set>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::view::figure {

/**
 **/
Images::Images(const Locate& locate, const Report& report) :
    locate_(locate),
    report_(report) {
}

/**
 **/
const Images::Held& Images::of(const std::string& path) {
    const boost::filesystem::path whole = locate_(path);
    const auto [found, made] = files_.try_emplace(whole);
    if (made) {
        found->second.seen = stampOf(whole);
        read(whole, &found->second);
    }
    return found->second.held;
}

/**
 **/
std::optional<scene::figure::Paint::Picture> Images::picture(const std::string& path) {
    const Held& held = of(path);
    if (!held.pixels) {
        return std::nullopt;
    }
    return scene::figure::Paint::Picture{ .file = locate_(path).generic_string(), .premultiplied = held.pixels->alpha() == v3d::image::Image::Alpha::Premultiplied };
}

/**
 **/
void Images::refresh(const scene::Images& named) {
    std::set<boost::filesystem::path> kept;
    for (const boost::shared_ptr<const scene::image::File>& each : named) {
        kept.insert(locate_(each->path));
        for (const scene::image::Part& part : each->parts) {
            if (part.layer) {
                kept.insert(locate_(part.layer->image));
            }
        }
    }
    std::erase_if(files_, [&kept](const auto& each) { return !kept.contains(each.first); });
    for (auto& [path, file] : files_) {
        const Stamp now = stampOf(path);
        const bool settled = now == file.seen;
        file.seen = now;
        if (settled && now != file.read) {
            read(path, &file);
        }
    }
    watch(named);
}

/**
 **/
void Images::watch(const scene::Images& named) {
    std::set<boost::filesystem::path> kept;
    for (const boost::shared_ptr<const scene::image::File>& each : named) {
        const bool layered = std::ranges::any_of(each->parts, [](const scene::image::Part& part) { return part.layer.has_value(); });
        if (!layered) {
            continue;
        }
        const boost::filesystem::path path = locate_(each->path);
        const Stamp now = stampOf(path);
        kept.insert(path);
        const auto [found, made] = painted_.try_emplace(path, Painted{ .known = now, .seen = now });
        Painted& file = found->second;
        const bool settled = now == file.seen;
        file.seen = now;
        if (settled && now.written && now != file.known) {
            file.known = now;
            report_("The painted file " + path.filename().string() + " has changed on disk. Run image::read_again to show the change.");
        }
    }
    std::erase_if(painted_, [&kept](const auto& each) { return !kept.contains(each.first); });
}

/**
 **/
Images::Stamp Images::stampOf(const boost::filesystem::path& file) {
    boost::system::error_code error;
    const std::time_t written = boost::filesystem::last_write_time(file, error);
    if (error) {
        return {};
    }
    const std::uintmax_t size = boost::filesystem::file_size(file, error);
    return error ? Stamp{} : Stamp{ .written = written, .size = size };
}

/**
 **/
void Images::read(const boost::filesystem::path& path, File* file) {
    file->read = file->seen;
    reads_++;
    file->held.revision = reads_;
    const v3d::image::Decoded image = v3d::image::Factory().read(path.string());
    if (image) {
        file->held.pixels = *image;
        return;
    }
    if (!file->seen.written) {
        file->held.pixels.reset();
    }
    report_("the image " + path.generic_string() + " cannot be drawn: " + image.error().describe());
}

};  // namespace v3d::editor::view::figure
