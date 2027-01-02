/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

/**
 * A leg of three joints beneath a hip, with a goal for its foot and a knee to bend towards, a
 * camera and a prop.
 **/
struct Leg final {
    boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    boost::shared_ptr<v3d::editor::scene::item::Joint> hip = joint("Hip", nullptr);
    boost::shared_ptr<v3d::editor::scene::item::Joint> thigh = joint("Thigh.L", hip);
    boost::shared_ptr<v3d::editor::scene::item::Joint> shin = joint("Shin.L", thigh);
    boost::shared_ptr<v3d::editor::scene::item::Joint> foot = joint("Foot.L", shin);
    boost::shared_ptr<v3d::editor::scene::item::Group> goal = group("Goal.L");
    boost::shared_ptr<v3d::editor::scene::item::Group> knee = group("Knee");
    boost::shared_ptr<v3d::editor::scene::item::Group> prop = group("Prop");
    boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();

    Leg() {
        camera->name("Camera");
        scene->add(camera);
    }

    /**
     * IK on the thigh and the shin.
     **/
    v3d::editor::scene::constraint::Constraint ik() const {
        return { .name = "Leg.L", .kind = v3d::editor::scene::constraint::kindNamed("ik"), .items = { thigh->documentId(), shin->documentId() },
            .target = goal->documentId(), .pole = knee->documentId() };
    }

    v3d::editor::scene::constraint::Constraint aim() const {
        return { .name = "Look", .kind = v3d::editor::scene::constraint::kindNamed("aim"), .items = { camera->documentId() }, .target = foot->documentId() };
    }

    v3d::editor::scene::constraint::Constraint parent() const {
        return { .name = "Held", .kind = v3d::editor::scene::constraint::kindNamed("parent"), .items = { prop->documentId() }, .target = foot->documentId() };
    }

    /**
     * Add a constraint, and give back its id.
     **/
    std::int64_t add(const v3d::editor::scene::constraint::Constraint& wanted) const {
        const auto made = v3d::editor::command::constraint::Change::add(scene, wanted);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made.has_value() ? std::string() : made.error().reason));
        (*made)->redo();
        return scene->constraints().constraints().back().id;
    }

    /**
     * Key one number of an item at two frames.
     **/
    void key(const v3d::editor::scene::item::Item& item, const std::string& path) const {
        v3d::animation::Curve curve;
        curve.set(1.0F, 0.0F);
        curve.set(9.0F, 1.0F);
        BOOST_REQUIRE(scene->curve(item.id(), path, curve));
    }

    /**
     * The names of the constraints, in order.
     **/
    std::vector<std::string> names() const {
        std::vector<std::string> found;
        for (const v3d::editor::scene::constraint::Constraint& each : scene->constraints().constraints()) {
            found.push_back(each.name);
        }
        return found;
    }

    static std::string weight(std::int64_t id) {
        return v3d::editor::scene::constraint::List::path(id, "weight");
    }

 private:
    boost::shared_ptr<v3d::editor::scene::item::Joint> joint(const std::string& name, const boost::shared_ptr<v3d::editor::scene::item::Item>& above) const {
        const boost::shared_ptr<v3d::editor::scene::item::Joint> made = boost::make_shared<v3d::editor::scene::item::Joint>();
        made->name(name);
        made->rest({ .position = glm::vec3(1.0F, 0.25F, 0.5F) });
        scene->add(made);
        if (above) {
            BOOST_REQUIRE(scene->parent(made->id(), above->id()));
        }
        return made;
    }

    boost::shared_ptr<v3d::editor::scene::item::Group> group(const std::string& name) const {
        const boost::shared_ptr<v3d::editor::scene::item::Group> made = boost::make_shared<v3d::editor::scene::item::Group>();
        made->name(name);
        scene->add(made);
        return made;
    }
};

};  // namespace v3d::editor::test
