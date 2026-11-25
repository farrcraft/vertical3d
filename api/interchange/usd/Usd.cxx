/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Usd.h"

#include <api/interchange/Imported.h>
#include <api/interchange/usd/internal/Reader.h>
#include <api/type/Failure.h>
#include <pxr/base/tf/error.h>
#include <pxr/base/tf/errorMark.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>

#include <cstddef>
#include <exception>
#include <string>
#include <vector>

namespace v3d::interchange::usd {

Read read(const std::string& path) {
    // OpenUSD says why it could not open a stage by posting errors to the thread, and returns
    // null. The mark collects them for the reason, and clearing it keeps them off stderr
    const pxr::TfErrorMark mark;
    std::vector<std::string> causes;
    try {
        const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
        if (stage != nullptr) {
            return internal::Reader(stage).read();
        }
    } catch (const std::exception& thrown) {
        causes.emplace_back(thrown.what());
    }
    for (const pxr::TfError& error : mark) {
        causes.push_back(error.GetCommentary());
    }
    mark.Clear();
    std::string reason = "could not open " + path + " as USD";
    for (std::size_t index = 0; index < causes.size(); index++) {
        reason += (index == 0 ? ": " : "; ") + causes[index];
    }
    return v3d::type::fail(reason);
}

};  // namespace v3d::interchange::usd
