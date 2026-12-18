/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/rendererCreateArgsSchema.h>
#include <pxr/imaging/hd/rendererPlugin.h>
#include <pxr/pxr.h>

#include <string>

namespace v3d::moya::hydra {

/**
 * hdMoya's renderer plugin, which Plug finds through the plugInfo.json beside the module. Hosts
 * name it by its type, `v3d::moya::hydra::RendererPlugin`, and show it as `moya`. It makes one
 * RenderDelegate for each render.
 *
 * **plugInfo.json may place moya's run-time files.** The `runtime` path under the `moya` key
 * of the plugin's `Info` is relative to the plugin's directory. moya loads its CPU libraries,
 * its GPU libraries and MaterialX's standard libraries from there, in place of the executable's
 * directory. A host that loads the module from a directory of its own, as Blender does, carries
 * them there.
 **/
class RendererPlugin final : public PXR_NS::HdRendererPlugin {
 public:
    RendererPlugin();
    ~RendererPlugin() override = default;

    RendererPlugin(const RendererPlugin &) = delete;
    RendererPlugin & operator=(const RendererPlugin &) = delete;
    RendererPlugin(RendererPlugin &&) = delete;
    RendererPlugin & operator=(RendererPlugin &&) = delete;

    PXR_NS::HdRenderDelegate * CreateRenderDelegate() override;
    PXR_NS::HdRenderDelegate * CreateRenderDelegate(const PXR_NS::HdRenderSettingsMap & settingsMap) override;
    void DeleteRenderDelegate(PXR_NS::HdRenderDelegate * renderDelegate) override;

    /** Always: moya renders on the CPU wherever it loads. **/
    bool IsSupported(const PXR_NS::HdRendererCreateArgsSchema & rendererCreateArgs, std::string * reasonWhyNot) const override;
};

};  // namespace v3d::moya::hydra
