/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FullScreen.h"

#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Material.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>
#include <api/render/realtime/renderer/Services.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The triangle every full-screen pipeline draws, compiled to SPIR-V at build time by
 * v3d_add_shader.
 **/
const uint32_t vertexShader[] =
#include "shaders/fullscreen.vert.inc"
;  // NOLINT(whitespace/semicolon)

};  // namespace

/**
 **/
FullScreen::FullScreen(const Services& services, const Spec& spec) :
    device_(services.device),
    resources_(services.resources),
    count_(spec.sources),
    push_(spec.push) {
    if (count_ == 0) {
        std::stringstream msg;
        msg << "The " << spec.name << " full screen pipeline reads no source";
        throw std::runtime_error(msg.str());
    }
    if (push_ > frame::DrawItem::pushCapacity || push_ % sizeof(uint32_t) != 0) {
        std::stringstream msg;
        msg << "The " << spec.name << " full screen pipeline declares " << push_ << " bytes of push constants, not a multiple of "
            << sizeof(uint32_t) << " up to " << frame::DrawItem::pushCapacity;
        throw std::runtime_error(msg.str());
    }

    std::vector<VkDescriptorSetLayoutBinding> bindings(count_);
    for (uint32_t binding = 0; binding < count_; binding++) {
        bindings[binding].binding = binding;
        bindings[binding].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        bindings[binding].descriptorCount = 1;
        bindings[binding].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    sources_ = boost::make_shared<vulkan::pipeline::DescriptorPool>(device_, services.ring, bindings, setsPerPool, spec.name);

    vulkan::pipeline::Builder builder(device_);
    builder.name(spec.name)
        .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
        .shader(VK_SHADER_STAGE_FRAGMENT_BIT, spec.fragment.data(), spec.fragment.size() * sizeof(uint32_t))
        .cull(VK_CULL_MODE_NONE, VK_FRONT_FACE_CLOCKWISE)
        .depth(false, false)
        // every pixel is written once, from what is read, so nothing under it needs blending
        .blend(false)
        .set(services.frameUniforms->layout())
        .set(sources_->layout())
        .colourFormat(spec.colour)
        .depthFormat(spec.depth);
    if (push_ > 0) {
        builder.push({.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .size = push_});
    }
    pipeline_ = resources_->add(builder.build(services.pipelineCache));
}

/**
 **/
FullScreen::~FullScreen() {
    resources_->release(pipeline_);
}

/**
 **/
resource::MaterialHandle FullScreen::source(const std::vector<resource::TextureHandle>& textures) {
    if (textures.size() != count_) {
        std::stringstream msg;
        msg << "A full screen source was given " << textures.size() << " images for " << count_ << " bindings";
        throw std::runtime_error(msg.str());
    }

    std::vector<VkDescriptorImageInfo> images(count_);
    for (uint32_t binding = 0; binding < count_; binding++) {
        const vulkan::pipeline::Texture* texture = resources_->texture(textures[binding]);
        if (texture == nullptr || !texture->image || !texture->sampler) {
            throw std::runtime_error("A full screen source names a texture that has been released, or has no image");
        }
        images[binding] = texture->descriptor();
    }

    VkDescriptorSet set = sources_->allocate();
    std::vector<VkWriteDescriptorSet> writes(count_);
    for (uint32_t binding = 0; binding < count_; binding++) {
        writes[binding].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[binding].dstSet = set;
        writes[binding].dstBinding = binding;
        writes[binding].descriptorCount = 1;
        writes[binding].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[binding].pImageInfo = &images[binding];
    }
    vkUpdateDescriptorSets(device_->handle(), count_, writes.data(), 0, nullptr);

    resource::Material material;
    material.set = set;
    material.texture = textures.front();
    return resources_->add(material);
}

/**
 **/
bool FullScreen::release(const resource::MaterialHandle& source) {
    const resource::Material* material = resources_->material(source);
    if (material == nullptr) {
        return false;
    }
    // a released material goes on resolving for the frame already queued, so the set is handed
    // back only by the release that took effect, never by a second one
    VkDescriptorSet set = material->set;
    if (!resources_->release(source)) {
        return false;
    }
    sources_->release(set);
    return true;
}

/**
 **/
frame::DrawItem FullScreen::item(const resource::MaterialHandle& source, std::span<const std::byte> push) const {
    if (push.size() != push_) {
        std::stringstream msg;
        msg << "A full screen draw was given " << push.size() << " bytes of push constants, and its pipeline declares " << push_;
        throw std::runtime_error(msg.str());
    }
    frame::DrawItem item;
    item.pipeline = pipeline_;
    item.material = source;
    // no vertex buffer: the vertex stage makes the triangle from its index
    item.vertices = 3;
    if (!push.empty()) {
        std::memcpy(item.push.data(), push.data(), push.size());
        item.pushSize = push_;
    }
    return item;
}

/**
 **/
void FullScreen::submit(const resource::MaterialHandle& source, frame::Pass* pass, std::span<const std::byte> push) const {
    pass->submit(item(source, push));
}

/**
 **/
resource::PipelineHandle FullScreen::pipeline() const noexcept {
    return pipeline_;
}

};  // namespace v3d::render::realtime::renderer
