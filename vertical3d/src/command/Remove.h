/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/constraint/Held.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Items deleted, with everything beneath them.
 *
 * A joint takes the slots on it out of its figure, with their attachments and what the skins hold
 * of them. A mesh linked to one of these goes too, and a mesh that was bound to the joint no
 * longer is. A skin of a mesh item that stays gives up the joints that go, and their weight groups
 * follow none. A deformer of a mesh item that stays, which bends by an item that goes, is left
 * with none. A constraint that poses an item that goes is taken out. One that only reads such an
 * item stays, and is idle. The materials and the image files stay in the scene. An undo puts every
 * item back in its place in the scene's order, beneath its parent and with its curves. It gives
 * the figures their slots, the skins their joints and the other deformers their items again, and
 * puts the constraints back. The items deleted are then the selection.
 **/
class Remove final : public Command {
 public:
    /**
     * @param items what to delete. One beneath another of them goes with it, and one that is not
     *        in the scene is left out
     **/
    Remove(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether nothing is deleted
     **/
    bool empty() const noexcept;

    /**
     * @return how many items go, those beneath the ones given included
     **/
    std::size_t size() const noexcept;

    /**
     * @return how many slots go from figures that stay
     **/
    std::size_t slots() const noexcept;

    /**
     * @return the sentences to follow what the change did: what figure::lost() says of the figures
     *         that stay, the mesh items whose skins gave up a joint, and those whose deformers
     *         gave up the item they bend by. Then come the constraints that were taken out, and
     *         those left idle
     **/
    std::string lost() const;

 private:
    /** One item, its place in the scene's order, its parent and its curves. **/
    struct Entry {
        boost::shared_ptr<scene::item::Item> item;
        std::size_t place = 0;
        boost::shared_ptr<scene::item::Item> parent;
        scene::Curves curves;
    };

    boost::shared_ptr<scene::Scene> scene_;
    // the items deleted by name, which take the others along
    scene::Items tops_;
    // in the scene's order, so that each place is right once those before it are back
    std::vector<Entry> entries_;
    std::vector<figure::Held> figures_;
    std::vector<skin::Held> meshes_;
    constraint::Held constraints_;
    // the names of the constraints that go, and of those left with nothing to read
    std::string unposed_;
    std::string idle_;
};

};  // namespace v3d::editor::command
