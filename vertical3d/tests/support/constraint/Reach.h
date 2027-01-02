/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * An arm of the joints Upper, Fore and Hand, bent at the elbow, with a Goal within its reach and a
 * Cup that stands away from it, turned and scaled. They are in the scene in that order.
 **/
struct Reach final {
    explicit Reach(const boost::shared_ptr<scene::Scene>& into) :
        scene(into),
        upper(joint("Upper", glm::vec3(0.0F, 3.0F, 0.0F), nullptr)),
        fore(joint("Fore", glm::vec3(2.0F, 0.0F, 0.0F), upper)),
        hand(joint("Hand", glm::vec3(2.0F, 0.0F, 0.0F), fore)),
        goal(group("Goal", { .position = glm::vec3(2.5F, 1.5F, 0.75F), .rotation = turn(50.0F) })),
        cup(group("Cup", { .position = glm::vec3(5.0F, 0.0F, 1.0F), .rotation = turn(-70.0F), .scale = glm::vec3(1.0F, 2.0F, 0.5F) })) {
        fore->rotation(turn(-30.0F));
        scene->deselect();
    }

    static glm::quat turn(float degrees) {
        return glm::angleAxis(glm::radians(degrees), glm::normalize(glm::vec3(0.3F, -0.2F, 1.0F)));
    }

    boost::shared_ptr<scene::item::Group> group(const std::string& name, const v3d::type::Transform& placement) const {
        const boost::shared_ptr<scene::item::Group> made = boost::make_shared<scene::item::Group>();
        made->name(name);
        made->placement(placement);
        scene->add(made);
        return made;
    }

    /** Where an item is shown in the world. **/
    glm::mat4 world(const boost::shared_ptr<scene::item::Item>& item) const {
        return scene->evaluate().placed(item->id()).world;
    }

    /** Where the arm ends, which is its wrist. **/
    glm::vec3 end() const {
        return { world(fore) * glm::vec4(fore->tip(), 1.0F) };
    }

    /**
     * How far apart two places are, by the corner that is moved the most.
     **/
    static float apart(const glm::mat4& one, const glm::mat4& other) {
        float most = 0.0F;
        for (glm::length_t column = 0; column < 4; column++) {
            most = glm::max(most, glm::distance(one[column], other[column]));
        }
        return most;
    }

    /**
     * Check that the arm reaches for the goal and the hand holds the cup, by moving the goal.
     **/
    void checkHolds() const {
        constexpr float NEAR = 1e-3F;
        const auto held = [this]() { return glm::inverse(world(hand)) * world(cup); };
        const glm::mat4 before = held();
        const glm::vec3 from = end();
        const glm::vec3 was = goal->translation();
        goal->translation(was + glm::vec3(-0.5F, 0.75F, -0.25F));
        BOOST_CHECK_SMALL(glm::distance(end(), from + glm::vec3(-0.5F, 0.75F, -0.25F)), NEAR);
        BOOST_CHECK_SMALL(apart(held(), before), NEAR);
        goal->translation(was);
    }

    boost::shared_ptr<scene::Scene> scene;
    boost::shared_ptr<scene::item::Joint> upper;
    boost::shared_ptr<scene::item::Joint> fore;
    boost::shared_ptr<scene::item::Joint> hand;
    boost::shared_ptr<scene::item::Group> goal;
    boost::shared_ptr<scene::item::Group> cup;

 private:
    boost::shared_ptr<scene::item::Joint> joint(const std::string& name, const glm::vec3& place, const boost::shared_ptr<scene::item::Item>& above) const {
        const boost::shared_ptr<scene::item::Joint> made = boost::make_shared<scene::item::Joint>();
        made->name(name);
        made->rest({ .position = place });
        made->length(2.0F);
        scene->add(made);
        if (above) {
            BOOST_REQUIRE(scene->parent(made->id(), above->id()));
        }
        return made;
    }
};

};  // namespace v3d::editor::test
