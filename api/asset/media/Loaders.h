/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/log/Logger.h>

#include <boost/shared_ptr.hpp>

/**
 * The loaders for pictures and models, and sprite sheets. This is a library of its own, linked as
 * `v3d::asset_media`.
 **/
namespace v3d::asset::media {

/**
 * Register the loaders for pictures and models with a manager, and the extensions each is
 * found by.
 *
 * An app that reads pictures or models calls this in its start(), on the manager the engine
 * builds. Nothing calls it for an app, and a manager loads none of these types until it is
 * called on it.
 **/
void registerLoaders(Manager& manager, const boost::shared_ptr<v3d::log::Logger>& logger);

};  // namespace v3d::asset::media
