/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Paint.h"

namespace v3d::editor::scene::figure {

/**
 * The image files the figures of one export show, each read once.
 *
 * A file is read for whether its colours are multiplied by its alpha, and its pixels are not kept.
 **/
class Pictures final {
 public:
    /**
     * Gives the whole path of an image file, from the path the scene names it by.
     **/
    using Locate = std::function<std::string(const std::string& path)>;

    /**
     * @param locate where the files are. Without it each path is whole, or from the working
     *        directory
     **/
    explicit Pictures(const Locate& locate = {});

    /**
     * An image as a render reads it, or nothing for a file that cannot be read.
     *
     * @param path the file as the scene names it
     **/
    const std::optional<Paint::Picture>& of(const std::string& path);

    /**
     * Each file asked for that cannot be read, as a sentence that names it.
     **/
    const std::vector<std::string>& faults() const noexcept;

 private:
    Locate locate_;
    std::map<std::string, std::optional<Paint::Picture>> pictures_;     /**< by the path the scene names **/
    std::vector<std::string> faults_;
};

};  // namespace v3d::editor::scene::figure
