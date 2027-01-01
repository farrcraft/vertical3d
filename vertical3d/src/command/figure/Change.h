/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <array>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Held.h"
#include "Records.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

/**
 * A change to a figure's slots, attachments and skins, with the image files it adds or reads again.
 *
 * It holds the figure's whole setup from before the change and from after it, and undo and redo
 * give the figure either. An image file it added goes with an undo. A file is named by its whole
 * path in the command, and as the project names it in the scene. A change that says what it leaves
 * selected gives the figure its earlier selection back when it is undone.
 *
 * The functions of Slots.h, Regions.h, Meshes.h, Outlines.h and Skins.h make one. Each leaves what
 * the scene holds as it is, and redo() makes the change. A new record takes the document's next id
 * when the change is made up.
 **/
class Change final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Change>, v3d::type::Failure>;

    /**
     * Which figure a change is to, and which of its slots, of that slot's regions and of its
     * skins, by name.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<scene::item::flat::Figure> figure;
        std::string slot{};
        std::string region{};

        /**
         * The skin that holds the region, or that takes what the change adds. Empty, the region is
         * the one the figure shows or else any other of its name, and the default skin takes what
         * is added.
         **/
        std::string skin{};
    };

    /**
     * What a change makes of the figure, starting from the figure as it is.
     **/
    struct Draft final {
        /**
         * The points of one attachment that the change leaves selected, and no other part of the
         * figure.
         **/
        struct Chosen final {
            std::int64_t attachment = 0;            /**< its id **/
            std::vector<v3d::brep::Index> points{}; /**< as outline::Spot numbers them **/
        };

        scene::item::flat::Setup setup;
        std::int64_t next;                          /**< the next document id to give a new record **/
        std::string said{};                         /**< what the change did, in words **/
        std::vector<Records::Change> images{};
        std::int64_t skin = 0;                      /**< the id of the skin the subject names, or 0 for none **/
        std::optional<Chosen> chosen{};             /**< what is then selected, or nothing for the parts give() leaves **/

        /**
         * A name for an attachment of a slot, made unique as Scene::unused() makes it. It is taken
         * when an attachment of the slot has it that shares a skin with this one, or that is in no
         * skin.
         * @param id the attachment it is for, whose own name is free, or 0 for one that add() adds
         **/
        std::string available(std::int64_t slot, const std::string& wanted, std::int64_t id) const;

        /**
         * Add an attachment to a slot, and to the skin the subject names or the default one.
         * @return its name, which available() makes
         **/
        std::string add(std::int64_t slot, const std::string& wanted, const scene::item::flat::Attachment::Shape& shape);
    };

    /**
     * Work out a change.
     * @return nothing, or why there is none
     **/
    using Edit = std::function<std::expected<void, v3d::type::Failure>(Draft* draft)>;

    /**
     * The same for a slot, or a region, that the figure has.
     **/
    using SlotEdit = std::function<std::expected<void, v3d::type::Failure>(Draft* draft, scene::item::flat::Slot* slot)>;
    using RegionEdit = std::function<std::expected<void, v3d::type::Failure>(Draft* draft, scene::item::flat::Slot* slot, scene::item::flat::Attachment* region)>;

    /**
     * Make a change. The welds of every mesh the edit reaches are applied after it, so a seam stays
     * closed whatever the edit does to either mesh. It is refused when the figure has no skin the
     * subject names, when the edit refuses it, or when the setup it makes does not agree with
     * itself.
     *
     * @param project the project the scene is in, which a change with images needs and any other
     *        can leave out
     * @param name what the change is called, which begins a refusal
     **/
    [[nodiscard]] static Made make(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name, const Edit& edit);

    /**
     * Make a change to the slot a subject names, or to its region. It is refused as well when the
     * figure has no such slot, or the slot no such region in the skin the subject names.
     **/
    [[nodiscard]] static Made ofSlot(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name,
        const SlotEdit& edit);
    [[nodiscard]] static Made ofRegion(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name,
        const RegionEdit& edit);

    /**
     * The region a subject names in a setup of its figure, as ofRegion() finds it.
     * @return the region, which a change to the setup ends, or why there is none
     **/
    [[nodiscard]] static std::expected<scene::item::flat::Attachment*, v3d::type::Failure> regionOf(scene::item::flat::Setup* setup, const Subject& subject);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return what the change did, in words, or that it changes nothing
     **/
    const std::string& said() const noexcept;

 private:
    Change(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name);

    /**
     * The kinds of part a figure has.
     **/
    static constexpr std::array PARTS{ scene::item::Component::Vertex, scene::item::Component::Edge, scene::item::Component::Handle };

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<const store::Project> project_;
    std::string name_;
    std::string said_;
    Held held_;
    std::vector<Records::Change> images_;
    std::optional<Draft::Chosen> chosen_;
    std::array<std::vector<v3d::brep::Index>, PARTS.size()> selected_;      // what was, for each of PARTS
};

};  // namespace v3d::editor::command::figure
