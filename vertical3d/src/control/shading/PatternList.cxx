/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PatternList.h"

#include <api/material/materialx/Definition.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/Text.h>
#include <vertical3d/src/scene/look/Libraries.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::control::shading {

/**
 **/
std::optional<std::string> PatternList::draw(v3d::ui::Immediate* ui, bool displacement, const v3d::ui::Image& search) {
    if (!scene::look::libraries()) {
        ui->textDisabled("MaterialX's definitions cannot be read");
        return std::nullopt;
    }
    ui->textField("Search", &query_, v3d::ui::Immediate::FieldLook{ .icon = search });
    std::vector<const Definition*> each;
    if (displacement) {
        each = scene::look::definitions().shaders("displacement");
    }
    static const std::vector<const Definition*> patterns = scene::look::definitions().patterns();
    each.insert(each.end(), patterns.begin(), patterns.end());
    return words(query_).empty() ? grouped(ui, each) : found(ui, each);
}

/**
 **/
std::string PatternList::titled(const std::string& group) {
    std::string made = group.empty() ? std::string("other") : group;
    if (made.front() >= 'a' && made.front() <= 'z') {
        made.front() = static_cast<char>(made.front() - 'a' + 'A');
    }
    return made;
}

/**
 **/
std::optional<std::string> PatternList::found(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each) const {
    std::optional<std::string> chosen;
    const std::vector<std::string> wanted = words(query_);
    std::size_t listed = 0;
    std::size_t left = 0;
    for (const Definition* definition : each) {
        const std::string text = lower(definition->category + " " + definition->signature() + " " + definition->group);
        const bool matches = std::ranges::all_of(wanted, [&text](const std::string& word) { return text.find(word) != std::string::npos; });
        if (!matches) {
            continue;
        }
        if (listed == MOST) {
            left++;
            continue;
        }
        listed++;
        if (ui->selectable(definition->category + " " + definition->signature(), false)) {
            chosen = definition->name;
        }
    }
    if (listed == 0) {
        ui->textDisabled("No node has those words");
    } else if (left > 0) {
        ui->textDisabled(std::to_string(left) + " more");
    }
    return chosen;
}

/**
 **/
std::optional<std::string> PatternList::grouped(v3d::ui::Immediate* ui, const std::vector<const Definition*>& each) {
    std::optional<std::string> chosen;
    const auto fold = [this](const std::string& name, bool open) {
        if (open) {
            open_.insert(name);
        } else {
            open_.erase(name);
        }
    };
    for (std::size_t at = 0; at < each.size();) {
        const std::string group = each[at]->terminal.empty() ? each[at]->group : each[at]->terminal;
        const auto within = [&each, &group](std::size_t index) {
            return index < each.size() && (each[index]->terminal.empty() ? each[index]->group : each[index]->terminal) == group;
        };
        bool shown = open_.contains(group);
        ui->heading(titled(group), &shown);
        fold(group, shown);
        ui->pushId(group);
        while (within(at)) {
            // the definitions of one kind of node are beside each other
            const std::string category = each[at]->category;
            std::size_t end = at;
            while (within(end) && each[end]->category == category) {
                end++;
            }
            if (shown && end - at == 1) {
                if (ui->treeRow(category, { .depth = 0 })) {
                    chosen = each[at]->name;
                }
            } else if (shown) {
                const std::string name = group + "/" + category;
                bool unfolded = open_.contains(name);
                // a click on the row folds it as one on its mark does, since a kind of several
                // definitions adds nothing by itself
                if (ui->treeRow(category, { .depth = 0, .open = &unfolded })) {
                    unfolded = !unfolded;
                }
                fold(name, unfolded);
                ui->pushId(category);
                for (std::size_t index = at; unfolded && index < end; index++) {
                    if (ui->treeRow(each[index]->signature(), { .depth = 1 })) {
                        chosen = each[index]->name;
                    }
                }
                ui->popId();
            }
            at = end;
        }
        ui->popId();
    }
    return chosen;
}

};  // namespace v3d::editor::control::shading
