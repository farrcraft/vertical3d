/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * An arm of three joints along x, called shoulder.L, elbow.L and wrist.L, each 2 beyond the last,
 * beneath one called spine that stands at (1, 0, 0). The bone of each arm joint is as long as the
 * arm is there. A strip of squares called Sleeve lies along it, and is bound to the arm.
 *
 * The arm is posed after the bind: it is turned at the shoulder and at the elbow, and the elbow is
 * stretched. The sleeve is shown away from where it was modelled.
 **/
struct Limb final {
    explicit Limb(const boost::shared_ptr<scene::Scene>& into) :
        scene(into),
        spine(joint("spine", glm::vec3(1.0F, 0.0F, 0.0F), nullptr)),
        shoulder(joint("shoulder.L", glm::vec3(1.0F, 0.0F, 0.0F), spine)),
        elbow(joint("elbow.L", glm::vec3(2.0F, 0.0F, 0.0F), shoulder)),
        wrist(joint("wrist.L", glm::vec3(2.0F, 0.0F, 0.0F), elbow)) {
        std::vector<std::vector<glm::vec3>> squares;
        for (const float x : { 2.0F, 3.0F, 4.0F, 5.0F, 6.0F }) {
            squares.push_back({ { x, -0.5F, 0.0F }, { x + 1.0F, -0.5F, 0.0F }, { x + 1.0F, 0.5F, 0.0F }, { x, 0.5F, 0.0F } });
        }
        const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(squares), v3d::brep::build::Options{});
        BOOST_REQUIRE(made.has_value());
        sleeve = boost::make_shared<scene::item::Mesh>(made->mesh);
        sleeve->name("Sleeve");
        scene->add(sleeve);
        const auto bound = command::skin::Change::bind({ .scene = scene, .mesh = sleeve }, { shoulder, elbow, wrist });
        BOOST_REQUIRE(bound.has_value());
        (*bound)->redo();
        shoulder->rotation(turn(20.0F));
        elbow->rotation(turn(35.0F));
        elbow->scale(glm::vec3(1.25F, 1.0F, 1.0F));
        scene->deselect();
    }

    static glm::quat turn(float degrees) {
        return glm::angleAxis(glm::radians(degrees), glm::normalize(glm::vec3(0.2F, 0.3F, 1.0F)));
    }

    boost::shared_ptr<scene::item::Joint> joint(const std::string& name, const glm::vec3& place, const boost::shared_ptr<scene::item::Item>& parent) const {
        const boost::shared_ptr<scene::item::Joint> made = boost::make_shared<scene::item::Joint>();
        made->name(name);
        made->rest({ .position = place });
        made->length(2.0F);
        scene->add(made);
        if (parent) {
            BOOST_REQUIRE(scene->parent(made->id(), parent->id()));
        }
        return made;
    }

    /** Every point of the sleeve where it is shown in the world. **/
    std::vector<glm::vec3> points() const {
        const scene::evaluation::Evaluation shown = scene->evaluate();
        const scene::evaluation::Shape shape = shown.shape(*sleeve);
        const glm::mat4 world = shown.placed(sleeve->id()).world;
        std::vector<glm::vec3> made;
        made.reserve(shape.geometry->vertexCount());
        for (v3d::brep::Index point = 0; point < shape.geometry->vertexCount(); point++) {
            made.emplace_back(world * glm::vec4(shape.geometry->vertex(point)->point(), 1.0F));
        }
        return made;
    }

    glm::vec3 at(const scene::item::Item& item) const {
        return { scene->evaluate().placed(item.id()).world[3] };
    }

    boost::shared_ptr<scene::Scene> scene;
    boost::shared_ptr<scene::item::Joint> spine;
    boost::shared_ptr<scene::item::Joint> shoulder;
    boost::shared_ptr<scene::item::Joint> elbow;
    boost::shared_ptr<scene::item::Joint> wrist;
    boost::shared_ptr<scene::item::Mesh> sleeve;
};

/**
 * How far apart the two points of each pair are at most.
 **/
inline float apart(const std::vector<glm::vec3>& first, const std::vector<glm::vec3>& second) {
    BOOST_REQUIRE_EQUAL(first.size(), second.size());
    float most = 0.0F;
    for (std::size_t each = 0; each < first.size(); each++) {
        most = std::max(most, glm::distance(first[each], second[each]));
    }
    return most;
}

};  // namespace v3d::editor::test
