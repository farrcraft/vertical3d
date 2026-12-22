/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/command.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/resourceRegistry.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Observer.h"
#include "Renderer.h"
#include "Walk.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra {

/**
 * moya as a Hydra render delegate: one retained scene, and one session that renders it.
 *
 * **It reads the scene index, not Hydra 1.0's prims.** It observes the terminal scene index, and
 * makes no Rprims. Update() takes the notices gathered since the last, turns them into edits of
 * the scene, and commits them as one batch. Its only Bprim is the render buffer, and Hydra 1.0 is
 * kept for the render pass, its buffers and the renderer's settings. Its Sprims read nothing for
 * the scene. Hydra's own camera lets a host's task name the camera a pass looks through, and a
 * geometry subset's keeps the render index from looking for its mesh among the Rprims.
 *
 * **Its session renders on a thread of its own**, which a render pass starts and the delegate's
 * destruction ends, before the scene it reads is released.
 *
 * **Settings are compared by value**, so an unchanged setting edits nothing. The settings that
 * changed since the last Update() take effect there.
 *
 * **The options' `device` names the device**, unless the setting `moya:device` names one. A GPU
 * that does not open renders on the CPU, and the render stats say so.
 *
 * **It pauses, resumes, stops and restarts.** A restart starts the film again with a new version of
 * the scene, which keeps every structure the session built.
 **/
class RenderDelegate final : public PXR_NS::HdRenderDelegate {
 public:
    explicit RenderDelegate(const PXR_NS::HdRenderSettingsMap & settings);
    ~RenderDelegate() override;

    RenderDelegate(const RenderDelegate &) = delete;
    RenderDelegate & operator=(const RenderDelegate &) = delete;
    RenderDelegate(RenderDelegate &&) = delete;
    RenderDelegate & operator=(RenderDelegate &&) = delete;

    /**
     * The setting `moya:interactive`: whether coarse pictures come first after each edit, which is
     * true unless a host that renders a batch turns it off. The film's bytes are the same either
     * way.
     **/
    static const PXR_NS::TfToken & interactive();

    /**
     * The setting `moya:denoise`: whether the beauty is written denoised beside it, whatever the
     * settings prim says, as moya.exe's `--denoise` asks. False unless a host turns it on.
     **/
    static const PXR_NS::TfToken & denoise();

    /**
     * The setting `moya:samples`: the samples each pixel takes, whatever the settings prim says,
     * as the options' `samples` count them. 0, the default, leaves the options' samples.
     **/
    static const PXR_NS::TfToken & samples();

    /**
     * The setting `moya:bufferSpace`: the linear colour space a float buffer's beauty is written
     * in, by its Color Interop Forum ID, such as `lin_rec709_scene`, or its name in the colour
     * configuration. Empty, the default, leaves it in ACEScg, the film's. A host whose pictures
     * are in another space, as Blender's working space is, names that space.
     **/
    static const PXR_NS::TfToken & bufferSpace();

    /**
     * The setting `moya:materialSpace`: the colour space a material's colour that names none is
     * in, by its Color Interop Forum ID or its name. Empty, the default, leaves such a colour in
     * moya's working space. A host that gives its materials' colours in its own space without
     * naming it, as Blender's Hydra export does, names that space.
     **/
    static const PXR_NS::TfToken & materialSpace();

    /**
     * The setting `moya:device`: `cpu` or `gpu`, the device that renders whatever the options
     * say, as moya.exe's `--device` asks. Empty, the default, leaves the options' device.
     **/
    static const PXR_NS::TfToken & device();

    /**
     * The setting `moya:gpu`: the GPU that renders what asks for the GPU, as
     * device::gpuNamed() reads it, in place of the machine's choice. Empty by default.
     **/
    static const PXR_NS::TfToken & gpu();

