/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <functional>
#include <string>

namespace v3d::moya::tracing::hip {

/**
 * A RIB file of data/ read through the scene client and rendered on a device. A change, when one is
 * given, is made to the scene before it renders. Trails, when given, are filled.
 **/
v3d::moya::film::Snapshot rendered(v3d::moya::device::Device & on, const std::string & name, const std::function<void(v3d::moya::scene::Scene &)> & change = {},
    v3d::moya::integrate::Trails * trails = nullptr);

/** A change that sets one of the scene's options to a value. **/
std::function<void(v3d::moya::scene::Scene &)> option(const std::string & name, const v3d::moya::scene::Value & value);

};  // namespace v3d::moya::tracing::hip
