/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Database.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <expected>

namespace v3d::editor::store::internal {

/**
 * The version of the payload of a slot, of an attachment and of a skin, which each one's row stores
 * beside it.
 **/
inline constexpr std::int64_t SLOT_VERSION = 1;
inline constexpr std::int64_t ATTACHMENT_VERSION = 1;
inline constexpr std::int64_t SKIN_VERSION = 1;

/**
 * Give each figure a document holds its slots, attachments and skins, once its geometries, its
 * items, their parents and its image files are read.
 *
 * @param version the version of the document's tables
 * @return nothing, or a failure that names the record that cannot be read, or the figure whose
 *         records Setup::check() refuses
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> loadFigures(v3d::database::Database* database, std::int32_t version, Loaded* loaded);

/**
 * Write the records of an item, whose row is written and holds none. An item that is not a figure
 * has none to write.
 *
 * @param records the geometries the document will hold, which has every one the item names
 * @return whether each row was written
 **/
bool storeFigure(Inserts* inserts, const Records& records, const scene::item::Item& item);

};  // namespace v3d::editor::store::internal
