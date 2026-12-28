/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The changes to the bones of joints, 2D or not.
 **/
namespace v3d::editor::command::figure::bone {

/**
 * A change of how far the bones of joints run. Nothing beneath a joint moves with it, since the
 * rest of a joint says where it stands and not the bone it is at the end of.
 **/
class Length final : public Command {
 public:
    using Bones = std::vector<boost::shared_ptr<scene::item::Bone>>;

    /**
     * @return an item as the bone it is, or an empty pointer for an item that is not a joint
     **/
    static boost::shared_ptr<scene::item::Bone> boneOf(const boost::shared_ptr<scene::item::Item>& item);

    /**
     * @param bones the joints. One that has the length already is left alone
     * @param length a length Bone::valid() takes
     **/
    Length(const Bones& bones, float length);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether every joint has the length already
     **/
    bool empty() const noexcept;

 private:
    /**
     * A joint, and the length it had.
     **/
    struct Held final {
        boost::shared_ptr<scene::item::Bone> bone;
        float before = 0.0F;
    };

    std::vector<Held> held_;
    float length_;
};

};  // namespace v3d::editor::command::figure::bone
