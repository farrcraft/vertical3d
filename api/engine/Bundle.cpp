/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bundle.h"

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <expected>
#include <format>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::engine {

/**
 **/
std::string bundleResources(const std::string& executable) {
    const boost::filesystem::path programs = boost::filesystem::path(executable).parent_path();
    const boost::filesystem::path contents = programs.parent_path();
    if (programs.filename() != "MacOS" || contents.filename() != "Contents") {
        return std::string();
    }
    return (contents / "Resources").generic_string() + "/";
}

/**
 **/
std::string programsPath(const std::string& resources) {
    // the path ends in a separator, so its parent is the directory itself
    const boost::filesystem::path directory = boost::filesystem::path(resources).parent_path();
    const boost::filesystem::path contents = directory.parent_path();
    if (directory.filename() != "Resources" || contents.filename() != "Contents") {
        return resources;
    }
    return (contents / "MacOS").generic_string() + "/";
}

/**
 **/
std::expected<bool, v3d::type::Failure> useBundledDriver(const std::string& resources) {
    const std::string manifest = resources + BUNDLED_DRIVER;
    if (!SDL_GetPathInfo(manifest.c_str(), nullptr)) {
        return false;
    }
    if (SDL_getenv_unsafe("VK_DRIVER_FILES") != nullptr || SDL_getenv_unsafe("VK_ICD_FILENAMES") != nullptr) {
        return false;
    }
    // the loader reads the process's environment, and SDL's other functions change a copy of it
    if (SDL_setenv_unsafe("VK_DRIVER_FILES", manifest.c_str(), 1) != 0) {
        return v3d::type::fail(std::format("The Vulkan driver {} cannot be named to the loader", manifest));
    }
    const v3d::log::Logger logger;
    logger.get()->info("Vulkan draws with the app's own driver, {}", manifest);
    return true;
}

};  // namespace v3d::engine
