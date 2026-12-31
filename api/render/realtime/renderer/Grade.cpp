/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Grade.h"

#include <api/log/Logger.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>
#include <api/render/realtime/vulkan/pipeline/Sampler.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Services.h>
#include <api/render/realtime/renderer/ToneTable.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <map>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The grade for each pairing of what it reads and what it draws into. A scene holds display
 * values, or is read decoded to linear. A target stores what it is given, or encodes on store.
 **/
const uint32_t gradeShader[] =
#include "shaders/grade.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeLinearSceneShader[] =
#include "shaders/grade_linear_scene.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeLinearTargetShader[] =
#include "shaders/grade_linear_target.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeLinearShader[] =
#include "shaders/grade_linear.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeFloatSceneShader[] =
#include "shaders/grade_float_scene.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeFloatSceneLinearTargetShader[] =
#include "shaders/grade_float_scene_linear_target.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeFollowedSceneShader[] =
#include "shaders/grade_followed_scene.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t gradeFollowedSceneLinearTargetShader[] =
#include "shaders/grade_followed_scene_linear_target.frag.inc"
;  // NOLINT(whitespace/semicolon)

};  // namespace

/**
 **/
template <std::size_t N>
std::vector<uint32_t> Grade::words(const uint32_t (&code)[N]) {
    return std::vector<uint32_t>(std::begin(code), std::end(code));
}

/**
 **/
Grade::Grade(const Services& services, const Spec& spec) :
    services_(services),
    colour_(spec.colour),
    depth_(spec.depth) {
    const bool encodes = vulkan::pipeline::encodesSrgb(colour_);
    shown_ = build({.name = "grade", .fragment = encodes ? words(gradeLinearTargetShader) : words(gradeShader), .sources = 2});
    decoded_ = build({.name = "grade-linear-scene", .fragment = encodes ? words(gradeLinearShader) : words(gradeLinearSceneShader),
        .sources = 2});

    std::vector<uint8_t> texels = table(spec.strip);
    if (texels.empty()) {
        if (spec.strip) {
            services_.logger->get()->warn("Colour grading disabled: LUT strip is {}x{}, expected {}x{}", spec.strip->width(),
                spec.strip->height(), SIZE * SIZE, SIZE);
        }
        texels = identity();
    }

    tableTexture_ = createTable(texels);

    // a texel per pixel, so the scene is read exactly rather than filtered
    vulkan::pipeline::Sampler::Spec point;
    point.filter = VK_FILTER_NEAREST;
    point.mipmap = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    nearest_ = boost::make_shared<vulkan::pipeline::Sampler>(services_.device, point);
}

/**
 **/
boost::shared_ptr<renderer::FullScreen> Grade::build(renderer::FullScreen::Spec pass) const {
    pass.colour = colour_;
    pass.depth = depth_;
    return boost::make_shared<renderer::FullScreen>(services_, pass);
}

/**
 **/
Grade::Holds Grade::holds(VkFormat scene) noexcept {
    if (vulkan::pipeline::encodesSrgb(scene)) {
        return Holds::Encoded;
    }
    return scene == VK_FORMAT_R16G16B16A16_SFLOAT ? Holds::Light : Holds::Display;
}

/**
 **/
Grade::~Grade() {
    // a destructor must not throw. A release only retires objects through the Ring, which
    // throws only when out of memory. They then stay registered until the context is destroyed
    try {
        for (const std::pair<const resource::MaterialHandle, Source>& source : sources_) {
            release(source.second);
        }
        sources_.clear();
        services_.textures->release(tableTexture_);
    } catch (const std::exception& error) {
        services_.logger->get()->error("A grade could not release its table and sources: {}", error.what());
    }
}

/**
 **/
resource::TextureHandle Grade::nearest(const frame::RenderTarget& target, uint32_t slot) const {
    vulkan::pipeline::Texture texture = target.texture(slot);
    if (!texture.image) {
        throw std::runtime_error("A grade's scene or its exposure has no colour image to read");
    }
    texture.sampler = nearest_;
    return services_.textures->unslotted(texture);
}

/**
 **/
resource::MaterialHandle Grade::source(const frame::RenderTarget& scene, uint32_t slot) {
    return add(Source{.scene = nearest(scene, slot), .exposure = {}, .current = {}, .holds = holds(scene.format())});
}

/**
 **/
resource::MaterialHandle Grade::source(const frame::RenderTarget& scene, const frame::RenderTarget& exposure, uint32_t slot) {
    if (holds(scene.format()) != Holds::Light) {
        throw std::runtime_error("A grade takes its exposure from a target only for a scene in R16G16B16A16_SFLOAT");
    }
    Source bound{.scene = nearest(scene, 0), .exposure = {}, .current = {}, .holds = Holds::Followed};
    try {
        bound.exposure = nearest(exposure, slot);
    } catch (...) {
        services_.textures->release(bound.scene);
        throw;
    }
    return add(bound);
}

/**
 **/
resource::MaterialHandle Grade::add(Source source) {
    try {
        source.current = bind(source, tableTexture_);
        sources_[source.current] = source;
    } catch (...) {
        release(source);
        throw;
    }
    return source.current;
}

/**
 **/
void Grade::release(const Source& source) const {
    // a source that was never bound may have no pass yet
    if (source.current.valid()) {
        pass(source).release(source.current);
    }
    services_.textures->release(source.scene);
    if (source.exposure.valid()) {
        services_.textures->release(source.exposure);
    }
}

/**
 **/
