/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Constraint.h"

namespace v3d::editor::scene::constraint {

/**
 * The constraints of a scene, in the order they are solved. Each reads what the ones before it
 * left.
 *
 * It is a value: the scene holds one, and a change is made by giving the scene another.
 *
 * Each number of each constraint has a path, which a curve drives it by: "constraint.", the
 * constraint's id, a dot and the setting's name, such as "constraint.12.weight". The path holds the
 * id, so it stays the same when the constraint is renamed or moved.
 **/
class List final {
 public:
    bool operator==(const List& other) const = default;

    const std::vector<Constraint>& constraints() const noexcept;
    bool empty() const noexcept;

    /**
     * @return the constraint of that id or that name, or null when there is none. A change to the
     *         list ends the pointer
     **/
    const Constraint* at(std::int64_t id) const;
    const Constraint* named(const std::string& name) const;

    /**
     * Add a constraint to be solved after the others. A setting it holds no number for takes its
     * initial one.
     *
     * @throws std::invalid_argument when it has no kind, its id is not above 0, or another has its
     *         id or its name
     **/
    void add(Constraint constraint);

    /**
     * Take a constraint out, or move it to a place in the order, 0 for the first to be solved. A
     * place past the end is the end.
     *
     * @return false, changing nothing, when no constraint has the id
     **/
    bool remove(std::int64_t id);
    bool reorder(std::int64_t id, std::size_t place);

    /**
     * Put a constraint in the place of the one that has its id.
     *
     * @return false, changing nothing, when no constraint has the id
     **/
    bool replace(const Constraint& constraint);

    /**
     * Set the number a path names. A path that names none is ignored.
     **/
    void set(const std::string& path, float value);

    /**
     * The path of a constraint's setting.
     **/
    static std::string path(std::int64_t id, const std::string& setting);

    /**
     * @return whether a path is of the form a constraint's number has
     **/
    static bool owns(const std::string& path);

 private:
    std::vector<Constraint>::iterator find(std::int64_t id);

    std::vector<Constraint> constraints_;
};

};  // namespace v3d::editor::scene::constraint
