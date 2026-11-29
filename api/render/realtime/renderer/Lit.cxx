/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lit.h"

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Growing.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>
#include <api/model/Model.h>
#include <api/render/realtime/renderer/Services.h>

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

// the stride of lit.glsl's Object struct in a std430 array
constexpr std::size_t OBJECT_STRIDE = 96;
static_assert(sizeof(Lit::Object) == OBJECT_STRIDE, "Lit::Object must match the std430 stride of lit.glsl's Object");

/**
 * The api's lit shaders, compiled to SPIR-V at build time - see v3d_add_shader.
 **/
const uint32_t meshShader[] =
#include "shaders/mesh.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t celShader[] =
#include "shaders/cel.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t outlineVertexShader[] =
#include "shaders/outline.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t outlineFragmentShader[] =
#include "shaders/outline.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t shadowShader[] =
#include "shaders/shadow.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t skinnedMeshShader[] =
#include "shaders/skinned_mesh.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t skinnedOutlineShader[] =
#include "shaders/skinned_outline.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t skinnedShadowShader[] =
#include "shaders/skinned_shadow.vert.inc"
;  // NOLINT(whitespace/semicolon)

};  // namespace

/**
 **/
template <std::size_t N>
std::vector<uint32_t> Lit::words(const uint32_t (&code)[N]) {
    return std::vector<uint32_t>(std::begin(code), std::end(code));
}

/**
 **/
void Lit::declare(vulkan::pipeline::Builder* builder, VkDescriptorSetLayout camera, VkDescriptorSetLayout material,
    VkDescriptorSetLayout scene) {
    builder->set(camera)
        .set(material)
        .set(scene);
}

/**
 **/
void Lit::vertex(vulkan::pipeline::Builder* builder, bool skinned, Reads reads) {
    using Vertex = model::Model::Vertex;
    using Influence = model::Model::Influence;
    builder->vertexBinding({.binding = 0, .stride = static_cast<uint32_t>(skinned ? sizeof(Vertex) + sizeof(Influence) : sizeof(Vertex))})
        .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, position)});
    if (reads != Reads::Position) {
        builder->vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, normal)});
    }
    if (reads == Reads::Surface) {
        builder->vertexAttribute({.location = 2, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(Vertex, uv)});
    }
    if (skinned) {
        builder->vertexAttribute({.location = 3, .binding = 0, .format = VK_FORMAT_R16G16B16A16_UINT, .offset = sizeof(Vertex) + offsetof(Influence, joints)})
            .vertexAttribute({.location = 4, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = sizeof(Vertex) + offsetof(Influence, weights)});
    }
}

/**
 **/
Lit::Shaders Lit::Shaders::embedded() {
    Shaders shaders;
    shaders.mesh = words(meshShader);
    shaders.cel = words(celShader);
    shaders.outlineVertex = words(outlineVertexShader);
    shaders.outlineFragment = words(outlineFragmentShader);
    shaders.shadow = words(shadowShader);
    shaders.skinnedMesh = words(skinnedMeshShader);
    shaders.skinnedOutline = words(skinnedOutlineShader);
    shaders.skinnedShadow = words(skinnedShadowShader);
    return shaders;
}

/**
 **/
Lit::Lit(const Services& services, const Spec& spec) :
    device_(services.device),
    cache_(services.pipelineCache),
    resources_(services.resources),
    ring_(services.ring),
    uniforms_(services.frameUniforms),
    textures_(services.textures) {
    VkDescriptorSetLayoutBinding block{};
    block.binding = 0;
    block.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    block.descriptorCount = 1;
    // the shadow pass reads the light's matrix in its vertex stage, and the cel pass the rest
    block.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding map{};
    map.binding = 1;
    map.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    map.descriptorCount = 1;
    map.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding palette{};
    palette.binding = 2;
    palette.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    palette.descriptorCount = 1;
    palette.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    // the vertex stage reads the model matrix and the outline, and the cel pass's fragment stage
    // the base colour
    VkDescriptorSetLayoutBinding objects{};
    objects.binding = 3;
    objects.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    objects.descriptorCount = 1;
    objects.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    // a set per frame in flight, which is all a scene ever needs
    scenes_ = boost::make_shared<vulkan::pipeline::DescriptorPool>(device_, ring_,
        std::vector<VkDescriptorSetLayoutBinding>{block, map, palette, objects}, ring_->framesInFlight(), "scene");
    slots_.resize(ring_->framesInFlight() > 0 ? ring_->framesInFlight() : 1);

    // read as an array of layers, as every shadow map is, so the binding has one kind of view
    unshadowed_ = boost::make_shared<frame::RenderTarget>(device_, ring_,
        frame::RenderTarget::Spec{.width = 1, .height = 1, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});
    unshadowed_->clear();
    unshadowedTexture_ = unshadowed_->depthTexture();

    createPipelines(spec.shaders, spec.colour, spec.depth, spec.shadow, spec.front);
}

