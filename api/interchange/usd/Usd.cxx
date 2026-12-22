/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Usd.h"

#include <api/interchange/Imported.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/Reader.h>
#include <api/interchange/usd/internal/Writer.h>
#include <api/type/Failure.h>
#include <pxr/base/tf/error.h>
#include <pxr/base/tf/errorMark.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdUtils/usdzPackage.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <exception>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::interchange::usd {

namespace {

/**
 * Why a stage could not be opened or written, with what OpenUSD threw and posted. Clearing the
 * mark keeps what OpenUSD posted off stderr.
 **/
std::string reasonOf(const std::string& failed, const pxr::TfErrorMark& mark, const std::vector<std::string>& thrown) {
    std::vector<std::string> causes = thrown;
    for (const pxr::TfError& error : mark) {
        causes.push_back(error.GetCommentary());
    }
    mark.Clear();
    std::string reason = failed;
    for (std::size_t index = 0; index < causes.size(); index++) {
        reason += (index == 0 ? ": " : "; ") + causes[index];
    }
    return reason;
}

/**
 * A path beside the package for the layer it packages, which no other write names, so the
 * layer OpenUSD holds open from one write is never taken for the next.
 **/
boost::filesystem::path layerFor(const boost::filesystem::path& package) {
    boost::filesystem::path layer = package;
    layer.replace_extension(boost::filesystem::unique_path(".%%%%-%%%%-%%%%.usdc"));
    return layer;
}

};  // namespace

Read read(const std::string& path, const boost::filesystem::path& materialx) {
    // OpenUSD says why it could not open a stage by posting errors to the thread, and returns
    // null. The mark collects them for the reason
    const pxr::TfErrorMark mark;
    std::vector<std::string> thrown;
    try {
        const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
        if (stage != nullptr) {
            return internal::Reader(stage).read(materialx);
        }
    } catch (const std::exception& exception) {
        thrown.emplace_back(exception.what());
    }
    return v3d::type::fail(reasonOf("could not open " + path + " as USD", mark, thrown));
}

std::expected<std::vector<std::string>, v3d::type::Failure> write(const Scene& scene, const std::string& path, double metresPerUnit) {
    std::string extension = boost::filesystem::path(path).extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    if (extension != ".usda" && extension != ".usdc" && extension != ".usd" && extension != ".usdz") {
        return v3d::type::fail("cannot write " + path + " as USD: its extension is none of .usda, .usdc, .usd and .usdz");
    }
    if (!(metresPerUnit > 0.0)) {
        return v3d::type::fail("cannot write " + path + " as USD: a unit of length must be more than nothing");
    }
    const pxr::TfErrorMark mark;
    std::vector<std::string> thrown;
    try {
        internal::Writer writer(scene, metresPerUnit);
        const pxr::UsdStageRefPtr stage = writer.run();
        bool written = false;
        if (extension == ".usdz") {
            const boost::filesystem::path layer = layerFor(path);
            const std::string first = boost::filesystem::path(path).stem().string() + ".usdc";
            written = stage->GetRootLayer()->Export(layer.string()) &&
                pxr::UsdUtilsCreateNewUsdzPackage(pxr::SdfAssetPath(layer.string()), path, first);
            boost::system::error_code ignored;
            boost::filesystem::remove(layer, ignored);
        } else {
            written = stage->GetRootLayer()->Export(path);
        }
        if (written && mark.IsClean()) {
            return writer.notes();
        }
    } catch (const std::exception& error) {
        thrown.emplace_back(error.what());
    }
    return v3d::type::fail(reasonOf("could not write " + path + " as USD", mark, thrown));
}

};  // namespace v3d::interchange::usd
