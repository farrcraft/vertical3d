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
#include <span>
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

    /**
     * The group a definition is listed under. A shader's is the terminal it is for.
     **/
    static const std::string& groupOf(const Definition& definition);

    std::optional<std::string> found(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each) const;
    std::optional<std::string> grouped(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each);

    /**
     * Draw one kind of node: a row that is clicked when it has one definition, or else one that
     * folds out to a row for each.
     * @param group the group the kind is of
     * @param each its definitions, of which there is at least one
     **/
    std::optional<std::string> kind(v3d::ui::Immediate* ui, const std::string& group, std::span<const Definition* const> each);

    /**
     * Keep whether a group or a kind of node is folded out.
     **/
    void fold(const std::string& name, bool open);

    std::string query_;
    // the groups and the kinds of node that are folded out
    std::set<std::string> open_;
};

};  // namespace v3d::editor::control::shading
