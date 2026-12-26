/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/usd/usd/stage.h>

#include <algorithm>
#include <chrono>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

#ifndef _WIN32
#include <dlfcn.h>
#endif

namespace v3d::moya::hydra {

namespace {

using hosted::Host;

BOOST_AUTO_TEST_SUITE(hydra_delegate)

BOOST_AUTO_TEST_CASE(hydra_plugin_is_found_through_plug_test) {
    Host::registerPlugin();
    PXR_NS::HdRendererPluginRegistry & registry = PXR_NS::HdRendererPluginRegistry::GetInstance();
    PXR_NS::HfPluginDescVector plugins;
    registry.GetPluginDescs(&plugins);
    const auto found = std::ranges::find_if(plugins, [](const PXR_NS::HfPluginDesc & plugin) { return plugin.id == Host::pluginId(); });
    BOOST_REQUIRE(found != plugins.end());
    BOOST_TEST(found->displayName == "moya");

    const PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = registry.CreateRenderDelegate(Host::pluginId());
    BOOST_REQUIRE(delegate);
    BOOST_TEST(delegate->GetRendererDisplayName() == "moya");
}

#ifndef _WIN32
// a host holds libmoya too, and one platform binds some of a module's calls to the host's copy when
// the module exports its own, so the module exports none. The name looked for is that of
// v3d::moya::runtimeDirectory(), which the module holds
BOOST_AUTO_TEST_CASE(hydra_plugin_exports_no_symbol_test) {
    Host::registerPlugin();
    const PXR_NS::PlugPluginPtr plugin = PXR_NS::PlugRegistry::GetInstance().GetPluginWithName("hdMoya");
    BOOST_REQUIRE(plugin);
    void * const module = dlopen(plugin->GetPath().c_str(), RTLD_NOW | RTLD_LOCAL);
    BOOST_REQUIRE_MESSAGE(module != nullptr, plugin->GetPath());
    BOOST_TEST(dlsym(module, "_ZN3v3d4moya16runtimeDirectoryEv") == nullptr);
    dlclose(module);
}
#endif

BOOST_AUTO_TEST_CASE(hydra_empty_stage_converges_to_the_background_test) {
    Host host(PXR_NS::UsdStage::CreateInMemory(), 16, 12);
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    // nothing is in front of the camera, so every pixel holds no light and no coverage
    const std::vector<float> values = host.floats();
    BOOST_TEST(std::ranges::all_of(values, [](float value) { return value == 0.0F; }));
    const PXR_NS::VtDictionary stats = host.delegate().GetRenderStats();
    BOOST_TEST(PXR_NS::VtDictionaryGet<double>(stats, "percentDone") == 100.0);
}

BOOST_AUTO_TEST_CASE(hydra_destroying_the_delegate_ends_a_pass_test) {
    const auto started = std::chrono::steady_clock::now();
    {
        Host host(PXR_NS::UsdStage::CreateInMemory(), 4096, 4096);
        host.execute();
        BOOST_TEST(!host.pass().IsConverged());
    }
    // the pass in progress stops before the device's next block of work, long before it would end
    BOOST_TEST((std::chrono::steady_clock::now() - started < std::chrono::seconds(30)));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
