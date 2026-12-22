/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "ChangedGlb.h"

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace fixtures {

using Change = std::function<void(boost::json::object&)>;

/**
 * Load a file as an asset of one kind, with every media loader registered.
 **/
template <typename T>
std::expected<boost::shared_ptr<T>, v3d::type::Failure> loadFrom(const std::string& root, const char* name) {
    const auto logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets(root, logger);
    v3d::asset::media::registerLoaders(assets, logger);
    return assets.load<T>(name);
}

/**
 * Load a fixture with its JSON changed.
 **/
template <typename T>
std::expected<boost::shared_ptr<T>, v3d::type::Failure> loadChanged(const char* name, const Change& change) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_gltf_%%%%%%%%");
    writeChanged(name, directory, change);
    const auto loaded = loadFrom<T>(directory.string(), CHANGED);
    boost::filesystem::remove_all(directory);
    return loaded;
}

/**
 * Check that a changed fixture is refused, and that the reason says why.
 **/
template <typename T>
void refused(const char* name, const std::string& says, const Change& change) {
    const auto loaded = loadChanged<T>(name, change);
    BOOST_REQUIRE_MESSAGE(!loaded.has_value(), "the file loaded, and should have been refused for: " << says);
    const std::string& said = loaded.error().reason;
    BOOST_TEST_MESSAGE(said);
    BOOST_TEST(said.find(says) != std::string::npos, "the refusal \"" << said << "\" does not say \"" << says << "\"");
}

/** What V3D_rig holds on the file, a node or an animation, made if it is not there. **/
inline boost::json::object& extensionOf(boost::json::object& holder) {
    if (!holder.contains("extensions")) {
        holder["extensions"] = boost::json::object();
    }
    boost::json::object& extensions = holder["extensions"].as_object();
    if (!extensions.contains("V3D_rig")) {
        extensions["V3D_rig"] = boost::json::object();
    }
    return extensions["V3D_rig"].as_object();
}

inline boost::json::object& animationOf(boost::json::object& document, std::size_t index) {
    return document["animations"].as_array()[index].as_object();
}

};  // namespace fixtures
