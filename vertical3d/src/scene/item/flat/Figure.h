/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <expected>
#include <map>

#include "Setup.h"

namespace v3d::editor::scene::item::flat {

/**
 * A cut-out figure: painted parts on 2D joints, drawn in one order.
 *
 * Its joints are the 2D joints in an unbroken chain up to it, which the scene's hierarchy says. It
 * can have several with no 2D joint above them. It lies in the plane z = 0 of its own space, and
 * what a joint takes from the joint above it is measured there.
 *
 * It holds its slots, attachments and skins in a Setup. It is drawn and picked as a small box at
 * its origin.
 **/
class Figure final : public Item {
 public:
    static constexpr Kind KIND = Kind::Figure;

    /**
     * A figure with no slots, and a default skin that holds nothing. That skin has no id until the
     * figure is added to a scene, which gives it one.
     **/
    Figure();

    Kind kind() const noexcept override;

    const Setup& setup() const noexcept;

    /**
     * Give the figure other records. It moves revision(), and the revision of each record that is
     * new or differs. Scene::setup() gives them to a figure in a scene, since it can tell whether
     * the joints and images they name are there.
     *
     * @return nothing, or a failure that says why check() refuses the records, which changes
     *         nothing
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> setup(const Setup& setup);

    /**
     * Whether the scene's lights light the figure in a render. Otherwise it shows its own colours,
     * as a new figure does. The setter moves revision().
     **/
    bool lit() const noexcept;
    void lit(bool lit) noexcept;

    /**
     * The item's revision, which counts the changes of its meshes' geometry as well.
     **/
    std::uint64_t revision() const noexcept override;

    /**
     * The revision of one slot, attachment or skin: a number that moves whenever the record
     * changes, and never goes down. A mesh's moves with its geometry. A move in the draw order does
     * not change a slot.
     *
     * @return the record's revision, or 0 for an id the figure has no record of
     **/
    std::uint64_t revisionOf(std::int64_t id) const;

 private:
    Setup setup_;
    bool lit_ = false;
    std::map<std::int64_t, std::uint64_t> revisions_;
    // the changes counted by the geometry of every setup the figure has let go, which keeps
    // revision() from going down when it takes geometry that has changed fewer times
    std::uint64_t released_ = 0;
};

};  // namespace v3d::editor::scene::item::flat
