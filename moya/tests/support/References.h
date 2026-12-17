/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

/**
 * The reference scenes, each a RIB file in a directory of data/ with its committed render beside
 * it, and the cases that hold a device's renders of them to those renders. The committed renders
 * are the CPU's, by a spectral build. Each case runs on the device it is given, so that every
 * device is held to the same pictures.
 **/
namespace v3d::moya::tracing::references {

/**
 * The directory of data/ that holds a scene's files, named for the scene's group: its name up to
 * the first hyphen, so that caustics-ball is in data/caustics. The directory's scenes/ holds the
 * scene's committed description and hit view.
 **/
std::string directoryOf(const std::string & name);

/** A scene's file in its directory of data/, by the scene's name and an extension such as .rib. **/
std::string fileOf(const std::string & name, const std::string & extension);

/**
 * Every scene file of data/ with an extension, in order of their paths. A scene file is one in the
 * directory of its group, so a file a scene reads, such as blender/scene.usda, is not one.
 **/
std::vector<boost::filesystem::path> scenesWith(const std::string & extension);

/**
 * A RIB file of data/ read through the scene client and rendered on a device. A change, when one is
 * given, is made to the scene before it renders. Trails, when given, are filled.
 **/
film::Snapshot rendered(device::Device & on, const std::string & name, const std::function<void(scene::Scene &)> & change = {}, integrate::Trails * trails = nullptr);

/**
 * A RIB file of data/ rendered as rendered() renders it, with checkpoints, and what the last
 * checkpoint holds once the render ends.
 **/
film::State checkpointed(device::Device & on, const std::string & name, const integrate::Checkpoints & checkpoints,
    const std::function<void(scene::Scene &)> & change = {});

/** A change that sets one of the scene's options to a value. **/
std::function<void(scene::Scene &)> option(const std::string & name, const scene::Value & value);

/**
 * An RGB build carries no wavelengths, so its pictures are not the committed ones, and it compiles
 * none of what compares with them.
 **/
#ifndef MOYA_RGB

/**
 * How many standard errors a pixel may lie from its committed render. The same samples are drawn
 * on every run of a device, so a pixel lies far less than an error away unless the light changed.
 * The bound leaves room for a ray that rounding between compilers, or a GPU's hardware test of a
 * triangle, takes to the other side of an edge.
 **/
inline constexpr float kAllowed = 5.0F;

/**
 * A change to volumes-glass.rib that marks its glass and its liquid as casters, and turns manifold
 * walks on when walks is true. It moves the camera low beside the ball, looking back at the floor
 * under it, where the distant light's caustic falls.
 **/
std::function<void(scene::Scene &)> glassFromBeside(bool walks);

/**
 * The scenes made for the path tracer, its guiding, its caustics, its materials and its volumes,
 * and those written for RI's own surfaces and lights. A committed render holds the beauty and each
 * pixel's standard error.
 **/
const std::vector<std::string> & pathScenes();

/**
 * The scenes made for compositing: channels of the first hit by every combine, light path
 * expressions, light groups, Cryptomatte, deep output, and a denoiser's features. A committed
 * render holds every float of the film, each pixel's deep samples flattened with their count, and
 * each Cryptomatte layer's manifest.
 **/
const std::vector<std::string> & compositingScenes();

/**
 * The scenes a device is known to render other than as committed, each with the reason. A listed
 * scene still renders, and fails its case if it no longer differs, so that no entry outlives the
 * difference it names.
 **/
using Known = std::map<std::string, std::string>;

/**
 * Each path scene renders on the device as committed: every pixel, and the picture's mean, within
 * kAllowed standard errors. A scene with no committed render, or one that differs, leaves what it
 * rendered in data_out/: as the file to commit on the CPU, and named for the device on any other.
 **/
void pathsAsCommitted(device::Device & device, const Known & known = {});

/** Each of the scenes given renders on the device as committed, as a path scene does. **/
void pathsAsCommitted(device::Device & device, const std::vector<std::string> & scenes, const Known & known = {});

/**
 * Where a render lies further than kAllowed standard errors from a path scene's committed render,
 * at a pixel or in the picture's mean, or empty.
 **/
std::string pathDiffers(const film::Snapshot & picture, const film::Snapshot & reference);

/** Writes a render to data_out/ under a name, as the EXR to commit and a PNG to look at. **/
void keepPaths(const std::string & name, const film::Snapshot & picture);

/**
 * Each compositing scene renders on the device as committed. Its beauty and every channel lie
 * within kAllowed of the beauty's errors, and each Cryptomatte ID and manifest is exact. Each
 * pixel's deep samples match by their count exactly, and by their flattened picture within the
 * errors. A scene that differs leaves what it rendered in data_out/, as pathsAsCommitted() does.
 **/
void compositingAsCommitted(device::Device & device, const Known & known = {});

/** A path scene's committed render, as a snapshot of the beauty and its errors. **/
film::Snapshot committed(const std::string & name);

/**
 * An EXR file's beauty and errors, as committed() reads them. A file with no channel named error,
 * as moya writes its beauty, reads as a picture of no error.
 **/
film::Snapshot pictureIn(const std::string & path);

/**
 * How many standard errors a render lies from a path scene's committed one: the further of its
 * furthest pixel and of its mean luminance over the whole picture. A change too small to show in
 * any one noisy pixel still moves the mean, whose error is far smaller.
 **/
float apart(const film::Snapshot & picture, const film::Snapshot & reference);

/** Where a render of a compositing scene first differs from its committed render, or empty. **/
std::string compositingDiffers(const std::string & name, const film::Snapshot & snapshot);

/**
 * Where a render of a compositing scene first differs from another render of it, or empty, by the
 * bounds compositingAsCommitted() holds a render to. The other render's errors give the bounds. A
 * render that holds deep samples for fewer pixels than the other differs.
 **/
std::string compositingDiffers(const film::Snapshot & snapshot, const film::Snapshot & reference);

#endif

};  // namespace v3d::moya::tracing::references
