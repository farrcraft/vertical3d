/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mirror.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/constraint/Mirrored.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <string>

#include "Images.h"
#include "Joints.h"
#include "Made.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 **/
Made mirror(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, Across across) {
    const std::string what = "mirror joint";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    Images images(*scene, across);
    scene::Items tops;
    for (const boost::shared_ptr<scene::item::Item>& top : scene->uppermost(*joints)) {
        if (top->kind() == scene::item::Item::Kind::Joint2D && across == Across::Z) {
            return v3d::type::fail(what + ": " + top->name() + " is a 2D joint, which is mirrored across x or y");
        }
        const std::expected<boost::shared_ptr<scene::item::Item>, v3d::type::Failure> made = images.of(top);
        if (!made) {
            return v3d::type::fail(what + ": " + made.error().reason);
        }
        tops.push_back(*made);
    }
    const boost::shared_ptr<Insert> command = boost::make_shared<Insert>(scene, images.entries(), tops, what,
        Insert::Others{ .constraints = constraint::mirrored(scene.get(), images) });
    command->redo();
    const std::size_t count = images.entries().size();
    return Change{ .command = command, .said = "mirrored " + std::to_string(count) + (count == 1 ? " joint" : " joints") + " as " + tops.front()->name() };
}

};  // namespace v3d::editor::command::chain
