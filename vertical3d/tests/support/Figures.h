/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * A scene of one figure with two joints, an arm beneath a body, and an atlas of three parts. The
 * body's slot shows a rectangle of the atlas. The arm's shows the first of a sequence of two, has a
 * dark colour and is additive, and has a second attachment that it does not show. The arm is drawn
 * behind the body.
 **/
struct Puppet final {
    Puppet() :
        Puppet(boost::make_shared<v3d::editor::scene::Scene>()) {
    }

    /**
     * @param into the scene to make it in, which stays the caller's too
     **/
    explicit Puppet(const boost::shared_ptr<v3d::editor::scene::Scene>& into) :
        scene(into),
        figure(boost::make_shared<v3d::editor::scene::item::flat::Figure>()),
        body(joint("body", figure)),
        arm(joint("arm", body)) {
        const v3d::editor::scene::Scene::Imaged held = scene->add(v3d::editor::scene::image::File{ .id = {}, .name = "atlas", .path = "assets/atlas.png",
            .size = glm::uvec2(64U, 32U), .pixelsPerUnit = 50.0F,
            .parts = { { .name = "whole" }, { .name = "torso", .area = v3d::editor::scene::image::Area{ .corner = glm::uvec2(8U, 0U), .size = glm::uvec2(16U, 32U) } },
                { .name = "hand", .area = v3d::editor::scene::image::Area{ .corner = glm::uvec2(48U, 16U), .size = glm::uvec2(16U, 16U) } } } });
        BOOST_REQUIRE(held.has_value());
        atlas = *held;

        namespace flat = v3d::editor::scene::item::flat;
        flat::Setup setup = figure->setup();
        const std::int64_t first = scene->nextDocumentId();
        scene->nextDocumentId(first + 5);
        setup.slots = { { .id = first, .name = "arm", .joint = arm->documentId(), .shows = "wave", .colour = glm::vec4(1.0F, 0.5F, 0.25F, 0.75F),
                            .dark = glm::vec3(0.1F, 0.2F, 0.3F), .blend = flat::Blend::Additive },
            { .id = first + 1, .name = "body", .joint = body->documentId(), .shows = "torso" } };
        setup.attachments = { { .id = first + 2, .name = "torso", .slot = first + 1,
                                  .shape = flat::Region{ .size = glm::vec2(0.3F, 0.6F), .images = { atlas->parts[1].id } } },
            { .id = first + 3, .name = "wave", .slot = first,
                .shape = flat::Region{ .translation = glm::vec2(0.5F, -0.1F), .rotation = 400.0F, .scale = glm::vec2(1.0F, -2.0F), .size = glm::vec2(0.7F, 0.2F),
                    .colour = glm::vec4(0.9F, 0.8F, 0.7F, 0.6F), .images = { atlas->parts[2].id, atlas->parts[0].id }, .shown = 1 } },
            { .id = first + 4, .name = "fist", .slot = first, .shape = flat::Region{ .images = { atlas->parts[2].id } } } };
        setup.skins.front().attachments = { first + 2, first + 3, first + 4 };
        const auto given = scene->setup(figure->id(), setup);
        BOOST_REQUIRE_MESSAGE(given.has_value(), (given.has_value() ? std::string() : given.error().reason));
    }

    /**
     * A new 2D joint of a name beneath an item.
     **/
    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> joint(const std::string& name, const boost::shared_ptr<v3d::editor::scene::item::Item>& parent) const {
        const boost::shared_ptr<v3d::editor::scene::item::flat::Joint> made = boost::make_shared<v3d::editor::scene::item::flat::Joint>();
        made->name(name);
        scene->add(parent);
        scene->add(made);
        BOOST_REQUIRE(scene->parent(made->id(), parent->id()));
        return made;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::flat::Figure> figure;
    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> body;
    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> arm;
    boost::shared_ptr<const v3d::editor::scene::image::File> atlas;
};

};  // namespace v3d::editor::test
