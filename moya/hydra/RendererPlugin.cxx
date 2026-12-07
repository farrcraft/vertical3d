/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RendererPlugin.h"

#include <moya/libmoya/Executable.h>
#include <pxr/base/js/value.h>
#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/type.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/rendererCreateArgsSchema.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>

#include <string>

#include "RenderDelegate.h"

#include <boost/filesystem/path.hpp>

namespace v3d::moya::hydra {

RendererPlugin::RendererPlugin() {
    const PXR_NS::PlugPluginPtr plugin = PXR_NS::PlugRegistry::GetInstance().GetPluginForType(PXR_NS::TfType::Find<RendererPlugin>());
    if (!plugin) {
        return;
    }
    const PXR_NS::JsObject info = plugin->GetMetadata();
    const auto moya = info.find("moya");
    if (moya == info.end() || !moya->second.IsObject()) {
        return;
    }
    const PXR_NS::JsObject & ours = moya->second.GetJsObject();
    const auto runtime = ours.find("runtime");
    if (runtime != ours.end() && runtime->second.IsString()) {
        placeRuntime(boost::filesystem::path(plugin->GetResourcePath()) / runtime->second.GetString());
    }
}

PXR_NS::HdRenderDelegate * RendererPlugin::CreateRenderDelegate() {
    return new RenderDelegate({});
}

PXR_NS::HdRenderDelegate * RendererPlugin::CreateRenderDelegate(const PXR_NS::HdRenderSettingsMap & settingsMap) {
    return new RenderDelegate(settingsMap);
}

void RendererPlugin::DeleteRenderDelegate(PXR_NS::HdRenderDelegate * renderDelegate) {
    delete renderDelegate;
}

bool RendererPlugin::IsSupported(const PXR_NS::HdRendererCreateArgsSchema & /*rendererCreateArgs*/, std::string * /*reasonWhyNot*/) const {
    return true;
}

};  // namespace v3d::moya::hydra

// Plug defines the plugin's type when it loads the module, which registers it here.
PXR_NAMESPACE_OPEN_SCOPE
TF_REGISTRY_FUNCTION(TfType) {
    HdRendererPluginRegistry::Define<v3d::moya::hydra::RendererPlugin>();
}
PXR_NAMESPACE_CLOSE_SCOPE
