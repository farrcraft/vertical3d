/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace v3d::editor::scene::figure {

/**
 * The place of each record of one kind in one of the engine's lists, and the record at each place.
 *
 * The engine names a joint or a slot by where it is in a list, and the editor names it by its
 * document id.
 **/
class Places final {
 public:
    /**
     * Give a record the next place. One that has a place keeps it.
     *
     * @return the record's place
     **/
    std::size_t add(std::int64_t id);

    /**
     * @return the place of a record, or nothing for one that is not in the list
     **/
    std::optional<std::size_t> of(std::int64_t id) const;

    /**
     * @return each record's id, by its place
     **/
    const std::vector<std::int64_t>& ids() const noexcept;

 private:
    std::vector<std::int64_t> ids_;
    std::map<std::int64_t, std::size_t> places_;
};

};  // namespace v3d::editor::scene::figure
