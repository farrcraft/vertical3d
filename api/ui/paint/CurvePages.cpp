/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CurvePages.h"

#include <api/font/glyph/curve/Store.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <utility>

#include <glm/vec2.hpp>

namespace v3d::ui::paint {

/**
 **/
CurvePages::CurvePages(Create create, Update update, Release release) :
    create_(std::move(create)),
    update_(std::move(update)),
    release_(std::move(release)) {
}

/**
 **/
void CurvePages::sync(font::glyph::curve::Store* store) {
    sync(&curves_, store->curves().data(), store->curveRows(), store->changedCurves());
    sync(&bands_, store->bands().data(), store->bandRows(), store->changedBands());
}

/**
 **/
void CurvePages::sync(Page* page, const float* floats, std::uint32_t rows, const font::glyph::curve::Store::Changed& changed) {
    if (rows == 0) {
        return;
    }
    // an array that outgrew its texture is made again whole, with every row it holds
    if (rows > page->rows) {
        if (page->texture.valid()) {
            release_(page->texture);
        }
        std::expected<render::realtime::resource::TextureHandle, v3d::type::Failure> made = create_(floats, font::glyph::curve::Store::ROW, rows);
        if (!made && !refused_) {
            refused_ = std::move(made.error());
        }
        page->texture = made.value_or(render::realtime::resource::TextureHandle());
        page->rows = rows;
        return;
    }
    if (changed.rows > 0) {
        const std::size_t from = static_cast<std::size_t>(changed.first) * font::glyph::curve::Store::ROW * 4;
        update_(page->texture, glm::uvec2(0, changed.first), floats + from, glm::uvec2(font::glyph::curve::Store::ROW, changed.rows));
    }
}

/**
 **/
render::realtime::resource::TextureHandle CurvePages::curves() const noexcept {
    return curves_.texture;
}

/**
 **/
render::realtime::resource::TextureHandle CurvePages::bands() const noexcept {
    return bands_.texture;
}

/**
 **/
std::optional<v3d::type::Failure> CurvePages::refused() {
    return std::exchange(refused_, std::nullopt);
}

};  // namespace v3d::ui::paint
