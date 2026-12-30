/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/image/Image.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * A figure whose parts lie over each other, each in a colour of its own and in a slot of that name.
 * A picture of it then says which part is in front.
 *
 * The image of the green part is half clear. The blue one is a strip that bends with two joints.
 * The figure wears a second skin, which shows a cyan part where the first shows a magenta one. Its
 * arm turns from frame 1 to 3, and the scene is at frame 2. The figure is turned in the world.
 **/
struct Fan : CutOut {
    /** The slots, from the back to the front. **/
    static constexpr const char* SLOTS[] = { "red", "green", "cyan", "blue", "yellow" };

    explicit Fan(const std::string& name) :
        CutOut(name),
        arm(joint("arm", root)) {
        constexpr std::uint8_t ON = 230U;
        constexpr std::uint8_t OFF = 20U;
        image("red.png", plain(glm::u8vec4(ON, OFF, OFF, 255U)));
        image("green.png", half(glm::u8vec4(OFF, ON, OFF, 255U)));
        image("magenta.png", plain(glm::u8vec4(ON, OFF, ON, 255U)));
        image("cyan.png", plain(glm::u8vec4(OFF, ON, ON, 255U)));
        image("blue.png", plain(glm::u8vec4(OFF, OFF, ON, 255U)));
        image("yellow.png", plain(glm::u8vec4(ON, ON, OFF, 255U)));
        arm->pose({ .rest = { .translation = glm::vec2(0.4F, 0.3F) } });
        slot("red", *root, "red.png", { .size = glm::vec2(1.4F, 1.8F) });
        slot("green", *arm, "green.png", { .size = glm::vec2(1.6F, 1.2F) });
        slot("cyan", *root, "magenta.png", { .translation = glm::vec2(-0.3F, 0.7F), .size = glm::vec2(0.9F, 0.7F) });
        slot("blue", *root, "blue.png", { .size = glm::vec2(1.0F, 0.4F) });
        slot("yellow", *arm, "yellow.png", { .translation = glm::vec2(0.5F, 0.2F), .size = glm::vec2(0.5F) });
        bend();
        dress();
        const auto key = [](float frame, float value) {
            return v3d::animation::Curve::Key{ .frame = frame, .value = value, .interpolation = v3d::animation::Curve::Interpolation::Linear };
        };
        BOOST_REQUIRE(scene.curve(arm->id(), "rotation", v3d::animation::Curve({ key(1.0F, 0.0F), key(3.0F, 70.0F) })));
        scene.timeline({ .start = 1, .end = 3, .frame = 2 });
        figure->translation(glm::vec3(-0.2F, -0.1F, 0.2F));
        figure->rotation(glm::quat(glm::radians(glm::vec3(8.0F, 20.0F, 4.0F))));
    }

    /**
     * Hold a picture of the figure to the part that the views have in front, at points of its plane
     * that are well inside a part or well outside every one.
     *
     * @param camera what the picture was taken through
     * @return how many points each slot was in front at
     **/
    std::map<std::string, std::size_t> held(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera) {
        const v3d::editor::view::figure::Posed& posed = figures->of(scene).front();
        const auto front = [&](const glm::vec2& at) {
            const std::optional<std::size_t> part = v3d::editor::view::figure::partAt(posed, at, &figures->images());
            return part ? posed.rig->rig.slots[posed.parts[*part].slot].name : std::string("nothing");
        };
        constexpr float MARGIN = 0.12F;
        constexpr float STEP = 0.06F;
        // eight ways, since the thin tip of an image passes between four
        static constexpr glm::vec2 AROUND[] = { { 1.0F, 0.0F }, { 0.7F, 0.7F }, { 0.0F, 1.0F }, { -0.7F, 0.7F }, { -1.0F, 0.0F }, { -0.7F, -0.7F }, { 0.0F, -1.0F },
            { 0.7F, -0.7F } };
        std::map<std::string, std::size_t> found;
        for (int up = -20; up < 26; up++) {
            for (int across = -20; across < 28; across++) {
                const glm::vec2 at(STEP * static_cast<float>(across), STEP * static_cast<float>(up));
                const std::string wanted = front(at);
                const auto same = [&](const glm::vec2& off) { return front(at + (MARGIN * off)) == wanted; };
                if (!std::ranges::all_of(AROUND, same)) {
                    continue;
                }
                const std::string given = shown(picture, camera, glm::vec3(posed.world * glm::vec4(at, 0.0F, 1.0F)));
                BOOST_CHECK_MESSAGE(given == wanted, "at " << at.x << ", " << at.y << " the picture shows " << given << " and not " << wanted);
                found[wanted]++;
            }
        }
        for (const char* const name : SLOTS) {
            BOOST_CHECK_MESSAGE(found[name] > 5U, name << " is in front at " << found[name] << " points");
        }
        return found;
    }