/**
 **/
void Lit::createPipelines(const Shaders& shaders, VkFormat colour, VkFormat depth, VkFormat shadow, VkFrontFace front) {
    const auto bytes = [](const std::vector<uint32_t>& code) { return code.size() * sizeof(uint32_t); };

    std::vector<Variant> variants;
    for (const bool skinned : {false, true}) {
        variants.push_back({.stage = Stage::Cel, .skinned = skinned});
        variants.push_back({.stage = Stage::Outline, .skinned = skinned});
        if (shadow != VK_FORMAT_UNDEFINED) {
            variants.push_back({.stage = Stage::Shadow, .skinned = skinned});
        }
    }

    pipelines_.emplace(resources_, variants, [&](const Variant& variant) {
        const bool skinned = variant.skinned;
        vulkan::pipeline::Builder builder(device_);
        switch (variant.stage) {
            case Stage::Cel: {
                const std::vector<uint32_t>& meshVertex = skinned ? shaders.skinnedMesh : shaders.mesh;
                builder.name(skinned ? "lit-cel-skinned" : "lit-cel")
                    .shader(VK_SHADER_STAGE_VERTEX_BIT, meshVertex.data(), bytes(meshVertex))
                    .shader(VK_SHADER_STAGE_FRAGMENT_BIT, shaders.cel.data(), bytes(shaders.cel));
                vertex(&builder, skinned, Reads::Surface);
                builder.cull(VK_CULL_MODE_BACK_BIT, front)
                    .depth(true, true)
                    // a lit surface is opaque, and blending it would cost bandwidth on every
                    // fragment
                    .blend(false)
                    .colourFormat(colour)
                    .depthFormat(depth);
                break;
            }
            case Stage::Outline: {
                // the back of a slightly larger hull, so the front faces are the ones culled
                const std::vector<uint32_t>& outlineVertex = skinned ? shaders.skinnedOutline : shaders.outlineVertex;
                builder.name(skinned ? "lit-outline-skinned" : "lit-outline")
                    .shader(VK_SHADER_STAGE_VERTEX_BIT, outlineVertex.data(), bytes(outlineVertex))
                    .shader(VK_SHADER_STAGE_FRAGMENT_BIT, shaders.outlineFragment.data(), bytes(shaders.outlineFragment));
                vertex(&builder, skinned, Reads::Normal);
                builder.cull(VK_CULL_MODE_FRONT_BIT, front)
                    .depth(true, true)
                    .blend(false)
                    .colourFormat(colour)
                    .depthFormat(depth);
                break;
            }
            case Stage::Shadow: {
                // depth alone, so no fragment stage and no colour. Culled as the cel pass is, which
                // lighting::shadowLight keeps right by winding a face the way a camera does
                const std::vector<uint32_t>& shadowVertex = skinned ? shaders.skinnedShadow : shaders.shadow;
                builder.name(skinned ? "lit-shadow-skinned" : "lit-shadow")
                    .shader(VK_SHADER_STAGE_VERTEX_BIT, shadowVertex.data(), bytes(shadowVertex));
                vertex(&builder, skinned, Reads::Position);
                builder.cull(VK_CULL_MODE_BACK_BIT, front)
                    .depth(true, true)
                    .depthBias(true)
                    .colourFormats({})
                    .depthFormat(shadow)
                    .push({.stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0, .size = sizeof(Cascade)});
                break;
            }
        }
        declare(&builder, uniforms_->layout(), textures_->layout(), scenes_->layout());
        return builder.build(cache_);
    });
}

/**
 **/
uint32_t Lit::slot(const resource::TextureHandle& texture) const {
    return textures_->slot(texture);
}

/**
 **/
resource::PipelineHandle Lit::cel() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Cel, .skinned = false}) : resource::PipelineHandle();
}

/**
 **/
resource::PipelineHandle Lit::outline() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Outline, .skinned = false}) : resource::PipelineHandle();
}

/**
 **/
resource::PipelineHandle Lit::shadow() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Shadow, .skinned = false}) : resource::PipelineHandle();
}

/**
 **/
resource::PipelineHandle Lit::skinnedCel() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Cel, .skinned = true}) : resource::PipelineHandle();
}

/**
 **/
resource::PipelineHandle Lit::skinnedOutline() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Outline, .skinned = true}) : resource::PipelineHandle();
}

