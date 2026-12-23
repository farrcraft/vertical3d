/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/materialx/Definition.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace v3d::editor::control::shading {

/**
 * The list a pattern node is added from: MaterialX's definitions, under a heading for each of its
 * groups. Each kind of node is a row, which folds out to one for each choice of types.
 *
 * Words typed over the list leave the definitions that have every one of them in their name or
 * their group.
 **/
class PatternList final {
 public:
    /**
     * Draw the list at the pen.
     *
     * @param displacement whether the shaders of a displacement are listed too, as for a material
     *        that has none
     * @param search the picture that leads the field the words are typed in
     * @return the name of the definition clicked, or none
     **/
    std::optional<std::string> draw(v3d::ui::Immediate* ui, bool displacement, const v3d::ui::Image& search);

 private:
    using Definition = v3d::material::materialx::Definition;

    /**
     * The most definitions a search lists.
     **/
    static constexpr std::size_t MOST = 60;

    static std::string titled(const std::string& group);

    std::optional<std::string> found(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each) const;
    std::optional<std::string> grouped(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each);

    std::string query_;
    // the groups and the kinds of node that are folded out
    std::set<std::string> open_;
};

};  // namespace v3d::editor::control::shading
