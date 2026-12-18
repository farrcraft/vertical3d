/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Observer.h"

#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/sceneIndexObserver.h>

#include <mutex>
#include <utility>
#include <vector>

namespace v3d::moya::hydra {

void Observer::PrimsAdded(const PXR_NS::HdSceneIndexBase & /*sender*/, const AddedPrimEntries & entries) {
    const std::scoped_lock lock(mutex_);
    for (const AddedPrimEntry & entry : entries) {
        gathered_.push_back(Notice { .op = Notice::Op::Added, .path = entry.primPath, .type = entry.primType });
    }
}

void Observer::PrimsRemoved(const PXR_NS::HdSceneIndexBase & /*sender*/, const RemovedPrimEntries & entries) {
    const std::scoped_lock lock(mutex_);
    for (const RemovedPrimEntry & entry : entries) {
        gathered_.push_back(Notice { .op = Notice::Op::Removed, .path = entry.primPath });
    }
}

void Observer::PrimsDirtied(const PXR_NS::HdSceneIndexBase & /*sender*/, const DirtiedPrimEntries & entries) {
    const std::scoped_lock lock(mutex_);
    for (const DirtiedPrimEntry & entry : entries) {
        gathered_.push_back(Notice { .op = Notice::Op::Dirtied, .path = entry.primPath, .locators = entry.dirtyLocators });
    }
}

void Observer::PrimsRenamed(const PXR_NS::HdSceneIndexBase & sender, const RenamedPrimEntries & entries) {
    RemovedPrimEntries removed;
    AddedPrimEntries added;
    ConvertPrimsRenamedToRemovedAndAdded(sender, entries, &removed, &added);
    PrimsRemoved(sender, removed);
    PrimsAdded(sender, added);
}

std::vector<Observer::Notice> Observer::take() {
    const std::scoped_lock lock(mutex_);
    return std::exchange(gathered_, {});
}

};  // namespace v3d::moya::hydra
