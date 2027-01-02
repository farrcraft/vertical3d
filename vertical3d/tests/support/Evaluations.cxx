/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Evaluations.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <bit>
#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

void enter(const scene::Scene& scene, scene::evaluation::Evaluator* evaluator) {
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        evaluator->add(*item);
        evaluator->curves(item->id(), scene.curves(item->id()));
    }
    evaluator->constrain(scene.constraints());
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        if (const boost::shared_ptr<scene::item::Item> above = scene.parent(item->id())) {
            BOOST_REQUIRE(evaluator->parent(item->id(), above->id()).has_value());
        }
    }
}

scene::evaluation::Evaluation scratch(const scene::Scene& scene, float frame) {
    scene::evaluation::Evaluator evaluator(0);
    enter(scene, &evaluator);
    return evaluator.evaluate(frame, scene::evaluation::Evaluator::Edits::LeftOut);
}

std::vector<std::uint32_t> bits(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation) {
    std::vector<std::uint32_t> found;
    const auto take = [&found](float value) { found.push_back(std::bit_cast<std::uint32_t>(value)); };
    const auto takeEach = [&take](const glm::vec3& value) {
        take(value.x);
        take(value.y);
        take(value.z);
    };
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const glm::mat4 world = evaluation.placed(item->id()).world;
        for (int i = 0; i < 16; ++i) {
            take(world[i / 4][i % 4]);
        }
        for (const auto& [path, value] : scene::values(item->kind(), evaluation.pose(*item), glm::vec3(0.0F))) {
            take(value);
        }
        if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
            const boost::shared_ptr<const v3d::brep::BRep> shape = evaluation.shape(*mesh).geometry;
            for (v3d::brep::Index vertex = 0; vertex < shape->vertexCount(); ++vertex) {
                takeEach(shape->vertex(vertex)->point());
            }
            for (v3d::brep::Index face = 0; face < shape->faceCount(); ++face) {
                takeEach(shape->face(face)->normal());
            }
        }
    }
    return found;
}

};  // namespace v3d::editor::test
