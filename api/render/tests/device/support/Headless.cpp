/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/tests/device/support/Headless.h>

#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/reader/Png.h>
#include <api/log/Logger.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Instance.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/memory/Allocator.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <exception>
#include <expected>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::test {

/**
 **/
bool deviceAvailable() {
    try {
        const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
        // no windowing extensions: the probe tests whether anything can draw, not whether
        // anything can present
        const boost::shared_ptr<render::realtime::vulkan::device::Instance> instance =
            boost::make_shared<render::realtime::vulkan::device::Instance>(logger, std::vector<const char*>());
        const render::realtime::vulkan::device::Device device(logger, instance);
        return device.handle() != VK_NULL_HANDLE;
    } catch (const std::exception& error) {
        // write to the console, not the logger, which writes to a file. A machine with no GPU
        // and one whose loader found no driver both reach here, and the message tells them
        // apart
        std::cerr << "no device to draw with: " << error.what() << "\n";
        return false;
    }
}

/**
 **/
Headless::Headless(VkFormat colour, uint32_t width, uint32_t height,
    render::realtime::vulkan::memory::Allocator::Kind allocations) {
    // a captured frame is written to data_out, beside the executable, and the directory has to
    // exist first
    boost::filesystem::create_directory("data_out");

    logger = boost::make_shared<v3d::log::Logger>();
    instance = boost::make_shared<render::realtime::vulkan::device::Instance>(logger, std::vector<const char*>());
    device = boost::make_shared<render::realtime::vulkan::device::Device>(logger, instance, nullptr, allocations);
    context = boost::make_shared<render::realtime::DeviceContext>(logger, device, colour, VkExtent2D{width, height});
}

/**
 **/
Headless::~Headless() {
    // the context waits as it goes, but a case that threw may have left a submission running
    if (context) {
        context->ring()->waitIdleNoThrow();
    }
    // silent() runs while the case's objects still exist, so it cannot see an error from
    // destroying them. The case has destroyed its own by now, and the context and the device go
    // here, so their errors are counted too
    context.reset();
    device.reset();
    if (instance && instance->errors() > 0) {
        BOOST_ERROR("the validation layer reported " << instance->errors() << " error(s) by the end of the case, the first: "
            << instance->firstError());
    }
}

/**
 **/
void Headless::submitAndWait(VkCommandBuffer commands) {
    submit(commands);
    // submit() has already advanced the ring past the slot this was submitted from, so
    // waitFrame() would wait on a different fence
    context->ring()->waitIdle();
}

/**
 **/
void Headless::draw(const render::realtime::frame::Frame& frame, const render::realtime::frame::RenderTarget& target,
    render::realtime::vulkan::frame::Capture* capture, Read read) {
    VkCommandBuffer commands = context->ring()->begin();
    render::realtime::frame::Recorder::record(commands, frame, render::realtime::frame::Recorder::Target(), *context->resources(),
        context->frameUniforms().get());

    render::realtime::vulkan::frame::Capture::Source source;
    source.extent = target.extent();
    if (read == Read::Depth) {
        source.image = target.depthImage();
        source.format = target.depthFormat();
        source.layout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
        source.depth = true;
    } else {
        source.image = target.image();
        source.format = target.format();
        source.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    capture->record(commands, source);
    submitAndWait(commands);
}

/**
 **/
boost::shared_ptr<image::Image> Headless::picture(const render::realtime::frame::Frame& frame, const render::realtime::frame::RenderTarget& target,
    const std::string& path) {
    render::realtime::vulkan::frame::Capture capture(device, context->ring(), logger);
    draw(frame, target, &capture);
    if (const std::expected<void, v3d::type::Failure> written = capture.write(path); !written) {
        BOOST_ERROR(written.error().reason);
        return boost::shared_ptr<image::Image>();
    }
    image::reader::Png png;
    const image::Decoded read = png.read(path);
    if (!read) {
        BOOST_ERROR(path << " cannot be read back: " << read.error().reason);
        return boost::shared_ptr<image::Image>();
    }
    return *read;
}

/**
 **/
void Headless::submit(VkCommandBuffer commands) {
    VkResult result = vkEndCommandBuffer(commands);
    if (result != VK_SUCCESS) {
        throw std::runtime_error("Unable to end the test's command buffer");
    }

    VkCommandBufferSubmitInfo buffer{};
    buffer.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    buffer.commandBuffer = commands;

    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &buffer;

    result = vkQueueSubmit2(device->graphicsQueue(), 1, &submit, context->ring()->submitting());
    if (result != VK_SUCCESS) {
        throw std::runtime_error("Unable to submit the test's command buffer");
    }

    context->ring()->advance();
}

/**
 **/
bool Headless::silent() const {
    // nothing reported means a clean run only when the layer is on. Without the layer nothing
    // checks the calls, and every run reports nothing
    if (!instance->validating()) {
        BOOST_TEST_MESSAGE("the validation layer is not installed or could not be loaded - this case asserts nothing");
        return false;
    }
    if (instance->errors() > 0) {
        BOOST_TEST_MESSAGE("first validation error: " << instance->firstError());
    }
    // a warning is a call the layer accepts but expects to be wrong, such as a vertex attribute
    // no shader reads
    if (instance->warnings() > 0) {
        BOOST_TEST_MESSAGE("first validation warning: " << instance->firstWarning());
    }
    return instance->errors() == 0 && instance->warnings() == 0;
}

};  // namespace v3d::test
