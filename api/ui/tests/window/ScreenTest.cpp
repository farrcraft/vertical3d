/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/tests/window/Windowed.h>
#include <api/ui/paint/TextRenderer.h>
#include <api/ui/shell/Screen.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <boost/weak_ptr.hpp>

namespace {

/**
 * A screen's text renderer kept past the renderer's shutdown, as an app's panels keep it, does
 * not keep the device. The device holds the window's surface, which has to go before the window
 * and SDL do.
 **/
BOOST_AUTO_TEST_CASE(a_kept_text_renderer_lets_the_device_go_test) {
    const v3d::test::Windowed windowed;
    const boost::weak_ptr<v3d::render::realtime::vulkan::device::Device> device = windowed.renderer->context()->device();
    boost::shared_ptr<v3d::ui::paint::TextRenderer> kept;
    {
        // the shared data's faces, so the text renderer makes real pages on the device
        const boost::shared_ptr<v3d::asset::Manager> fonts = boost::make_shared<v3d::asset::Manager>("data", windowed.logger);
        const v3d::ui::shell::Screen screen(windowed.renderer.get(), fonts, windowed.logger, v3d::ui::shell::Screen::Options());
        kept = screen.text();
    }
    windowed.renderer->shutdown();
    BOOST_TEST(device.expired());
}

};  // namespace
