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
#include <api/brep/weight/Edit.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

/**
 * A flat strip of four unit squares called Arms, from (0, 0, 0) to (4, 1, 0), bound to a joint
 * called arm.L at (0, 0, 0) and one called arm.R at (4, 0, 0). The points left of the middle are
 * wholly in arm.L, those right of it in arm.R, and the two in the middle half in each. arm.R stands
 * 3 above its bind, so the right of the strip is shown 3 above where it was modelled.
 **/
inline boost::shared_ptr<scene::item::Mesh> arms(const boost::shared_ptr<scene::Scene>& scene) {
    std::vector<std::vector<glm::vec3>> squares;
    for (const float x : { 0.0F, 1.0F, 2.0F, 3.0F }) {
        squares.push_back({ { x, 0.0F, 0.0F }, { x, 1.0F, 0.0F }, { x + 1.0F, 1.0F, 0.0F }, { x + 1.0F, 0.0F, 0.0F } });
    }
    const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(squares), v3d::brep::build::Options{});
    BOOST_REQUIRE(made.has_value());
    const boost::shared_ptr<scene::item::Mesh> mesh = boost::make_shared<scene::item::Mesh>(made->mesh);
    mesh->name("Arms");
    scene->add(mesh);
    std::vector<boost::shared_ptr<scene::item::Joint>> joints;
    for (const auto& [name, x] : std::map<std::string, float>{ { "arm.L", 0.0F }, { "arm.R", 4.0F } }) {
        joints.push_back(boost::make_shared<scene::item::Joint>());
        joints.back()->name(name);
        joints.back()->rest({ .position = glm::vec3(x, 0.0F, 0.0F) });
        scene->add(joints.back());
    }
    const auto bound = command::skin::Change::bind({ .scene = scene, .mesh = mesh }, joints);
    BOOST_REQUIRE(bound.has_value());
    (*bound)->redo();
    v3d::brep::BRep& geometry = *mesh->geometry();
    for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
        const float x = geometry.vertex(point)->point().x;
        const float right = std::clamp((x - 1.0F) / 2.0F, 0.0F, 1.0F);
        BOOST_REQUIRE(v3d::brep::weight::set(geometry, { point }, 0, 1.0F - right, {}).has_value());
        BOOST_REQUIRE(v3d::brep::weight::set(geometry, { point }, 1, right, {}).has_value());
    }
    joints.back()->translation(glm::vec3(0.0F, 3.0F, 0.0F));
    return mesh;
}

/**
 * The point of a mesh's geometry modelled at a place, or an invalid one when there is none.
 **/
inline v3d::brep::Index pointAt(const scene::item::Mesh& mesh, const glm::vec3& place) {
    for (v3d::brep::Index point = 0; point < mesh.geometry()->vertexCount(); point++) {
        if (mesh.geometry()->vertex(point)->point() == place) {
            return point;
        }
    }
    return v3d::brep::INVALID_ID;
}

};  // namespace v3d::editor::test
