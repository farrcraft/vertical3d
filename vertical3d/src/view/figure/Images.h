/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <ctime>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

/**
 * The pixels of the image files a scene's figures show, each read once and read again when its file
 * changes.
 *
 * They are read as a game reads them, and keep the mark that says whether their colours are
 * multiplied by their alpha. A file that is missing or cannot be read has no pixels, and is
 * reported once.
 **/
class Images final {
 public:
    /**
     * Finds the file a scene names by a path, as a whole path.
     **/
    using Locate = std::function<boost::filesystem::path(const std::string& path)>;

    /**
     * Told of each file that cannot be drawn, and why.
     **/
    using Report = std::function<void(const std::string& message)>;

    /**
     * What a file holds.
     **/
    struct Held final {
        boost::shared_ptr<v3d::image::Image> pixels;    /**< null for a file that cannot be read **/
        std::uint64_t revision = 0;                     /**< another each time a file is read, and no two files share one **/
    };

    Images(const Locate& locate, const Report& report);

    /**
     * @param path an image file as the scene names it. It is read the first time it is asked for
     **/
    const Held& of(const std::string& path);

    /**
     * An image file as a render reads it.
     *
     * @param path as of() takes it
     * @return its whole path, or nothing for a file that has no pixels
     **/
    std::optional<scene::figure::Paint::Picture> picture(const std::string& path);

    /**
     * Look at every file again, and let go of those the scene no longer names.
     *
     * A file is read again once two looks in a row find it alike and unlike what was read. One
     * that a program is still writing is therefore left until it is whole. While a changed file
     * cannot be read, what it held before is kept. A file that has gone has no pixels.
     *
     * The painted file of a record with layers is not read, because a command brings its layers to
     * the figures. A change to one is reported once it settles.
     **/
    void refresh(const scene::Images& named);

 private:
    /**
     * What tells one version of a file from another. Neither is there for a missing file.
     **/
    struct Stamp final {
        std::optional<std::time_t> written{};
        std::uintmax_t size = 0;

        bool operator==(const Stamp& other) const = default;
    };

    /**
     * A file, what was read of it, the version read and the version last seen.
     **/
    struct File final {
        Held held;
        Stamp read;
        Stamp seen;
    };

    /**
     * The versions of a painted file that was last reported, or first seen, and last seen.
     **/
    struct Painted final {
        Stamp known;
        Stamp seen;
    };

    /**
     * Report each painted file that changed since the last look.
     **/
    void watch(const scene::Images& named);

    static Stamp stampOf(const boost::filesystem::path& file);

    /**
     * Read a file whose version is in seen.
     **/
    void read(const boost::filesystem::path& path, File* file);

    Locate locate_;
    Report report_;
    std::uint64_t reads_ = 0;
    std::map<boost::filesystem::path, File> files_;     /**< by whole path, so a project moved elsewhere finds its own **/
    std::map<boost::filesystem::path, Painted> painted_;    /**< the painted files, by whole path **/
};

};  // namespace v3d::editor::view::figure
