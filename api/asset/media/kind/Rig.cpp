/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rig.h"

#include <api/asset/Asset.h>
#include <api/image/Image.h>

#include <map>
#include <string>
#include <vector>

namespace v3d::asset::media::kind {

/**
 **/
Rig::Rig(const std::string& name, const std::vector<Figure>& figures, const std::map<std::string, boost::shared_ptr<v3d::image::Image>>& textures,
    const std::vector<std::string>& notes) :
    Asset(name),
    figures_(figures),
    textures_(textures),
    notes_(notes) {
}

/**
 **/
const std::vector<Rig::Figure>& Rig::figures() const {
    return figures_;
}

/**
 **/
boost::shared_ptr<v3d::image::Image> Rig::texture(const std::string& texture) const {
    const auto found = textures_.find(texture);
    return found != textures_.end() ? found->second : boost::shared_ptr<v3d::image::Image>();
}

/**
 **/
const std::vector<std::string>& Rig::notes() const {
    return notes_;
}

};  // namespace v3d::asset::media::kind