    /**
     * The settings `moya:checkpoint`, `moya:checkpointInterval` and `moya:resume`: the checkpoint
     * the render writes after each pass, the least seconds between two, and whether the render
     * continues from it, as moya.exe's `--checkpoint`, `--checkpoint-interval` and `--resume`
     * ask. No checkpoint is written by default.
     **/
    static const PXR_NS::TfToken & checkpoint();
    static const PXR_NS::TfToken & checkpointInterval();
    static const PXR_NS::TfToken & resume();

    /**
     * The command `moya:write`, which writes the scene's outputs once the version holds every
     * sample, through the writer a RIB render uses. Its argument `file` names the file the first
     * output is written to in place of the scene's own, and `fallback` the file a scene with no
     * output writes to. The pass has not converged until they are written, and the render stats'
     * `moya:failure` says why one could not be.
     **/
    static const PXR_NS::TfToken & write();

    /**
     * The command `moya:describe`, which describes the scene, as scene::describe() writes it, in
     * the render stats' `moya:scene`. The next pass frames the options and describes the scene in
     * place of starting the render. It fails once a pass has started the render, whose thread alone
     * reads the scene from then on.
     **/
    static const PXR_NS::TfToken & describe();

    /**
     * The command `moya:hits`, which writes the scene's hit view to the EXR file its argument
     * `file` names, as moya.exe's `--hits` does. The next pass frames the options and traces the
     * hit view in place of starting the render. It fails once a pass has started the render, and
     * the render stats' `moya:failure` says why a hit view could not be written.
     **/
    static const PXR_NS::TfToken & hits();

    const PXR_NS::TfTokenVector & GetSupportedRprimTypes() const override;
    const PXR_NS::TfTokenVector & GetSupportedSprimTypes() const override;
    const PXR_NS::TfTokenVector & GetSupportedBprimTypes() const override;
    PXR_NS::HdResourceRegistrySharedPtr GetResourceRegistry() const override;

    PXR_NS::HdRenderSettingDescriptorList GetRenderSettingDescriptors() const override;
    /** `moya`, the namespace of the settings prim's settings the delegate reads. **/
    PXR_NS::TfTokenVector GetRenderSettingsNamespaces() const override;
    /**
     * percentDone, as a double from 0 to 100. `moya:failure`, when the render failed or an output
     * could not be written, says why. `moya:scene` holds the description `moya:describe` last made.
     * `moya:device` names the device the render runs on, and `moya:unopened` says why the GPU
     * asked for did not open. `moya:built` says what the last build rebuilt, as
     * integrate::Built's counts and flags of the same names. `moya:withoutOsl` names, as an array
     * of strings, each material whose OSL the device does not run, when there is one.
     **/
    PXR_NS::VtDictionary GetRenderStats() const override;
    /**
     * The beauty, as `color`, in four floats. `depth` and `cameraDepth` in a float, cleared to 1
     * and to 0. `primId` and `elementId` in a 32-bit integer cleared to -1. An expression's light
     * or a primvar in three floats, and a raw value in its own floats. No other AOV is written.
     **/
    PXR_NS::HdAovDescriptor GetDefaultAovDescriptor(const PXR_NS::TfToken & name) const override;

    bool IsPauseSupported() const override;
    bool IsPaused() const override;
    bool Pause() override;
    bool Resume() override;
    bool IsStopSupported() const override;
    bool IsStopped() const override;
    bool Stop(bool blocking) override;
    bool Restart() override;

    PXR_NS::HdCommandDescriptors GetCommandDescriptors() const override;
    bool InvokeCommand(const PXR_NS::TfToken & command, const PXR_NS::HdCommandArgs & args) override;

    PXR_NS::HdRenderPassSharedPtr CreateRenderPass(PXR_NS::HdRenderIndex * index, const PXR_NS::HdRprimCollection & collection) override;

