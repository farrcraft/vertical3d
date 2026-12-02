/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rendered.h"

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Trails.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <expected>
#include <functional>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::hip {

v3d::moya::film::Snapshot rendered(v3d::moya::device::Device & on, const std::string & name, const std::function<void(v3d::moya::scene::Scene &)> & change,
    v3d::moya::integrate::Trails * trails) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(scene, logger);
    v3d::moya::film::Snapshot out;
    client.frame([&]() {
        scene.apply();
        if (change) {
            change(scene);
            scene.commit();
            scene.apply();
        }
        out = v3d::moya::integrate::render(on, scene, logger, v3d::moya::colour::Config(), {}, nullptr, trails).value();
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read("data/" + name + ".rib", &client);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    return out;
}

std::function<void(v3d::moya::scene::Scene &)> option(const std::string & name, const v3d::moya::scene::Value & value) {
    return [name, value](v3d::moya::scene::Scene & scene) { scene.set(scene.objects("options").front(), name, value); };
}

};  // namespace v3d::moya::tracing::hip
