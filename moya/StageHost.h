/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/pxr.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <memory>
#include <optional>
#include <string>

namespace v3d::moya {

/**
 * A Hydra host of a render delegate over one stage, as moya renders a USD file. It holds the
 * delegate, a render index over the stage's scene index under its scene globals, and one render
 * pass, which binds no buffer.
 **/
class StageHost final {
 public:
    /** How a frame is framed, and the policy that conforms the camera's aperture to the frame. **/
    struct Framing {
        PXR_NS::CameraUtilFraming framing;
        std::optional<PXR_NS::CameraUtilConformWindowPolicy> policy;
    };

    StageHost(PXR_NS::HdPluginRenderDelegateUniqueHandle delegate, const PXR_NS::UsdStageRefPtr & stage);

    StageHost(const StageHost &) = delete;
    StageHost & operator=(const StageHost &) = delete;
    StageHost(StageHost &&) = delete;
    StageHost & operator=(StageHost &&) = delete;

    /** Tears down as a host does: the pass, the index and its scene indices, then the delegate. **/
    ~StageHost();

    /**
     * Gives the delegate the settings prim and the camera, through the scene globals. An invalid
     * prim gives nothing.
     **/
    void choose(const PXR_NS::UsdPrim & settings, const PXR_NS::UsdPrim & camera);

    /** Moves the stage to a frame, gives the pass its framing, and syncs the index. **/
    void sync(double frame, const Framing & framing);

    /**
     * Asks the delegate to describe the scene, and executes the pass once, which frames the options
     * and describes the scene in place of rendering it. Whether the delegate described it.
     **/
    bool describe();

    /**
     * Asks the delegate to write the hit view to a file, and executes the pass once, which frames
     * the options and traces the hit view in place of rendering. Whether the delegate traced it.
     **/
    bool hits(const std::string & file);

    /** Executes the pass until it converges, as a host that waits for a batch render does. **/
    void converge();

    PXR_NS::HdRenderDelegate & delegate();

 private:
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate_;
    std::unique_ptr<PXR_NS::HdRenderIndex> index_;
    PXR_NS::UsdImagingSceneIndexRefPtr stage_;
    PXR_NS::HdsiSceneGlobalsSceneIndexRefPtr globals_;
    PXR_NS::HdRenderPassSharedPtr pass_;
    PXR_NS::HdRenderPassStateSharedPtr state_;
};

};  // namespace v3d::moya