    PXR_NS::HdInstancer * CreateInstancer(PXR_NS::HdSceneDelegate * delegate, const PXR_NS::SdfPath & id) override;
    void DestroyInstancer(PXR_NS::HdInstancer * instancer) override;
    PXR_NS::HdRprim * CreateRprim(const PXR_NS::TfToken & typeId, const PXR_NS::SdfPath & rprimId) override;
    void DestroyRprim(PXR_NS::HdRprim * rPrim) override;
    PXR_NS::HdSprim * CreateSprim(const PXR_NS::TfToken & typeId, const PXR_NS::SdfPath & sprimId) override;
    PXR_NS::HdSprim * CreateFallbackSprim(const PXR_NS::TfToken & typeId) override;
    void DestroySprim(PXR_NS::HdSprim * sprim) override;
    PXR_NS::HdBprim * CreateBprim(const PXR_NS::TfToken & typeId, const PXR_NS::SdfPath & bprimId) override;
    PXR_NS::HdBprim * CreateFallbackBprim(const PXR_NS::TfToken & typeId) override;
    void DestroyBprim(PXR_NS::HdBprim * bprim) override;

    /** Nothing: Update() commits the scene's edits. **/
    void CommitResources(PXR_NS::HdChangeTracker * tracker) override;

    /**
     * Observes the terminal scene index through four of OpenUSD's scene indices. The render
     * settings filter gives each settings prim its unioned sampling interval. The light linking
     * scene index gives each light the categories of its light and shadow links, and each
     * geometry prim and instancer the categories it is in. The implicit surface scene index makes
     * cubes, capsules and planes meshes, and turns each cone and cylinder to lie along z. Spheres,
     * cones and cylinders stay prims of their own, for moya's quadrics. The velocity motion scene
     * index moves points and a point instancer's instances by their velocities over the shutter.
     **/
    void SetTerminalSceneIndex(const PXR_NS::HdSceneIndexBaseRefPtr & terminalSceneIndex) override;

    /** Turns the notices and settings gathered since the last into one batch, and commits it. **/
    void Update() override;

    /** Gives the options and the cameras a pass's framing, and commits them when it changed. **/
    void frame(const Walk::Framing & framing);

    /** Makes the channels the AOVs a pass binds read, and commits them when they changed. **/
    void bind(const std::vector<Products::Bound> & aovs);

    /** The name of the channel a bound AOV reads, or empty for one that reads none. **/
    std::string read(const std::string & aov) const;

    /**
     * Describes the scene, when moya:describe asked for it since the last pass, and the render has
     * not started. Whether it did, in which case the pass starts no render.
     **/
    bool described();

    /**
     * Writes the hit view, when moya:hits asked for it since the last pass, and the render has not
     * started. Whether it did, in which case the pass starts no render.
     **/
    bool traced();

    /** The renderer a pass starts and binds its buffers to. **/
    Renderer & renderer();

 private:
    /** Takes the settings that changed since the last. Whether they edited the scene. **/
    bool settled();

    /** A setting's string, from a string, a token or an asset's path, or empty. **/
    std::string stringOf(const PXR_NS::TfToken & key) const;

    boost::shared_ptr<v3d::log::Logger> logger_;
    scene::Scene scene_ { scene::kinds() };
    Walk walk_;
    // the settings' version Update() last took
    unsigned int settings_ { 0 };
    // the description moya:describe last made, which the render stats give, and whether the next
    // pass makes one
    std::string description_;
    bool describing_ { false };
    // the file moya:hits asked for since the last pass, or empty, and why the last could not be
    // written
    std::string tracing_;
    std::string untraced_;
    // the settings the last warning named, so that a setting that names nothing is logged once
    std::string unnamed_;

    Observer observer_;
    // the scene index the walk reads: the terminal one, filtered
    PXR_NS::HdSceneIndexBaseRefPtr terminal_;
    PXR_NS::HdResourceRegistrySharedPtr registry_;

    // declared last, so that its thread ends before anything it reads is released
    Renderer renderer_;
};

};  // namespace v3d::moya::hydra
