/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/material/Composition.h>
#include <api/type/Failure.h>

#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::interchange::usd::internal {

/**
 * The image files a stage names, in a folder beside it.
 *
 * Each is first put in a folder of its own beside that one, and finish() moves them all into place.
 * An image the folder already holds can therefore be one the scene's textures read.
 **/
class Textures final {
 public:
    /** What an image's file name holds where it is a set of tiles. **/
    static constexpr std::string_view TILES = "<UDIM>";

    /**
     * @param folder the folder beside the stage
     * @param packaged whether the stage goes in a .usdz, which holds only some kinds of image
     **/
    Textures(const Scene& scene, const MaterialTools& tools, boost::filesystem::path folder, bool packaged);
    ~Textures();
    Textures(const Textures&) = delete;
    Textures& operator=(const Textures&) = delete;

    /**
     * Put an image in the folder, with every tile of a set of them.
     *
     * One of a kind a .usdz does not hold is made a PNG in a stage that goes in one, and space is
     * then the one it is in.
     *
     * @param file a file, or the name of an image within the scene
     * @return the path the stage names it by. A file that cannot be read is named where it is,
     *         with a note
     **/
    std::string place(const std::string& file, std::string* space);

    /**
     * Put an image the tools compose in the folder. Each texture of it names its file as the scene
     * does.
     *
     * @param name what the image is named after
     * @return the path the stage names it by, or nothing when it cannot be made, with a note
     **/
    std::optional<std::string> compose(v3d::material::Composition composition, const std::string& name);

    /** Whether the tools can make an image of a file. No image is made of a set of tiles. **/
    bool composes(const std::string& file) const;

    /** Whether USD's own tools read a file's kind of image: a PNG, a JPEG or an OpenEXR. **/
    static bool common(const std::string& file);

    /** Move every image into the folder, which is made when there is one. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> finish();

    const std::vector<std::string>& notes() const noexcept;

 private:
    /** The path a stage names an image of the folder by. **/
    std::string pathOf(const std::string& name) const;

    /** A name in the folder that no image has, on a file system that does not tell cases apart. **/
    std::string nameFor(const std::string& wanted);

    /** The path the stage names an image by, put in the folder as it is. **/
    std::string asItIs(const std::string& file);

    /** Copy a file, or each tile of a set, under a name made from its own. **/
    std::optional<std::string> copied(const std::string& file);
    std::optional<std::string> written(const std::string& name, std::string_view bytes);

    /** The file on disk that holds an image, for one within the scene too. **/
    std::string onDisk(const std::string& file);

    const Scene& scene_;
    const MaterialTools& tools_;
    const boost::filesystem::path folder_;
    const boost::filesystem::path staged_;
    const bool packaged_;
    std::map<std::string, std::string> placed_;
    std::map<std::tuple<std::string, std::string>, std::string> converted_;
    std::vector<std::pair<v3d::material::Composition, std::string>> composed_;
    std::set<std::string> taken_;
    std::vector<std::string> notes_;
};

};  // namespace v3d::interchange::usd::internal
