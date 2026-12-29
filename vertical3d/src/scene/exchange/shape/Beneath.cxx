/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Beneath.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Bending.h>
#include <vertical3d/src/scene/exchange/Deformed.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <tuple>
#include <unordered_set>
#include <vector>

#include "Written.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::shape {

namespace {

/**
 * The frame where the weight of a blend shape is furthest from zero, and the first of several.
 **/
std::size_t strongest(const Bending& bending, std::size_t place) {
    std::size_t found = 0;
    float most = 0.0F;
    for (std::size_t frame = 0; frame < bending.frames().size(); frame++) {
        const float weight = std::fabs(bending.at(frame).deformers()[place].numbers.at(deform::Blend::WEIGHT));
        if (weight > most) {
            most = weight;
            found = frame;
        }
    }
    return found;
}

};  // namespace

/**
 **/
Bending::Bent beneath(const Bending& bending, const Skinned& skinned, const Baking& baking) {
    const std::vector<deform::Deformer>& deformers = bending.stack().deformers();
    Bending::Bent made{ .stack = bending.stack(), .geometry = bending.geometry() };
    made.stack.enable(deformers[skinned.place].id, false);
    if (skinned.after.empty()) {
        return made;
    }
    const v3d::brep::BRep& own = *bending.geometry();
    const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>(own);
    for (const std::string& target : deform::targetsOf(own.attributes())) {
        deform::removeTarget(&geometry->attributes(), target);
    }
    // the names are free and each point has an offset, so no target added here is refused
    std::unordered_set<std::string> taken;
    for (std::size_t place = 0; place < skinned.place; place++) {
        const deform::Deformer& deformer = deformers[place];
        if (deformer.on && deformer.kind->blends() && taken.insert(deformer.target).second) {
            std::ignore = deform::addTarget(geometry.get(), deformer.target, *deform::targetNamed(own.attributes(), deformer.target));
        }
    }
    std::map<std::size_t, std::vector<glm::dmat3>> met;     // by frame, what the skin does to offsets
    for (const std::size_t place : skinned.after) {
        const deform::Deformer& deformer = deformers[place];
        const std::size_t frame = strongest(bending, place);
        auto turned = met.find(frame);
        if (turned == met.end()) {
            turned = met.emplace(frame, Written(bending, skinned.place, frame, baking).offsets()).first;
        }
        deform::PerPoint offsets = *deform::targetNamed(own.attributes(), deformer.target);
        for (std::size_t point = 0; point < offsets.size(); point++) {
            offsets[point] = glm::vec3(deform::undone(turned->second[point], glm::dvec3(offsets[point]), FLAT));
        }
        const std::string name = Scene::unused(deformer.target, taken);
        taken.insert(name);
        std::ignore = deform::addTarget(geometry.get(), name, offsets);
        made.stack.aim(deformer.id, name);
    }
    made.geometry = geometry;
    return made;
}

/**
 **/
float furthest(Bending* bending, const Skinned& skinned, const Deformed& written, const Baking& baking, float rate) {
    const std::vector<glm::vec3> rest = deform::pointsOf(*written.rest);
    double most = 0.0;
    for (std::size_t frame = 0; frame < bending->frames().size(); frame++) {
        std::vector<glm::vec3> points = rest;
        const std::vector<float> weights = written.weightKeys ? interchange::sample(*written.weightKeys, bending->frames()[frame] / rate) : written.weights;
        for (std::size_t target = 0; target < weights.size(); target++) {
            for (std::size_t point = 0; point < points.size(); point++) {
                points[point] += written.targets[target].points[point] * weights[target];
            }
        }
        Written(*bending, skinned.place, frame, baking).bend(&points);

        const Bending::Geometry shown = bending->shape(bending->at(frame), frame);
        const glm::dmat3 world(bending->world(skinned.place, 0, frame).value_or(glm::mat4(1.0F)));
        for (std::size_t point = 0; point < points.size(); point++) {
            const glm::dvec3 place(shown->vertex(static_cast<v3d::brep::Index>(point))->point());
            most = std::max(most, glm::length(world * (glm::dvec3(points[point]) - place)));
        }
    }
    return static_cast<float>(most);
}

};  // namespace v3d::editor::scene::exchange::shape
