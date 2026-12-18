/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/integrate/Built.h>

#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/pxr.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <cstdint>
#include <memory>
#include <string>

namespace v3d::moya::bench {

/**
 * A Hydra host of hdMoya over one stage, as moya.exe is one, that sees each picture the delegate
 * makes. It holds a render index over the stage's scene index under its scene globals, at frame
 * 0, and one render pass that frames a square of pixels. The globals name the stage's settings
 * prim, when it has one. One 8-bit buffer is bound to the beauty, which every picture the delegate
 * makes is written to, the coarse ones too.
 **/
class Host final {
 public:
    /**
     * hdMoya, loaded through Plug from hdMoya/ beside the executable, with its settings left as
     * they are, so its render is interactive.
     *
     * @throws std::runtime_error when the delegate cannot be loaded
     **/
    static PXR_NS::HdPluginRenderDelegateUniqueHandle loaded();

    /** A host of the delegate over the stage, framing side by side pixels, that has not synced. **/
    Host(PXR_NS::HdPluginRenderDelegateUniqueHandle delegate, const PXR_NS::UsdStageRefPtr & stage, std::uint32_t side);

    Host(const Host &) = delete;
    Host & operator=(const Host &) = delete;
    Host(Host &&) = delete;
    Host & operator=(Host &&) = delete;

    /**
     * Tears down as a host does: the pass, the index and its scene indices, the buffer, then the
     * delegate.
     **/
    ~Host();

    /** Applies the stage's edits, and syncs the pass and the index. **/
    void sync();

    /** Executes the pass once, which starts the render or lets it go on. **/
    void execute();

    /** Fills the buffer with bytes no picture leaves in every pixel. **/
    void blank();

    /** Whether a picture has been written to the buffer since it was blanked. **/
    bool shown();

    /** Whether the pass has converged. **/
    bool converged() const;

    /** Why the render failed, as the render stats say, or empty. **/
    std::string failure() const;

    /** The device the render runs on, as the render stats name it, or empty before it runs. **/
    std::string device() const;

    /** What the render's last build rebuilt, as the render stats count it, with no times. **/
    integrate::Built built() const;

 private:
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate_;
    std::unique_ptr<PXR_NS::HdRenderIndex> index_;
    PXR_NS::UsdImagingSceneIndexRefPtr stage_;
    PXR_NS::HdsiSceneGlobalsSceneIndexRefPtr globals_;
    PXR_NS::HdRenderPassSharedPtr pass_;
    PXR_NS::HdRenderPassStateSharedPtr state_;
    PXR_NS::HdRenderBuffer * buffer_ { nullptr };
};

};  // namespace v3d::moya::bench
