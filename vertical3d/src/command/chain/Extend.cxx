/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Extend.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <expected>
#include <optional>
#include <string>

#include "Joints.h"
#include "Made.h"
#include "Stay.h"
#include "Steps.h"
#include "Turns.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::chain {

/**
 **/
Made extend(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& above, const glm::vec3& place) {
    using scene::item::Item;
    const std::string what = "draw joint";
    Steps steps;
    if (isJoint(above) && below(*scene, *above).empty()) {
        const scene::evaluation::Evaluation shown = scene->evaluate();
        const scene::evaluation::Placed seen = shown.placed(above->id());
        const scene::evaluation::Placed own = scene::evaluation::unsolved(*scene, shown).placed(above->id());
        // the place is given where the joint is shown, and the joint turns by its own values
        const glm::vec3 to = own.world == seen.world ? place : glm::vec3(own.world * glm::inverse(seen.world) * glm::vec4(place, 1.0F));
        if (const std::optional<Stay::Move> move = reaching(above, own, to)) {
            const Stay::Made turned = Stay::displace(scene, { *move }, what);
            if (!turned) {
                return std::unexpected(turned.error());
            }
            steps.make(*turned);
        }
    }

    const scene::evaluation::Placed under = above ? scene->evaluate().placed(above->id()) : scene::evaluation::Placed();
    const bool flat = above && (above->kind() == Item::Kind::Joint2D || above->kind() == Item::Kind::Figure);
    const scene::evaluation::Placed::Flat plane = scene::evaluation::planeOf(&under);
    const float volume = glm::determinant(glm::mat3(under.world));
    if (!std::isfinite(volume) || volume == 0.0F) {
        return v3d::type::fail(what + ": " + above->name() + " is scaled to nothing");
    }
    boost::shared_ptr<scene::item::Bone> made;
    if (flat) {
        const glm::vec2 across(glm::inverse(plane.space) * glm::vec4(place, 1.0F));
        const boost::shared_ptr<scene::item::flat::Joint> joint = boost::make_shared<scene::item::flat::Joint>();
        joint->pose({ .rest = { .translation = glm::vec2(glm::inverse(plane.joint) * glm::vec3(across, 1.0F)) } });
        made = joint;
    } else {
        const boost::shared_ptr<scene::item::Joint> joint = boost::make_shared<scene::item::Joint>();
        joint->rest({ .position = glm::vec3(glm::inverse(under.world) * glm::vec4(place, 1.0F)) });
        if (const boost::shared_ptr<scene::item::Joint> upper = scene::item::as<scene::item::Joint>(above)) {
            joint->axis(upper->axis());
        }
        made = joint;
    }
    made->name("Joint");
    made->length(0.0F);
    steps.make(boost::make_shared<Create>(scene, made, "joint", above));
    return Change{ .command = steps.keep(what), .said = "drew the joint " + made->name() + (above ? " beneath " + above->name() : std::string()) };
}

};  // namespace v3d::editor::command::chain
