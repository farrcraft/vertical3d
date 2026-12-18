/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/CurveKey.h>

#include <optional>

namespace v3d::editor::selection {

/**
 * The key chosen in the graph editor, which every graph editor shows and shares with the
 * commands. It is one key of one curve, or none.
 **/
class ChosenCurveKey final {
 public:
    /**
     * @return the chosen key, or nothing when none is chosen
     **/
    const std::optional<scene::CurveKey>& key() const noexcept;

    /**
     * Choose a key, or none.
     **/
    void choose(const std::optional<scene::CurveKey>& key);

 private:
    std::optional<scene::CurveKey> key_;
};

};  // namespace v3d::editor::selection
