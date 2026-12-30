/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Deformer.h"
#include "Skinning.h"
#include "wrap/Binding.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform {

/**
 * The deformers of one mesh item, in the order they run. Each moves the points the one before it
 * left.
 *
 * It is a value: an item holds one, and a change is made by giving the item another.
 *
 * Each number of each deformer has a path, which a curve drives it by: "deformer.", the
 * deformer's id, a dot and the setting's name, such as "deformer.12.amount". The path holds the
 * id, so it stays the same when the deformer is renamed or moved.
 **/
class Stack final {
 public:
    bool operator==(const Stack& other) const = default;

    const std::vector<Deformer>& deformers() const noexcept;
    bool empty() const noexcept;

    /**
     * @return the deformer of that name, or null when there is none. A change to the stack ends the
     *         pointer
     **/
    const Deformer* named(const std::string& name) const;

    /**
     * Add a deformer to run after the others. A setting it holds no number for takes its initial
     * one.
     *
     * @throws std::invalid_argument when it has no kind, its id is not above 0, or another has its
     *         id or its name
     **/
    void add(Deformer deformer);

    /**
     * Take a deformer out, rename it, switch it on or off, or move it to a place in the order, 0
     * for the first to run. A place past the end is the end. The caller gives a name no other
     * deformer of the stack has.
     *
     * @return false, changing nothing, when no deformer has the id
     **/
    bool remove(std::int64_t id);
    bool rename(std::int64_t id, const std::string& name);
    bool enable(std::int64_t id, bool on);
    bool move(std::int64_t id, std::size_t place);

    /**
     * Give a deformer what it follows.
     *
     * @return false, changing nothing, when no deformer has the id
     **/
    bool follow(std::int64_t id, const Skinning& skinning);

    /**
     * Give a deformer the name of the target it adds.
     *
     * @return false, changing nothing, when no deformer has the id
     **/
    bool aim(std::int64_t id, const std::string& target);

    /**
     * Give a deformer the document id of the item it bends by, or 0 for none.
     *
     * @return false, changing nothing, when no deformer has the id
     **/
    bool refer(std::int64_t id, std::int64_t item);

    /**
     * Give a deformer what binds it to the surface of the item it names, or null for nothing.
     *
     * @return false, changing nothing, when no deformer has the id
     **/
    bool bind(std::int64_t id, const boost::shared_ptr<const wrap::Binding>& binding);

    /**
     * Every number of every deformer with its path, in the order the deformers run.
     **/
    std::vector<std::pair<std::string, float>> numbers() const;

    /**
     * Set the number a path names. A path that names none is ignored.
     **/
    void set(const std::string& path, float value);

    /**
     * @return whether every number is finite and within its setting's range
     **/
    bool valid() const;

    /**
     * @return the stack with every number held within its setting's range
     **/
    Stack clamped() const;

    /**
     * The path of a deformer's setting.
     **/
    static std::string path(std::int64_t id, const std::string& setting);

    /**
     * @return whether a path is of the form a deformer's number has
     **/
    static bool owns(const std::string& path);

 private:
    std::vector<Deformer>::iterator find(std::int64_t id);

    std::vector<Deformer> deformers_;
};

};  // namespace v3d::editor::scene::deform
