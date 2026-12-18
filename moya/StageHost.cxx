/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "StageHost.h"

#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/command.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/repr.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/imaging/hd/task.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <chrono>
#include <string>
#include <thread>
#include <utility>

namespace v3d::moya {

namespace {

/** How long a host waits between two looks at whether the pass has converged. **/
constexpr std::chrono::milliseconds kPoll { 10 };

};  // namespace

StageHost::StageHost(PXR_NS::HdPluginRenderDelegateUniqueHandle delegate, const PXR_NS::UsdStageRefPtr & stage) : delegate_(std::move(delegate)) {
    index_.reset(PXR_NS::HdRenderIndex::New(delegate_.Get(), {}));
    stage_ = PXR_NS::UsdImagingSceneIndex::New(nullptr, {});
    stage_->SetStage(stage);
    globals_ = PXR_NS::HdsiSceneGlobalsSceneIndex::New(stage_);
    // velocities are per second, which the stage's time codes per second make per frame
    globals_->SetTimeCodesPerSecond(stage->GetTimeCodesPerSecond());
    index_->InsertSceneIndex(globals_, PXR_NS::SdfPath::AbsoluteRootPath());
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks) - OpenUSD never frees its tokens
    const PXR_NS::HdRprimCollection collection(PXR_NS::HdTokens->geometry, PXR_NS::HdReprSelector(PXR_NS::HdReprTokens->hull));
    pass_ = delegate_->CreateRenderPass(index_.get(), collection);
    state_ = delegate_->CreateRenderPassState();
}

StageHost::~StageHost() {
    pass_.reset();
    state_.reset();
    index_.reset();
    globals_.Reset();
    stage_.Reset();
}

void StageHost::choose(const PXR_NS::UsdPrim & settings, const PXR_NS::UsdPrim & camera) {
    if (settings) {
        globals_->SetActiveRenderSettingsPrimPath(settings.GetPath());
    }
    if (camera) {
        globals_->SetPrimaryCameraPrimPath(camera.GetPath());
    }
}

void StageHost::sync(double frame, const Framing & framing) {
    stage_->SetTime(PXR_NS::UsdTimeCode(frame));
    globals_->SetCurrentFrame(frame);
    state_->SetFraming(framing.framing);
    state_->SetOverrideWindowPolicy(framing.policy);
    // a host with no tasks enqueues its pass's collection itself, before the index syncs
    pass_->Sync();
    PXR_NS::HdTaskSharedPtrVector tasks;
    PXR_NS::HdTaskContext context;
    index_->SyncAll(&tasks, &context);
}

bool StageHost::describe() {
    if (!delegate_->InvokeCommand(PXR_NS::TfToken("moya:describe"))) {
        return false;
    }
    pass_->Execute(state_, {});
    return true;
}

bool StageHost::hits(const std::string & file) {
    PXR_NS::HdCommandArgs args;
    args[PXR_NS::TfToken("file")] = PXR_NS::VtValue(file);
    if (!delegate_->InvokeCommand(PXR_NS::TfToken("moya:hits"), args)) {
        return false;
    }
    pass_->Execute(state_, {});
    return true;
}

void StageHost::converge() {
    pass_->Execute(state_, {});
    while (!pass_->IsConverged()) {
        std::this_thread::sleep_for(kPoll);
        pass_->Execute(state_, {});
    }
}

PXR_NS::HdRenderDelegate & StageHost::delegate() {
    return *delegate_.Get();
}

};  // namespace v3d::moya
