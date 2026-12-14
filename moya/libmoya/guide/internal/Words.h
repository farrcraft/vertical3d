/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/guide/Quadtree.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace v3d::moya::guide::internal {

/** The bits of a half of a 64-bit integer. **/
inline constexpr std::uint32_t kHalfBits = 32;

/**
 * Reads the words Field::words() gives, in order, and remembers whether any read ran past their
 * end.
 **/
class Words {
 public:
    explicit Words(std::span<const std::uint32_t> words) : words_(words) {}

    /** The next word, or zero past the end. **/
    std::uint32_t next() {
        if (at_ >= words_.size()) {
            ok_ = false;
            return 0U;
        }
        return words_[at_++];
    }

    /** The next 64-bit integer, its low half first. **/
    std::uint64_t wide() {
        const std::uint64_t low = next();
        return low | (static_cast<std::uint64_t>(next()) << kHalfBits);
    }

    /** A count of 64-bit integers, then each. **/
    std::vector<std::uint64_t> wides() {
        const std::uint32_t count = next();
        std::vector<std::uint64_t> out;
        for (std::uint32_t i = 0; ok_ && i < count; ++i) {
            out.push_back(wide());
        }
        return out;
    }

    /**
     * A quadtree. It is refused unless each child is kernel::guide::kNoNode, or a node after its
     * parent and within the tree.
     **/
    Quadtree tree() {
        const std::uint32_t count = next();
        Quadtree out;
        for (std::uint32_t i = 0; ok_ && i < count; ++i) {
            QuadNode node;
            for (std::uint32_t & child : node.children) {
                child = next();
                ok_ = ok_ && (child == kernel::guide::kNoNode || (child > i && child < count));
            }
            for (std::uint64_t & sum : node.sums) {
                sum = wide();
            }
            out.push_back(node);
        }
        return out;
    }

    /** Whether every read was within the words, and nothing is left over. **/
    bool whole() const {
        return ok_ && at_ == words_.size();
    }

    /** Marks the words as not a field's. **/
    void refuse() {
        ok_ = false;
    }

    /** Whether every read so far was within the words, and none was refused. **/
    bool ok() const {
        return ok_;
    }

 private:
    std::span<const std::uint32_t> words_;
    std::size_t at_ { 0 };
    bool ok_ { true };
};

};  // namespace v3d::moya::guide::internal
