/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <set>
#include <vector>

#include "Attachment.h"
#include "Skin.h"
#include "Slot.h"

namespace v3d::editor::scene::item::flat {

/**
 * What a figure holds beside its joints: its slots, their attachments and its skins.
 *
 * It is a value: a figure holds one, and a change is made by giving the figure another.
 **/
struct Setup final {
    /**
     * What there is for a setup to refer to.
     **/
    struct Around final {
        std::set<std::int64_t> joints;      /**< the document id of each joint of the figure **/
        std::set<std::int64_t> images;      /**< the id of each part of each image file of the scene **/
        std::int64_t next = 1;              /**< the next document id to be given, which is above every id given **/
    };

    std::vector<Slot> slots{};              /**< in the setup draw order, the back first **/
    std::vector<Attachment> attachments{};
    std::vector<Skin> skins{};              /**< the first is the default skin **/

    bool operator==(const Setup& other) const = default;

    /**
     * @return the record of that id, or null when there is none. A change to the setup ends the
     *         pointer
     **/
    const Slot* slot(std::int64_t id) const noexcept;
    const Attachment* attachment(std::int64_t id) const noexcept;
    const Skin* skin(std::int64_t id) const noexcept;

    /**
     * Take out some attachments, with every linked mesh whose source goes, and what the skins hold
     * of them. A slot whose attachment no skin gives it any more shows nothing.
     *
     * @param ids the attachments' ids. An id the setup has no attachment of is left out
     **/
    void withoutAttachments(const std::set<std::int64_t>& ids);

    /**
     * Take out the slots a test takes, with their attachments as withoutAttachments() takes them. A
     * clip that ended at one of them clips to the front of the draw order.
     **/
    void withoutSlots(const std::function<bool(const Slot& slot)>& taken);

    /**
     * Take out the slots that stand on any of these joints, with their attachments as
     * withoutSlots() takes them. An attachment that stays is bound to none of the joints.
     **/
    void withoutJoints(const std::set<std::int64_t>& joints);

    /**
     * Whether the records agree with each other. There is a default skin. Every id is above zero
     * and is one record's alone. Every record has a name, which is unique among the slots and among
     * the skins. An attachment is on a slot there is. A skin holds an attachment once, and no two
     * of one slot with one name. A slot shows a name that a skin gives it. A linked mesh names a
     * mesh of the figure that is not itself linked. A clip ends at another slot of the figure, or
     * at none. Every mesh passes Mesh::check(), and every path Path::check(). A clip and a bounding
     * box are each one polygon. Every number is finite.
     *
     * @return nothing, or a failure that names the record that is wrong
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check() const;

    /**
     * Whether what the records refer to is there as well: each slot's joint, each joint an
     * attachment is bound to, each image, and an id the document has given.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check(const Around& around) const;
};

};  // namespace v3d::editor::scene::item::flat
