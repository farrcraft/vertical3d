/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/retainedSceneIndex.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/**
 * The harness the delegate's suite drives hdMoya with: a host that holds a render index over a
 * stage, and the readers of the scene the delegate describes.
 **/
namespace v3d::moya::hydra::hosted {

/** The byte a buffer added beside the beauty is filled with, which no render writes. **/
inline constexpr int kUnwritten = 0x7F;

/**
 * A host of the delegate, as an application with no hdx tasks drives one. It holds a render index
 * over a stage's scene index under its scene globals, a render pass, and one buffer bound to the
 * beauty.
 **/
class Host {
 public:
    Host(const PXR_NS::UsdStageRefPtr & stage, int width, int height);

    Host(const Host &) = delete;
    Host & operator=(const Host &) = delete;
    Host(Host &&) = delete;
    Host & operator=(Host &&) = delete;

    /** Tears down as a host does: the pass, the index, the buffers and then the delegate. **/
    ~Host();

    /** The renderer plugin's id, which is its type's name. **/
    static const PXR_NS::TfToken & pluginId();

    /** Registers hdMoya, copied into hdMoya/ beside the suite, with Plug. **/
    static void registerPlugin();

    /**
     * Binds a buffer of a format to an AOV beside the beauty, the size of the beauty's, filled
     * with bytes of a value no render writes.
     **/
    PXR_NS::HdRenderBuffer * add(const std::string & aov, PXR_NS::HdFormat format);

    /** The values of a buffer of one component each, read through Map(). **/
    template <typename Value>
    static std::vector<Value> valuesOf(PXR_NS::HdRenderBuffer * buffer) {
        std::vector<Value> values(static_cast<std::size_t>(buffer->GetWidth()) * buffer->GetHeight() * PXR_NS::HdGetComponentCount(buffer->GetFormat()));
        std::memcpy(values.data(), buffer->Map(), values.size() * sizeof(Value));
        buffer->Unmap();
        return values;
    }

    /** Sets one of the delegate's settings, as a host does. **/
    void setting(const std::string & name, const PXR_NS::VtValue & value);

    /** Names the active settings prim and the primary camera, unless empty, in the globals. **/
    void choose(const std::string & settings, const std::string & camera);

    /** Moves the stage and the scene globals to a frame. **/
    void at(double frame);

    /** The camera the pass looks through, as a host's task gives it, once the stage is synced. **/
    void look(const std::string & camera);

    /** A scene index of prims given as data sources, beside the stage's, made at its first use. **/
    PXR_NS::HdRetainedSceneIndex & retained();

    /** The framing the pass gives, and the policy it conforms a camera with. **/
    void frame(const PXR_NS::CameraUtilFraming & framing, const std::optional<PXR_NS::CameraUtilConformWindowPolicy> & policy = std::nullopt);

    /**
     * The scene the delegate made, as scene::describe() writes it: the stage's edits applied and the
     * index synced, then described by the next pass in place of a render.
     **/
    std::string describe();

    /** What was added to the log, v3d.log in the working directory, since the host was made. **/
    std::string logged() const;

    /** Applies the stage's edits, syncs and executes the pass once, as a host's frame does. **/
    void execute();

    /** Executes until the pass converges, or a minute has passed. **/
    bool converge();

    /** The buffer's floats, read through Map(). **/
    std::vector<float> floats();

    /** Fills the buffer with a value no render writes, so a test sees what the render wrote. **/
    void fill(float value);

    PXR_NS::HdRenderDelegate & delegate();

    PXR_NS::HdRenderPass & pass();

 private:
    // the bytes the log held before the delegate was made
    std::uintmax_t logFrom_ { 0 };
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate_;
    std::unique_ptr<PXR_NS::HdRenderIndex> index_;
    PXR_NS::UsdImagingSceneIndexRefPtr scene_;
    PXR_NS::HdsiSceneGlobalsSceneIndexRefPtr globals_;
    PXR_NS::HdRetainedSceneIndexRefPtr retained_;
    PXR_NS::HdRenderBuffer * buffer_ { nullptr };
    std::vector<PXR_NS::HdRenderBuffer *> added_;
    PXR_NS::HdRenderPassSharedPtr pass_;
    PXR_NS::HdRenderPassStateSharedPtr state_;
};

/** A stage made from a layer's text. **/
PXR_NS::UsdStageRefPtr stageOf(const std::string & text);

/** One object of a description: its line and its parameters' lines, or empty when it has none. **/
std::string objectIn(const std::string & description, const std::string & object);

/** A parameter's line in an object of a description, as the description writes it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, then its line
void holds(const std::string & description, const std::string & object, const std::string & line);

};  // namespace v3d::moya::hydra::hosted
