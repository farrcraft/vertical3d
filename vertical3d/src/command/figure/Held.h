/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <boost/shared_ptr.hpp>

/**
 * The changes to a cut-out figure's slots, attachments and skins, and to the image files they show.
 **/
namespace v3d::editor::command::figure {

/**
 * What a figure holds beside its joints, before a change and after it.
 **/
struct Held final {
    boost::shared_ptr<scene::item::flat::Figure> figure;
    scene::item::flat::Setup before{};
    scene::item::flat::Setup after{};
};

/**
 * Give a figure of the scene the slots, attachments and skins a command kept for it.
 *
 * @throws std::logic_error when the scene refuses them, since the command worked them out for the
 *         scene as it now stands
 **/
void give(scene::Scene* scene, const scene::item::flat::Figure& figure, const scene::item::flat::Setup& setup);

};  // namespace v3d::editor::command::figure