resource::MaterialHandle Grade::bind(const Source& source, const resource::TextureHandle& table) {
    if (source.holds == Holds::Followed) {
        if (!followed_) {
            followed_ = build({.name = "grade-followed-scene", .fragment = vulkan::pipeline::encodesSrgb(colour_)
                ? words(gradeFollowedSceneLinearTargetShader) : words(gradeFollowedSceneShader), .sources = 4});
        }
        return followed_->source({source.scene, table, services_.tone->texture(), source.exposure});
    }
    if (source.holds != Holds::Light) {
        return pass(source).source({source.scene, table});
    }
    if (!toned_) {
        toned_ = build({.name = "grade-float-scene",
            .fragment = vulkan::pipeline::encodesSrgb(colour_) ? words(gradeFloatSceneLinearTargetShader) : words(gradeFloatSceneShader),
            .sources = 3, .push = sizeof(float)});
    }
    return toned_->source({source.scene, table, services_.tone->texture()});
}

/**
 **/
bool Grade::release(const resource::MaterialHandle& source) {
    const std::map<resource::MaterialHandle, Source>::iterator found = sources_.find(source);
    if (found == sources_.end()) {
        return false;
    }
    release(found->second);
    sources_.erase(found);
    return true;
}

/**
 **/
bool Grade::replace(const std::vector<uint8_t>& texels) {
    if (texels.size() != TEXELS * 4) {
        return false;
    }
    const resource::TextureHandle replacement = createTable(texels);
    // every source is paired with the new table before any old pairing is released, so a
    // failure part way leaves the grade on the table it had
    std::vector<resource::MaterialHandle> rebound;
    rebound.reserve(sources_.size());
    try {
        for (const std::pair<const resource::MaterialHandle, Source>& source : sources_) {
            rebound.push_back(bind(source.second, replacement));
        }
    } catch (...) {
        // each pairing made so far belongs to the pass of the source in the same place
        std::size_t undone = 0;
        for (const std::pair<const resource::MaterialHandle, Source>& source : sources_) {
            if (undone == rebound.size()) {
                break;
            }
            pass(source.second).release(rebound[undone++]);
        }
        services_.textures->release(replacement);
        throw;
    }

    std::size_t next = 0;
    for (std::pair<const resource::MaterialHandle, Source>& source : sources_) {
        pass(source.second).release(source.second.current);
        source.second.current = rebound[next++];
    }
    services_.textures->release(tableTexture_);
    tableTexture_ = replacement;
    return true;
}

/**
 **/
void Grade::submit(const resource::MaterialHandle& source, frame::Pass* pass, float exposure) const {
    const std::map<resource::MaterialHandle, Source>::const_iterator found = sources_.find(source);
    if (found == sources_.end()) {
        // not one of this grade's, so it resolves to nothing and draws nothing, as an unknown
        // material does in any pass
        shown_->submit(source, pass);
        return;
    }
    if (found->second.holds != Holds::Light) {
        this->pass(found->second).submit(found->second.current, pass);
        return;
    }
    // the whole of the block grade.frag declares for a float scene
    const float scale = std::exp2(exposure);
    toned_->submit(found->second.current, pass, std::as_bytes(std::span(&scale, 1)));
}

/**
 **/
renderer::FullScreen& Grade::pass(const Source& source) const {
    switch (source.holds) {
        case Holds::Encoded:
            return *decoded_;
        case Holds::Light:
            return *toned_;
        case Holds::Followed:
            return *followed_;
        case Holds::Display:
            break;
    }
    return *shown_;
}

/**
 **/
resource::TextureHandle Grade::createTable(const std::vector<uint8_t>& texels) {
    // sampled linearly between entries, the factory's default, so sixteen entries an edge are
    // enough
    const vulkan::memory::TextureFactory factory(services_.device, services_.uploader);
    return services_.textures->unslotted(factory.volume(texels.data(), SIZE, SIZE, SIZE));
}

/**
 **/
std::vector<uint8_t> Grade::table(const boost::shared_ptr<image::Image>& strip) {
    if (!strip || strip->width() != SIZE * SIZE || strip->height() != SIZE || strip->channelType() != image::Image::ChannelType::Integer8 ||
        (strip->bpp() != 24 && strip->bpp() != 32)) {
        return std::vector<uint8_t>();
    }

    const std::size_t channels = strip->bpp() / 8;
    const unsigned char* pixels = strip->data();
    std::vector<uint8_t> texels;
    texels.reserve(TEXELS * 4);
    // slice b starts b * SIZE across, and within it red runs across and green down
    for (uint32_t blue = 0; blue < SIZE; blue++) {
        for (uint32_t green = 0; green < SIZE; green++) {
            for (uint32_t red = 0; red < SIZE; red++) {
                const std::size_t at = ((static_cast<std::size_t>(green) * strip->width()) + (static_cast<std::size_t>(blue) * SIZE) + red) * channels;
                texels.insert(texels.end(), {pixels[at], pixels[at + 1], pixels[at + 2], 255});
            }
        }
    }
    return texels;
}

/**
 **/
std::vector<uint8_t> Grade::identity() {
    std::vector<uint8_t> texels;
    texels.reserve(TEXELS * 4);
    // each entry is its own position, k of fifteen, which a byte holds exactly as 17k
    for (uint32_t blue = 0; blue < SIZE; blue++) {
        for (uint32_t green = 0; green < SIZE; green++) {
            for (uint32_t red = 0; red < SIZE; red++) {
                texels.insert(texels.end(), {static_cast<uint8_t>(red * 255 / (SIZE - 1)),
                    static_cast<uint8_t>(green * 255 / (SIZE - 1)), static_cast<uint8_t>(blue * 255 / (SIZE - 1)), 255});
            }
        }
    }
    return texels;
}

};  // namespace v3d::render::realtime::renderer
