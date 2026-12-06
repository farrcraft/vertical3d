/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSourceLocator.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/sceneIndexObserver.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <cstdint>
#include <mutex>
#include <vector>

namespace v3d::moya::hydra {

/**
 * Gathers the notices of the scene index it observes, in the order they arrive, until the
 * delegate takes them. A rename arrives as the removal and the addition it amounts to. A notice
 * may arrive on any thread.
 **/
class Observer final : public PXR_NS::HdSceneIndexObserver {
 public:
    /** One change to the scene index: a prim added, a subtree removed, or a prim dirtied. **/
    struct Notice {
        enum class Op : std::uint8_t {
            Added,
            Removed,
            Dirtied,
        };

        Op op { Op::Added };
        PXR_NS::SdfPath path;
        /** The type of a prim added. **/
        PXR_NS::TfToken type;
        /** The data of a prim dirtied. **/
        PXR_NS::HdDataSourceLocatorSet locators;
    };

    void PrimsAdded(const PXR_NS::HdSceneIndexBase & sender, const AddedPrimEntries & entries) override;
    void PrimsRemoved(const PXR_NS::HdSceneIndexBase & sender, const RemovedPrimEntries & entries) override;
    void PrimsDirtied(const PXR_NS::HdSceneIndexBase & sender, const DirtiedPrimEntries & entries) override;
    void PrimsRenamed(const PXR_NS::HdSceneIndexBase & sender, const RenamedPrimEntries & entries) override;

    /** The notices gathered since the last take, which it forgets. **/
    std::vector<Notice> take();

 private:
    std::mutex mutex_;
    std::vector<Notice> gathered_;
};

};  // namespace v3d::moya::hydra
