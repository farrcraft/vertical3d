/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Model.h"

#include <api/asset/Asset.h>
#include <api/image/Image.h>
#include <api/model/Model.h>

#include <cstddef>
#include <string>
#include <vector>

namespace v3d::asset::media::kind {

/**
 **/
Model::Model(const std::string& name, const boost::shared_ptr<v3d::model::Model>& model,
    const std::vector<boost::shared_ptr<v3d::image::Image>>& baseColours, const std::vector<std::string>& notes) :
    Asset(name),
    model_(model),
    baseColours_(baseColours),
    notes_(notes) {
}

/**
 **/
boost::shared_ptr<v3d::model::Model> Model::model() {
    return model_;
}

/**
 **/
boost::shared_ptr<v3d::image::Image> Model::baseColourImage(std::size_t material) const {
    if (material >= baseColours_.size()) {
        return boost::shared_ptr<v3d::image::Image>();
    }
    return baseColours_[material];
}

/**
 **/
const std::vector<std::string>& Model::notes() const {
    return notes_;
}

};  // namespace v3d::asset::media::kind