/**
 **/
resource::PipelineHandle Lit::skinnedShadow() const noexcept {
    return pipelines_ ? pipelines_->pick({.stage = Stage::Shadow, .skinned = true}) : resource::PipelineHandle();
}

/**
 **/
VkDescriptorSetLayout Lit::sceneLayout() const noexcept {
    return scenes_->layout();
}

/**
 **/
Lit::Slot& Lit::slot() {
    Slot& slot = slots_[ring_->frame() % slots_.size()];
    if (slot.set != VK_NULL_HANDLE) {
        return slot;
    }

    slot.buffer = boost::make_shared<vulkan::memory::Buffer>(device_,
        vulkan::memory::BufferSpec{.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, .bytes = sizeof(lighting::SceneUniforms)});
    slot.set = scenes_->allocate();

    VkDescriptorBufferInfo buffer{};
    buffer.buffer = slot.buffer->handle();
    buffer.range = sizeof(lighting::SceneUniforms);

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = slot.set;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &buffer;
    // the set points at the buffer permanently. A frame writes the buffer, not the descriptor
    vkUpdateDescriptorSets(device_->handle(), 1, &write, 0, nullptr);
    reserve(&slot, &slot.palette, {.binding = 2, .needed = initialJoints * sizeof(glm::mat4), .kept = 0});
    reserve(&slot, &slot.objects, {.binding = 3, .needed = initialObjects * sizeof(Object), .kept = 0});
    return slot;
}

/**
 **/
vulkan::memory::Buffer& Lit::reserve(Slot* slot, std::optional<vulkan::frame::Growing>* buffer, const Reservation& reservation) {
    const bool made = !buffer->has_value();
    vulkan::frame::Growing& growing = made
        ? buffer->emplace(device_, ring_, vulkan::memory::BufferSpec{.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, .bytes = reservation.needed})
        : buffer->value();
    if (!made && !growing.reserve({.bytes = reservation.needed, .kept = reservation.kept})) {
        return *growing.buffer();
    }

    VkDescriptorBufferInfo info{};
    info.buffer = growing.buffer()->handle();
    info.range = VK_WHOLE_SIZE;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = slot->set;
    write.dstBinding = reservation.binding;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    write.pBufferInfo = &info;
    vkUpdateDescriptorSets(device_->handle(), 1, &write, 0, nullptr);
    return *growing.buffer();
}

/**
 **/
VkDescriptorSet Lit::scene(const lighting::SceneUniforms& uniforms, const resource::TextureHandle& shadowMap, const std::vector<glm::mat4>& palette) {
    // the device may still read this slot from framesInFlight frames ago
    ring_->waitFrame();
    Slot& written = slot();
    current_ = &written;
    written_ = ring_->turns();
    written.count = 0;
    written.buffer->write(&uniforms, sizeof(uniforms));
    if (!palette.empty()) {
        const VkDeviceSize bytes = static_cast<VkDeviceSize>(palette.size() * sizeof(glm::mat4));
        reserve(&written, &written.palette, {.binding = 2, .needed = bytes, .kept = 0}).write(palette.data(), bytes);
    }

    const vulkan::pipeline::Texture* texture = resources_->texture(shadowMap);
    // Textures gives the white texture for a target with no depth to read, and that means no
    // shadow map
    if (texture == nullptr || !texture->image || shadowMap == textures_->white()) {
        // the far plane in every texel, so nothing is in shadow
        texture = &unshadowedTexture_;
    }
    if (!texture->image->spec().arrayed) {
        throw std::runtime_error("Lit::scene names a shadow map that is not a sampled depth target, which is read as layers");
    }
    const VkDescriptorImageInfo image = texture->descriptor();

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = written.set;
    write.dstBinding = 1;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    // written every frame rather than compared with last frame's, because a view destroyed and
    // another created can share a handle while the descriptor still names the one destroyed
    vkUpdateDescriptorSets(device_->handle(), 1, &write, 0, nullptr);
    return written.set;
}

/**
 **/
uint32_t Lit::object(const Object& object) {
    if (current_ == nullptr || written_ != ring_->turns()) {
        throw std::runtime_error("Lit::object before this frame's scene: a frame writes its scene first");
    }
    const VkDeviceSize offset = static_cast<VkDeviceSize>(current_->count) * sizeof(Object);
    // growing keeps what the frame has added so far, which its draws already name by index
    reserve(current_, &current_->objects, {.binding = 3, .needed = offset + sizeof(Object), .kept = offset}).write(&object, sizeof(Object), offset);
    return current_->count++;
}

};  // namespace v3d::render::realtime::renderer
