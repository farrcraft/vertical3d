/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "State.h"

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Scene.h>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::ri::internal {

State::State(scene::Scene * scene, const boost::shared_ptr<v3d::log::Logger> & logger) :
    warnings(logger), frame(scene, &warnings, logger), outputs(scene), made(scene), materials(scene, &made, &warnings),
    lights(scene, &made, &warnings, logger), deformations(scene, &warnings, logger, current.basis) {
}

};  // namespace v3d::moya::ri::internal