    /**
     * The colour a picture shows a point of the world in, or nothing for a grey one or a dark one.
     **/
    static std::string shown(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera, const glm::vec3& point) {
        int viewport[4] = { 0, 0, static_cast<int>(picture.width()), static_cast<int>(picture.height()) };
        const glm::ivec2 place(camera.project(point, viewport));
        if (place.x < 0 || place.y < 0 || place.x >= viewport[2] || place.y >= viewport[3]) {
            return "outside";
        }
        const std::size_t pixel = (static_cast<std::size_t>(place.y) * picture.width()) + static_cast<std::size_t>(place.x);
        const std::uint8_t* const colour = picture.data() + (pixel * (picture.bpp() / 8U));
        const int most = std::max({ colour[0], colour[1], colour[2] });
        // a view is cleared to a colour whose strongest channel is 102. A part of which a twentieth
        // is there passes a click, and shows as 60 of 255 on black in a render
        if (most < 110) {
            return "nothing";
        }
        const auto on = [most](std::uint8_t channel) { return channel * 5 > most * 3; };
        static constexpr const char* NAMES[] = { "nothing", "blue", "green", "cyan", "red", "magenta", "yellow", "nothing" };
        return NAMES[(on(colour[0]) ? 4 : 0) + (on(colour[1]) ? 2 : 0) + (on(colour[2]) ? 1 : 0)];
    }

    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> arm;

 private:
    /** Make the blue part a strip that bends from the root to the arm. **/
    void bend() {
        namespace change = v3d::editor::command::figure;
        // the fixture's scene, which outlives the commands
        const change::Change::Subject subject{ .scene = boost::shared_ptr<v3d::editor::scene::Scene>(boost::shared_ptr<void>(), &scene), .figure = figure,
            .slot = "blue", .region = "blue" };
        const auto done = [](const change::Change::Made& made) {
            BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
            (*made)->redo();
        };
        change::Tracing strip;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float along = static_cast<float>(column) * 0.25F;
            strip.points.insert(strip.points.end(), { glm::vec2((along * 1.8F) - 0.6F, -0.1F), glm::vec2((along * 1.8F) - 0.6F, 0.35F) });
            strip.uvs.insert(strip.uvs.end(), { glm::vec2(along, 0.0F), glm::vec2(along, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                strip.triangles.insert(strip.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        done(change::makeMesh(subject, strip));
        done(change::bindRegion(subject, { root, arm }));
        done(change::weighRegion(subject, { .points = { 4, 5 }, .joint = arm, .weight = 0.5F }));
        done(change::weighRegion(subject, { .points = { 6, 7, 8, 9 }, .joint = arm, .weight = 1.0F }));
    }

    /** Give the figure a second skin that has a part of its own in one slot, and have it worn. **/
    void dress() {
        namespace flat = v3d::editor::scene::item::flat;
        const v3d::editor::scene::Scene::Imaged held = scene.add(v3d::editor::scene::image::File{ .id = {}, .name = "cyan.png", .path = "cyan.png",
            .size = glm::uvec2(8U), .pixelsPerUnit = 8.0F, .parts = { { .name = "whole" } } });
        BOOST_REQUIRE(held.has_value());
        const std::int64_t first = scene.nextDocumentId();
        scene.nextDocumentId(first + 2);
        flat::Setup setup = figure->setup();
        const auto slot = std::ranges::find(setup.slots, "cyan", &flat::Slot::name);
        BOOST_REQUIRE(slot != setup.slots.end());
        setup.attachments.push_back({ .id = first, .name = "cyan", .slot = slot->id,
            .shape = flat::Region{ .translation = glm::vec2(-0.2F, 0.6F), .size = glm::vec2(1.1F, 0.6F), .images = { (*held)->parts.front().id } } });
        setup.skins.push_back({ .id = first + 1, .name = "second", .attachments = { first } });
        setup.worn = first + 1;
        const auto given = scene.setup(figure->id(), setup);
        BOOST_REQUIRE_MESSAGE(given.has_value(), (given.has_value() ? std::string() : given.error().reason));
    }
};

};  // namespace v3d::editor::test
