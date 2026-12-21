/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::animation::rig::internal {

/**
 * The parts written so far, reusing the parts and the storage a caller's list already held.
 **/
class PartList final {
 public:
    explicit PartList(std::vector<Part>* out) : out_(out) {
    }

    /**
     * @return a cleared part at the end of the list, of a kind and for a slot
     **/
    Part& next(Part::Kind kind, std::uint16_t slot) {
        if (count_ == out_->size()) {
            out_->emplace_back();
        }
        Part& part = (*out_)[count_];
        count_++;
        part.kind = kind;
        part.slot = slot;
        part.attachment = 0;
        part.image = 0;
        part.positions.clear();
        part.uvs.clear();
        part.indices.clear();
        part.colour = glm::vec4(1.0F);
        part.dark.reset();
        part.blend = Slot::Blend::Normal;
        part.outside = false;
        return part;
    }

    /**
     * Take back the last part, for one that could not be made.
     **/
    void drop() {
        count_--;
    }

    /**
     * Trim the caller's list to the parts written.
     **/
    void finish() {
        out_->resize(count_);
    }

 private:
    std::vector<Part>* out_;
    std::size_t count_ = 0;
};

};  // namespace v3d::animation::rig::internal
