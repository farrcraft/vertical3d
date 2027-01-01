/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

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
 * Give a figure of the scene the slots, attachments and skins a command kept for it. The figure's
 * selected points and edges are let go when the numbers of its points name others in the setup it
 * is given. Otherwise its selected edges stay selected by the numbers they have there.
 *
 * @throws std::logic_error when the scene refuses them, since the command worked them out for the
 *         scene as it now stands
 **/
void give(scene::Scene* scene, const scene::item::flat::Figure& figure, const scene::item::flat::Setup& setup);

/**
 * What the slots a change leaves have lost with what it took out. That is the linked meshes that
 * went with their source, what is bound to a joint that went, the clips whose end slot went, and
 * the meshes welded to one that went.
 *
 * @return the sentences to follow what the change did, or nothing when they have lost nothing
 **/
std::string lost(const Held& held);

};  // namespace v3d::editor::command::figure
