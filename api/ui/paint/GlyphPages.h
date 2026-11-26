/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/font/glyph/Store.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::ui::paint {

/**
 * The device's copy of a glyph store's pages, one texture for each, kept in step with the store.
 *
 * sync() is called once a frame, after the frame's glyphs have been asked of the store and
 * before the frame is submitted. A page the store added becomes a texture, a plot it changed is
 * copied into its page's texture, and a page it let go is released. A plot is copied while
 * earlier frames may still draw the page, as a region update allows.
 *
 * A page's pixels have the store's channels: one byte, or four for a store of colour glyphs.
 *
 * The device is reached through callbacks, so the ui names no renderer. With a context's
 * Textures, create is textures->texture(pixels, side, side, channels), update is
 * textures->update() with the channels given, and release is textures->release().
 *
 * A page is made while text is drawn, where nothing can be returned. A page the device refuses
 * is drawn blank, and the first refusal is kept until refused() takes it.
 **/
class GlyphPages final {
 public:
    /**
     * Make a texture from a page: side pixels square, each of a number of channels.
     * @return the texture, or why the device refused it
     **/
    using Create = std::function<std::expected<render::realtime::resource::TextureHandle, v3d::type::Failure>(const unsigned char* pixels,
        std::uint32_t side, std::uint32_t channels)>;

    /**
     * Copy rows of pixels of a number of channels into a region of a texture, its top left
     * texel at a place.
     **/
    using Update = std::function<void(const render::realtime::resource::TextureHandle& texture, const glm::uvec2& at, const unsigned char* pixels,
        const glm::uvec2& size, std::uint32_t channels)>;

    /**
     * Release a page's texture.
     **/
    using Release = std::function<void(const render::realtime::resource::TextureHandle& texture)>;

    GlyphPages(Create create, Update update, Release release);

    /**
     * Bring the textures in step with the store.
     **/
    void sync(font::glyph::Store* store);

    /**
     * @return a page's texture, or an unset handle for a page not yet synced
     **/
    render::realtime::resource::TextureHandle texture(std::size_t page) const;

    /**
     * @return how many pages have a texture
     **/
    std::size_t pages() const noexcept;

    /**
     * Take the first refusal of a page since the last call, leaving none held.
     * @return why the device refused a page, or nothing when it refused none
     **/
    std::optional<v3d::type::Failure> refused();

 private:
    Create create_;
    Update update_;
    Release release_;
    std::vector<render::realtime::resource::TextureHandle> textures_;
    std::vector<unsigned char> rows_;  // a plot's pixels, gathered from its page for a copy
    std::optional<v3d::type::Failure> refused_;
};

};  // namespace v3d::ui::paint
