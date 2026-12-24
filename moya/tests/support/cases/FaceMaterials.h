/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>

/**
 * The cases of a mesh whose faces take materials of their own, each run on the device it is
 * given, so that every device is held to the same checks. The scene is a white floor under a dome
 * light, a red panel, a panel of half opacity, a panel that emits towards the floor and a panel
 * whose slot has no material.
 **/
namespace v3d::moya::tracing::cases::faces {

/**
 * One mesh of all the panels, whose instance lists their materials by slot, renders as a mesh for
 * each panel placed with its one material. The pictures lie within five standard errors, by light
 * samples alone, by BSDF samples alone and by both.
 **/
void renderAsMeshesOfTheirOwn(device::Device & device);

/** The one mesh renders on a device as it does on another, within five standard errors. **/
void renderAlike(device::Device & device, device::Device & other);

};  // namespace v3d::moya::tracing::cases::faces
