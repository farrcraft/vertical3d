/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>

/**
 * The cases of RI's constant surface on a geometry that gives its colour, each run on the device
 * it is given, so that every device is held to the same checks. The scene is a white floor lit by
 * two panels alone, one red and one green, which the camera sees.
 **/
namespace v3d::moya::tracing::cases::constant {

/**
 * One mesh of both panels gives each face its colour as its `Cs`, under a blue constant material.
 * It renders as a mesh for each panel, whose own constant material has the colour. The pictures
 * lie within five standard errors, by light samples alone, by BSDF samples alone and by both.
 **/
void renderAsMaterialsOfTheirOwn(device::Device & device);

/** The one mesh renders on a device as it does on another, within five standard errors. **/
void renderAlike(device::Device & device, device::Device & other);

};  // namespace v3d::moya::tracing::cases::constant
