/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/vt/dictionary.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/usd/usd/stage.h>

#include <algorithm>
#include <chrono>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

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
