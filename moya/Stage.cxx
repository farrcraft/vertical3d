/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Stage.h"

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/error.h>
#include <pxr/base/tf/errorMark.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/command.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdRender/settings.h>
#include <pxr/usd/usdRender/tokens.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <expected>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

#include "StageHost.h"

namespace v3d::moya {

namespace {

/** hdMoya's renderer plugin, by its type's name, which plugInfo.json gives. **/
const PXR_NS::TfToken & pluginId() {
    static const PXR_NS::TfToken id("v3d::moya::hydra::RendererPlugin");
    return id;
}

/** A stage opened from a file, or why it could not be, with the errors OpenUSD posted. **/
std::expected<PXR_NS::UsdStageRefPtr, v3d::type::Failure> opened(const std::string & file) {
    // OpenUSD says why it could not open a stage by posting errors to the thread, and returns
    // null. The mark collects them for the reason, and clearing it keeps them off stderr
    const PXR_NS::TfErrorMark mark;
    std::vector<std::string> causes;
    try {
        PXR_NS::UsdStageRefPtr stage = PXR_NS::UsdStage::Open(file);
        if (stage != nullptr) {
            return stage;
        }
    } catch (const std::exception & thrown) {
        causes.emplace_back(thrown.what());
    }
    for (const PXR_NS::TfError & error : mark) {
        causes.push_back(error.GetCommentary());
    }
    mark.Clear();
    std::string reason = "could not open " + file + " as USD";
    for (std::size_t index = 0; index < causes.size(); index++) {
        reason += (index == 0 ? ": " : "; ") + causes[index];
    }
    return v3d::type::fail(reason);
}

/** The prim at an absolute path, or an invalid prim when the path names none. **/
PXR_NS::UsdPrim primAt(const PXR_NS::UsdStageRefPtr & stage, const std::string & path) {
    if (!PXR_NS::SdfPath::IsValidPathString(path)) {
        return {};
    }
    const PXR_NS::SdfPath at(path);
    if (!at.IsAbsolutePath() || !at.IsPrimPath()) {
        return {};
    }
    return stage->GetPrimAtPath(at);
}

/**
 * The render settings prim: the one named, then the one the stage's renderSettingsPrimPath names,
 * then the first under /Render. An invalid prim when there is none, or why a prim named is not one.
 **/
std::expected<PXR_NS::UsdPrim, v3d::type::Failure> settingsOf(const PXR_NS::UsdStageRefPtr & stage, const std::string & named) {
    if (!named.empty()) {
        PXR_NS::UsdPrim prim = primAt(stage, named);
        if (!prim.IsA<PXR_NS::UsdRenderSettings>()) {
            return v3d::type::fail("--settings names " + named + ", which is no RenderSettings prim of the stage");
        }
        return prim;
    }
    std::string metadata;
    if (stage->GetMetadata(PXR_NS::UsdRenderTokens->renderSettingsPrimPath, &metadata) && !metadata.empty()) {
        PXR_NS::UsdPrim prim = primAt(stage, metadata);
        if (!prim.IsA<PXR_NS::UsdRenderSettings>()) {
            return v3d::type::fail("the stage's renderSettingsPrimPath names " + metadata + ", which is no RenderSettings prim");
        }
        return prim;
    }
    if (const PXR_NS::UsdPrim render = stage->GetPrimAtPath(PXR_NS::SdfPath("/Render"))) {
        for (const PXR_NS::UsdPrim & prim : PXR_NS::UsdPrimRange(render)) {
            if (prim.IsA<PXR_NS::UsdRenderSettings>()) {
                return prim;
            }
        }
    }
    return PXR_NS::UsdPrim();
}

/**
 * The camera: the one named, then the settings prim's, then the stage's only camera. An invalid
 * prim when the stage has none, or why a camera named is not one, or why none can be chosen.
 **/
std::expected<PXR_NS::UsdPrim, v3d::type::Failure> cameraOf(const PXR_NS::UsdStageRefPtr & stage, const PXR_NS::UsdPrim & settings,
    const std::string & named) {
    if (!named.empty()) {
        PXR_NS::UsdPrim prim = primAt(stage, named);
        if (!prim.IsA<PXR_NS::UsdGeomCamera>()) {
            return v3d::type::fail("--camera names " + named + ", which is no Camera prim of the stage");
        }
        return prim;
    }
    if (settings) {
        PXR_NS::SdfPathVector targets;
        PXR_NS::UsdRenderSettings(settings).GetCameraRel().GetForwardedTargets(&targets);
        if (!targets.empty()) {
            PXR_NS::UsdPrim prim = stage->GetPrimAtPath(targets.front());
            if (!prim.IsA<PXR_NS::UsdGeomCamera>()) {
                return v3d::type::fail("the settings prim " + settings.GetPath().GetString() + " names the camera " + targets.front().GetString() +
                    ", which is no Camera prim");
            }
            return prim;
        }
    }
    std::vector<PXR_NS::UsdPrim> cameras;
    for (const PXR_NS::UsdPrim & prim : stage->Traverse()) {
        if (prim.IsA<PXR_NS::UsdGeomCamera>()) {
            cameras.push_back(prim);
        }
    }
    if (cameras.size() > 1) {
        std::string reason = "the stage has " + std::to_string(cameras.size()) + " cameras and --camera names none of them:";
        for (const PXR_NS::UsdPrim & camera : cameras) {
            reason += " " + camera.GetPath().GetString();
        }
        return v3d::type::fail(reason);
    }
    return cameras.empty() ? PXR_NS::UsdPrim() : cameras.front();
}

/**
 * The resolution a frame renders at: the one named, then the settings prim's at the frame, then
 * the options'. Or why the settings prim's is not a size in pixels.
 **/
std::expected<glm::ivec2, v3d::type::Failure> resolutionOf(const StageRender & render, const PXR_NS::UsdPrim & settings, double frame) {
    if (render.resolution) {
        return *render.resolution;
    }
    if (!settings) {
        const scene::Schema schema = scene::kinds();
        const std::vector<std::int32_t> & fallback = schema.fallback("options", "resolution").integerArray();
        return glm::ivec2 { fallback[0], fallback[1] };
    }
    PXR_NS::GfVec2i resolution;
    PXR_NS::UsdRenderSettings(settings).GetResolutionAttr().Get(&resolution, PXR_NS::UsdTimeCode(frame));
    if (resolution[0] < 1 || resolution[1] < 1) {
        return v3d::type::fail("the settings prim " + settings.GetPath().GetString() + " gives the resolution " + std::to_string(resolution[0]) + " by " +
            std::to_string(resolution[1]) + ", which is no size in pixels");
    }
    return glm::ivec2 { resolution[0], resolution[1] };
}

/** A frame as a file's name holds it: a whole frame in four digits, as 0001, or else as it is. **/
std::string frameNumber(double frame) {
    if (frame == std::trunc(frame)) {
        return std::format("{:04}", std::llround(frame));
    }
    return std::format("{}", frame);
}

/** A file's name with a frame number before its extension: out.exr is out.0001.exr. **/
std::string numbered(const std::string & file, double frame) {
    const std::size_t slash = file.find_last_of("/\\");
    const std::size_t dot = file.find_last_of('.');
    const std::size_t at = dot == std::string::npos || (slash != std::string::npos && dot < slash) ? file.size() : dot;
    return file.substr(0, at) + "." + frameNumber(frame) + file.substr(at);
}

/** A file's name without its directory or last extension. `scenes/shot.usda` is `shot`. **/
std::string stemOf(const std::string & file) {
    const std::size_t slash = file.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? file : file.substr(slash + 1);
    const std::size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

/** A prim chosen, as the progress line names it: `the camera /shot/camera`, or `no camera`. **/
std::string named(const PXR_NS::UsdPrim & prim, const std::string & what) {
    return prim ? "the " + what + " " + prim.GetPath().GetString() : "no " + what;
}

/** A string the delegate's render stats hold, or empty. **/
std::string statOf(PXR_NS::HdRenderDelegate & delegate, const std::string & key) {
    return PXR_NS::VtDictionaryGet<std::string>(delegate.GetRenderStats(), key, PXR_NS::VtDefault = std::string());
}

};  // namespace

bool isStage(const std::string & file) {
    std::string name = file;
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return std::ranges::any_of(std::vector<std::string> { ".usd", ".usda", ".usdc", ".usdz" },
        [&name](const std::string & extension) { return name.ends_with(extension); });
}

int renderStage(const StageRender & render, const boost::shared_ptr<v3d::log::Logger> & logger) {
    const std::expected<PXR_NS::UsdStageRefPtr, v3d::type::Failure> stage = opened(render.file);
    if (!stage) {
        std::cout << "error reading usd file - " << stage.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    const std::expected<PXR_NS::UsdPrim, v3d::type::Failure> settings = settingsOf(*stage, render.settings);
    if (!settings) {
        std::cout << "error reading usd file - " << settings.error().describe() << "\n";
        return EXIT_FAILURE;
    }
    const std::expected<PXR_NS::UsdPrim, v3d::type::Failure> camera = cameraOf(*stage, *settings, render.camera);
    if (!camera) {
        std::cout << "error reading usd file - " << camera.error().describe() << "\n";
        return EXIT_FAILURE;
    }

    const std::string plugins = PXR_NS::TfGetPathName(PXR_NS::ArchGetExecutablePath()) + "hdMoya/";
    PXR_NS::PlugRegistry::GetInstance().RegisterPlugins(plugins);
    // a batch render: no one sees the coarse pictures, so none are made
    PXR_NS::HdRenderSettingsMap batch;
    batch[PXR_NS::TfToken("moya:interactive")] = PXR_NS::VtValue(false);
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = PXR_NS::HdRendererPluginRegistry::GetInstance().CreateRenderDelegate(pluginId(), batch);
    if (!delegate) {
        std::cout << "error loading the render delegate - hdMoya could not be loaded from " << plugins << "\n";
        return EXIT_FAILURE;
    }
    StageHost host(std::move(delegate), *stage);
    host.choose(*settings, *camera);

    if (!render.silent && !render.describe) {
        std::cout << "Rendering scene file: " << render.file << " with " << named(*settings, "settings prim") << " and " << named(*camera, "camera") <<
            "\n" << std::flush;
    }
    const double first = render.frame.value_or((*stage)->GetStartTimeCode());
    std::string failure;
    for (int index = 0; index < render.count; index++) {
        const double frame = first + (render.step * index);
        const std::expected<glm::ivec2, v3d::type::Failure> resolution = resolutionOf(render, *settings, frame);
        if (!resolution) {
            std::cout << "error reading usd file - " << resolution.error().describe() << "\n";
            return EXIT_FAILURE;
        }
        host.sync(frame, *resolution);
        if (render.describe) {
            if (!host.delegate().InvokeCommand(PXR_NS::TfToken("moya:describe"))) {
                std::cout << "error describing the scene - hdMoya describes it only before a render starts" << "\n";
                return EXIT_FAILURE;
            }
            std::cout << statOf(host.delegate(), "moya:scene") << std::flush;
            continue;
        }
        if (render.count > 1 && !render.silent) {
            std::cout << "Rendering frame " << frameNumber(frame) << "\n" << std::flush;
        }
        const std::string fallback = stemOf(render.file) + ".exr";
        PXR_NS::HdCommandArgs files;
        files["file"] = PXR_NS::VtValue(render.output.empty() || render.count == 1 ? render.output : numbered(render.output, frame));
        files["fallback"] = PXR_NS::VtValue(render.count == 1 ? fallback : numbered(fallback, frame));
        host.delegate().InvokeCommand(PXR_NS::TfToken("moya:write"), files);
        const auto started = std::chrono::steady_clock::now();
        host.converge();
        if (const std::string failed = statOf(host.delegate(), "moya:failure"); !failed.empty()) {
            logger->get()->error("frame {} could not be rendered or written - {}", frameNumber(frame), failed);
            failure = failed;
            continue;
        }
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - started;
        logger->get()->info("rendered frame {} at {} by {} pixels in {:.3f} s", frameNumber(frame), resolution->x, resolution->y, took.count());
    }
    if (!failure.empty()) {
        std::cout << "error rendering the stage - " << failure << "\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

};  // namespace v3d::moya
