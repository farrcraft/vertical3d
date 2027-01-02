/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * Gives the new layers of a file a place in a figure that shows the file.
 *
 * - A layer with a slot tag goes in the slot of that name, and any other in the slot of its own
 *   name when the skin has nothing of that name there. Where there is no such slot it gets one of
 *   its own, directly in front of the slot of the nearest layer behind it in the painting. With
 *   none behind, the slot goes directly behind that of the nearest layer in front.
 * - It lies beside that layer on the figure as it does in the painting, wherever the figure has
 *   that layer now. A new slot stands on the same joint.
 * - A new slot shows the layer when the painting does. A slot the figure had shows what it did.
 **/
class Newcomers final {
 public:
    /**
     * It keeps references to the file, the layers and the parts.
     *
     * @param figure whose joints the slots stand on
     * @param file the file's record with a part for every layer
     * @param layers every layer of the file, from the back to the front
     * @param parts the id of each layer's part
     **/
    Newcomers(const Scene& scene, const item::flat::Figure& figure, const image::File& file, const std::vector<Layer>& layers,
        const std::vector<std::int64_t>& parts);

    /**
     * Add a layer that the figure does not show. The ones behind it are added first.
     *
     * @param layer its index
     * @param next the next document id to give, which is moved past those given
     * @param notes gains a line for the slot the layer went in, and one for each thing the figure
     *        does not show of it as painted
     **/
    void add(std::size_t layer, item::flat::Setup* setup, std::int64_t* next, std::vector<std::string>* notes);

 private:
    /**
     * From the canvas to a joint, by an attachment that shows a layer of the file. The canvas has
     * its middle at the origin, its top up and the file's pixels to a unit.
     **/
    struct Beside final {
        std::int64_t joint = 0;
        glm::mat3 matrix{ 1.0F };
    };

    /**
     * The attachments that show a layer at rest.
     **/
    std::vector<const item::flat::Attachment*> showing(const item::flat::Setup& setup, std::size_t layer) const;

    /**
     * The place of a new slot in the draw order.
     **/
    std::size_t placeFor(const item::flat::Setup& setup, std::size_t layer) const;

    /**
     * What a layer is placed by: a layer in its own slot, or else the nearest behind it, or else
     * the nearest in front.
     * @param slot the slot it goes in, or nullptr for a new one
     * @return nothing when the figure shows no layer that can tell
     **/
    std::optional<Beside> besideOf(const item::flat::Setup& setup, std::size_t layer, const item::flat::Slot* slot) const;

    /**
     * Note what a figure does not show of a layer that was put in a slot.
     * @param added the layer's attachment
     **/
    void note(std::size_t layer, const item::flat::Attachment& added, const item::flat::Slot& slot, item::flat::Setup* setup, std::vector<std::string>* notes) const;

    const image::File& file_;
    const std::vector<Layer>& layers_;
    const std::vector<std::int64_t>& parts_;
    std::string figure_;                            // its name
    std::map<std::int64_t, glm::mat3> rests_;       // from each joint to the figure's plane, with every joint at rest
    std::map<std::int64_t, std::string> joints_;    // each joint's name
    std::int64_t first_ = 0;                        // the figure's first joint
    std::set<std::int64_t> made_;                   // the slots that had no attachment before
};

};  // namespace v3d::editor::scene::exchange::painted::again
