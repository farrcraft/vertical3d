/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Loader.h>

/**
 * The loaders for JSON documents and text files.
 **/
namespace v3d::asset::loader {
/**
 * Reads a file as a JSON object and gives a kind::Json. A file that cannot be read, or that
 * holds anything but an object, gives the reason instead.
 **/
class Json final : public Loader {
 public:
    /**
     **/
    Json(const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     **/
    [[nodiscard]] Loaded load(std::string_view name) override;
};
};  // namespace v3d::asset::loader
