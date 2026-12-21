/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Loaders.h"

#include <api/asset/Manager.h>
#include <api/asset/media/loader/Gltf.h>
#include <api/asset/media/loader/GltfRig.h>
#include <api/asset/media/loader/Image.h>
#include <api/image/Factory.h>
#include <api/log/Logger.h>

#include <string>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::asset::media {

void registerLoaders(Manager& manager, const boost::shared_ptr<v3d::log::Logger>& logger) {
    std::vector<std::string> pictures;
    for (const std::string& kind : v3d::image::Factory().readable()) {
        pictures.push_back("." + kind);
    }
    manager.registerLoader(boost::make_shared<loader::Image>(logger), pictures);
    // a file read as no kind in particular is a model, and a rig is read when asked for
    manager.registerLoader(boost::make_shared<loader::GltfRig>(logger), {".gltf", ".glb"});
    manager.registerLoader(boost::make_shared<loader::Gltf>(logger), {".gltf", ".glb"});
}

};  // namespace v3d::asset::media
