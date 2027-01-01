/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Record.h>
#include <api/image/production/layer/internal/Tag.h>
#include <api/image/production/layer/internal/TagHead.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <string_view>

namespace v3d::image::production::layer::internal {

/**
 * Read one layer's record, which moves the cursor to the next.
 *
 * @param cursor where the record starts
 * @param wide whether the file is a PSB, whose lengths take more bytes
 * @return the record, or why it is not read
 **/
std::expected<Record, v3d::type::Failure> readRecord(Cursor * cursor, bool wide);

/**
 * Read the start of a tagged block, which moves the cursor to the block's data.
 *
 * @param cursor where the block starts
 * @param wide whether the file is a PSB, whose lengths take more bytes
 * @return the block's key and its length, or why they are not read
 **/
std::expected<TagHead, v3d::type::Failure> readTagHead(Cursor * cursor, bool wide);

/**
 * Read one tagged block, which moves the cursor past it.
 *
 * @param cursor where the block starts
 * @param wide whether the file is a PSB, whose lengths take more bytes
 * @param padding what the bytes the block takes are rounded up to a multiple of
 * @return the block, or why it is not read
 **/
std::expected<Tag, v3d::type::Failure> readTag(Cursor * cursor, bool wide, std::size_t padding);

/** Whether a tagged block holds a file's layers, which a file of 8 bits keeps elsewhere. **/
bool holdsLayers(std::string_view key);

/** The fewest bytes a tagged block takes, and the most its start takes. **/
inline constexpr std::size_t TAG_BYTES = 12;
inline constexpr std::size_t TAG_HEAD_BYTES = 16;

/** What the blocks that follow a file's layers are padded to a multiple of. **/
inline constexpr std::size_t TAG_PADDING = 4;

};  // namespace v3d::image::production::layer::internal
