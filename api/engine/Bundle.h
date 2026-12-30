/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>

namespace v3d::engine {

/**
 * The manifest of the Vulkan driver a macOS app bundle carries, relative to the bundle's
 * resources. It is in the directory of them that Vulkan's loader searches. The install rules
 * write it there.
 **/
inline constexpr const char* BUNDLED_DRIVER = "vulkan/icd.d/libkosmickrisp_icd.json";

/**
 * The resources directory of the macOS app bundle an executable is in, with a trailing separator.
 * An app in a bundle reads its shipped files from there, since a bundle keeps no data beside its
 * executables.
 *
 * It is read from the path alone: an executable in Contents/MacOS has its resources in
 * Contents/Resources.
 *
 * @param executable the executable's path, with every link in it followed
 * @return the directory, or an empty string for an executable that is not in a bundle
 **/
std::string bundleResources(const std::string& executable);

/**
 * The directory an app's executables are in, from the one its shipped files are in. They are the
 * same directory, but in a macOS app bundle, whose files are in Contents/Resources and whose
 * executables are in Contents/MacOS. An app finds another program it ships with there.
 *
 * @param resources the directory the app reads its shipped files from, ending in a separator
 * @return the directory, ending in a separator
 **/
std::string programsPath(const std::string& resources);

/**
 * Have Vulkan's loader use the driver the app carries, when the app carries one, and no other
 * driver on the machine.
 *
 * The loader looks in the app's bundle by itself only when macOS can say which bundle the process
 * belongs to. For an app started through a link from outside the bundle, it may not. This names
 * the driver to the loader through the process's environment instead. Call it before the loader
 * makes an instance, and before the process starts a thread.
 *
 * An environment that already names the drivers, in VK_DRIVER_FILES or VK_ICD_FILENAMES, is left
 * as it is.
 *
 * @param resources the directory the app reads its shipped files from, ending in a separator
 * @return whether the loader was given the app's driver, or why the environment could not be set
 **/
[[nodiscard]] std::expected<bool, v3d::type::Failure> useBundledDriver(const std::string& resources);

};  // namespace v3d::engine
