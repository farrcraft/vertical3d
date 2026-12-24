/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Graph.h"

#include <api/ui/Immediate.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Painter.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::ui::graph {

/**
 **/
const std::set<Graph::NodeId>& Graph::selection() const noexcept {
    return selection_;
}

/**
 **/
void Graph::select(const std::set<NodeId>& nodes) {
    selection_ = nodes;
}

/**
 **/
const glm::vec2& Graph::pan() const noexcept {
    return pan_;
}

/**
 **/
void Graph::pan(const glm::vec2& corner) noexcept {
    pan_ = corner;
}

/**
 **/
void Graph::centre() noexcept {
    centre_ = true;
}

/**
 **/
bool Graph::cancel() noexcept {
    const bool dragging = drag_ != Drag::None;
    if (drag_ == Drag::Pan) {
        pan_ = grabbed_;
    }
    drag_ = Drag::None;
    travelled_ = false;
    offset_ = glm::vec2(0.0F);
    taken_.reset();
    return dragging;
}

/**
 **/
Graph::Edits Graph::draw(Immediate* ui, const std::string& id, const Model& model, const Look& look) {
    Edits edits;
    edits.selected = prune(model);
    const Immediate::Surface surface = ui->surface(id, look.height);
    if (surface.max.x <= surface.min.x || surface.max.y <= surface.min.y) {
        return edits;
    }
    Frame frame{.ui = ui, .model = &model, .look = &look, .min = surface.min, .max = surface.max};
    for (const Node& node : model.nodes) {
        frame.sizes.push_back(measure(ui, node));
    }
    const float scale = ui->scale();
    if (centre_ && !model.nodes.empty()) {
        glm::vec2 low = model.nodes.front().position;
        glm::vec2 high = low;
        for (std::size_t i = 0; i < model.nodes.size(); i++) {
            low = glm::min(low, model.nodes[i].position);
            high = glm::max(high, model.nodes[i].position + (frame.sizes[i] / scale));
        }
        pan_ = (low + high - ((frame.max - frame.min) / scale)) * 0.5F;
        centre_ = false;
    }

    // a press that is no longer held came up while the graph was not drawn
    if (drag_ != Drag::None && !surface.held) {
        cancel();
    }
    if (surface.pressed) {
        press(frame, surface.cursor, &edits);
    }
    const bool ended = drag_ != Drag::None && surface.released;
    if (drag_ != Drag::None) {
        follow(frame, surface);
        if (ended) {
            release(frame, surface.cursor, &edits);
        }
    } else if (surface.wheel != 0.0F) {
        pan_.y -= surface.wheel * WHEEL_ROWS * ui->dressing().lineHeight / scale;
    }

    ui->clip(frame.min, frame.max);
    ui->fill(frame.min, frame.max, ui->dressing().track);
    drawGrid(frame);
    drawLinks(frame, surface.cursor);
    for (std::size_t i = 0; i < model.nodes.size(); i++) {
        drawNode(frame, i);
    }
    ui->unclip();
    if (ended) {
        // the pan a drag reached is kept, so it is not cancelled
        drag_ = Drag::None;
        cancel();
    }
    return edits;
}

/**
 **/
bool Graph::prune(const Model& model) {
    std::set<NodeId> there;
    for (const Node& node : model.nodes) {
        there.insert(node.id);
    }
    const std::size_t gone = std::erase_if(selection_, [&there](NodeId node) { return !there.contains(node); });
    if (drag_ == Drag::Move && !there.contains(pressed_)) {
        cancel();
    }
    if (drag_ == Drag::Link) {
        const bool lost = taken_ && std::ranges::find(model.links, *taken_) == model.links.end();
        if (lost || !there.contains(fixed_.end.node)) {
            cancel();
        }
    }
    return gone > 0;
}

/**
 **/
glm::vec2 Graph::measure(Immediate* ui, const Node& node) {
    const paint::Dressing& dress = ui->dressing();
    float wide = std::max(dress.lineHeight * LEAST_WIDTH, ui->measure(node.title) + (dress.padding * 2.0F));
    const std::size_t rows = std::max(node.inputs.size(), node.outputs.size());
    for (std::size_t i = 0; i < rows; i++) {
        const float left = i < node.inputs.size() ? ui->measure(node.inputs[i].name) : 0.0F;
        const float right = i < node.outputs.size() ? ui->measure(node.outputs[i].name) : 0.0F;
        wide = std::max(wide, left + right + (dress.padding * NAME_ROOM));
    }
    return { wide, dress.barHeight + (dress.lineHeight * static_cast<float>(rows)) + dress.spacing };
}

/**
 **/
glm::vec2 Graph::corner(const Frame& frame, const Node& node) const {
    const bool moving = drag_ == Drag::Move && selection_.contains(node.id);
    const glm::vec2 position = moving ? node.position + offset_ : node.position;
    // on a whole pixel, so a node's edges and text stay sharp while it moves
    return glm::round(frame.min + ((position - pan_) * frame.ui->scale()));
}

/**
 **/
glm::vec2 Graph::socketAt(const Frame& frame, std::size_t node, Side side, std::size_t socket) const {
    const paint::Dressing& dress = frame.ui->dressing();
    const glm::vec2 from = corner(frame, frame.model->nodes[node]);
    return { side == Side::Input ? from.x : from.x + frame.sizes[node].x,
        from.y + dress.barHeight + (dress.lineHeight * (static_cast<float>(socket) + 0.5F)) };
}

/**
 **/
std::optional<std::pair<glm::vec2, glm::vec4>> Graph::locate(const Frame& frame, const Found& found) const {
    for (std::size_t i = 0; i < frame.model->nodes.size(); i++) {
        const Node& node = frame.model->nodes[i];
        if (node.id != found.end.node) {
            continue;
        }
        const std::vector<Socket>& sockets = found.side == Side::Input ? node.inputs : node.outputs;
        for (std::size_t j = 0; j < sockets.size(); j++) {
            if (sockets[j].name == found.end.socket) {
                return std::pair(socketAt(frame, i, found.side, j), sockets[j].colour.value_or(frame.ui->dressing().secondaryText));
            }
        }
    }
    return std::nullopt;
}

/**
 **/
Graph::Hit Graph::hit(const Frame& frame, const glm::vec2& cursor) const {
    const float reach = frame.ui->dressing().lineHeight * GRAB_RADIUS;
    // the node drawn last is on top, so it is asked first
    for (std::size_t i = frame.model->nodes.size(); i-- > 0;) {
        const Node& node = frame.model->nodes[i];
        Hit found;
        float nearest = reach;
        const auto ask = [&](Side side, const std::vector<Socket>& sockets) {
            for (std::size_t j = 0; j < sockets.size(); j++) {
                const float away = glm::distance(cursor, socketAt(frame, i, side, j));
                if (away <= nearest) {
                    nearest = away;
                    found.socket = Found{.end = {.node = node.id, .socket = sockets[j].name}, .side = side};
                }
            }
        };
        ask(Side::Input, node.inputs);
        ask(Side::Output, node.outputs);
        const glm::vec2 min = corner(frame, node);
        if (found.socket || paint::inside(min, min + frame.sizes[i], cursor)) {
            found.node = node.id;
            return found;
        }
    }
    return {};
}

/**
 **/
void Graph::press(const Frame& frame, const glm::vec2& cursor, Edits* edits) {
    travelled_ = false;
    offset_ = glm::vec2(0.0F);
    const Hit on = hit(frame, cursor);
    if (on.socket) {
        drag_ = Drag::Link;
        fixed_ = *on.socket;
        taken_.reset();
        if (fixed_.side == Side::Input) {
            const auto link = std::ranges::find(frame.model->links, fixed_.end, &Link::to);
            if (link != frame.model->links.end()) {
                // the end at the input is in hand, and the one at the output stays
                taken_ = *link;
                fixed_ = {.end = link->from, .side = Side::Output};
            }
        }
        return;
    }
    if (!on.node) {
        drag_ = Drag::Pan;
        grabbed_ = pan_;
        return;
    }
    drag_ = Drag::Move;
    pressed_ = *on.node;
    if (frame.look->extend) {
        if (selection_.erase(pressed_) == 0) {
            selection_.insert(pressed_);
        }
        edits->selected = true;
    } else if (!selection_.contains(pressed_)) {
        selection_ = { pressed_ };
        edits->selected = true;
    }
}

/**
 **/
void Graph::follow(const Frame& frame, const Immediate::Surface& surface) {
    const glm::vec2 travel = surface.cursor - surface.pressAt;
    travelled_ = travelled_ || glm::length(travel) > DRAG_THRESHOLD;
    if (!travelled_) {
        return;
    }
    const glm::vec2 moved = travel / frame.ui->scale();
    if (drag_ == Drag::Pan) {
        pan_ = grabbed_ - moved;
    } else if (drag_ == Drag::Move && selection_.contains(pressed_)) {
        // a node a click has just taken out of the selection does not drag the rest
        offset_ = moved;
    }
}

/**
 **/
void Graph::release(const Frame& frame, const glm::vec2& cursor, Edits* edits) {
    if (drag_ == Drag::Link) {
        drop(frame, cursor, edits);
    } else if (drag_ == Drag::Move && offset_ != glm::vec2(0.0F)) {
        for (const Node& node : frame.model->nodes) {
            if (selection_.contains(node.id)) {
                edits->moved.push_back({.node = node.id, .position = node.position + offset_});
            }
        }
    } else if (!travelled_ && !frame.look->extend) {
        // a click, which leaves the node alone in the selection, or nothing
        const std::set<NodeId> left = drag_ == Drag::Move ? std::set<NodeId>{ pressed_ } : std::set<NodeId>();
        edits->selected = edits->selected || left != selection_;
        selection_ = left;
    }
}

/**
 **/
void Graph::drop(const Frame& frame, const glm::vec2& cursor, Edits* edits) const {
    const Hit on = hit(frame, cursor);
    if (!on.socket) {
        if (taken_) {
            edits->unlinked.push_back(*taken_);
        }
        return;
    }
    const std::optional<Link> made = joined(frame, *on.socket);
    if (!made || made == taken_) {
        return;
    }
    if (taken_) {
        edits->unlinked.push_back(*taken_);
    }
    bool there = false;
    for (const Link& link : frame.model->links) {
        if (link == *made) {
            there = true;
        } else if (link.to == made->to) {
            // an input has one link, so the new one takes the place of what it had
            edits->unlinked.push_back(link);
        }
    }
    if (!there) {
        edits->linked = made;
    }
}

/**
 **/
std::optional<Graph::Link> Graph::joined(const Frame& frame, const Found& socket) const {
    if (socket.side == fixed_.side || socket.end.node == fixed_.end.node) {
        return std::nullopt;
    }
    Link link = fixed_.side == Side::Output ? Link{.from = fixed_.end, .to = socket.end} : Link{.from = socket.end, .to = fixed_.end};
    if (frame.look->accepts && !frame.look->accepts(link)) {
        return std::nullopt;
    }
    return link;
}

/**
 **/
void Graph::drawGrid(const Frame& frame) const {
    const paint::Dressing& dress = frame.ui->dressing();
    const float step = dress.lineHeight * GRID;
    const glm::vec2 first = glm::ceil(pan_ * frame.ui->scale() / step) * step - (pan_ * frame.ui->scale());
    const glm::ivec2 count = glm::ivec2(glm::ceil((frame.max - frame.min - first) / step));
    for (int i = 0; i < count.x; i++) {
        const float x = frame.min.x + first.x + (step * static_cast<float>(i));
        frame.ui->line(glm::vec2(x, frame.min.y), glm::vec2(x, frame.max.y), 1.0F, dress.hairline);
    }
    for (int i = 0; i < count.y; i++) {
        const float y = frame.min.y + first.y + (step * static_cast<float>(i));
        frame.ui->line(glm::vec2(frame.min.x, y), glm::vec2(frame.max.x, y), 1.0F, dress.hairline);
    }
}

/**
 **/
void Graph::drawLinks(const Frame& frame, const glm::vec2& cursor) const {
    for (const Link& link : frame.model->links) {
        if (drag_ == Drag::Link && taken_ == link) {
            continue;
        }
        const auto from = locate(frame, {.end = link.from, .side = Side::Output});
        const auto to = locate(frame, {.end = link.to, .side = Side::Input});
        if (from && to) {
            drawLink(frame, from->first, to->first, from->second);
        }
    }
    if (drag_ == Drag::Link) {
        const auto fixed = locate(frame, fixed_);
        if (fixed) {
            const bool out = fixed_.side == Side::Output;
            drawLink(frame, out ? fixed->first : cursor, out ? cursor : fixed->first, fixed->second);
        }
    }
}

/**
 **/
void Graph::drawLink(const Frame& frame, const glm::vec2& from, const glm::vec2& to, const glm::vec4& colour) {
    const float line = frame.ui->dressing().lineHeight;
    // a cubic curve that leaves an output to the right and reaches an input from the left
    const glm::vec2 bend(std::max(std::abs(to.x - from.x) * 0.5F, line * LEAST_BEND), 0.0F);
    const glm::vec2 out = from + bend;
    const glm::vec2 in = to - bend;
    glm::vec2 last = from;
    for (unsigned int i = 1; i <= LINK_PARTS; i++) {
        const float t = static_cast<float>(i) / static_cast<float>(LINK_PARTS);
        const float rest = 1.0F - t;
        const glm::vec2 next = (from * (rest * rest * rest)) + (out * (3.0F * rest * rest * t)) + (in * (3.0F * rest * t * t)) + (to * (t * t * t));
        frame.ui->line(last, next, std::max(line * LINK_WIDTH, 1.0F), colour);
        last = next;
    }
}

/**
 **/
void Graph::drawNode(const Frame& frame, std::size_t index) const {
    const Node& node = frame.model->nodes[index];
    const paint::Dressing& dress = frame.ui->dressing();
    const float radius = dress.lineHeight * SOCKET_RADIUS;
    const glm::vec2 min = corner(frame, node);
    const glm::vec2 max = min + frame.sizes[index];
    if (max.x + radius < frame.min.x || min.x - radius > frame.max.x || max.y < frame.min.y || min.y > frame.max.y) {
        return;
    }
    const bool selected = selection_.contains(node.id);
    frame.ui->plate(min, max, {.inside = dress.panel, .outline = selected ? dress.focus : dress.border});
    const glm::vec2 edge(dress.borderWidth);
    frame.ui->fill(min + edge, glm::vec2(max.x, min.y + dress.barHeight) - edge, selected ? dress.selected : dress.titleBar);
    frame.ui->textAt(node.title, min + glm::vec2(dress.padding, (dress.barHeight - dress.lineHeight) * 0.5F), dress.text);

    const auto sockets = [&](Side side, const std::vector<Socket>& list) {
        for (std::size_t i = 0; i < list.size(); i++) {
            const glm::vec2 at = socketAt(frame, index, side, i);
            glm::vec4 colour = list[i].colour.value_or(dress.secondaryText);
            const Found found{.end = {.node = node.id, .socket = list[i].name}, .side = side};
            const bool other = found.end != fixed_.end || found.side != fixed_.side;
            if (drag_ == Drag::Link && other && !joined(frame, found)) {
                colour.a *= DIMMED;
            }
            frame.ui->disc(at, radius, colour);
            const float along = side == Side::Input ? dress.padding * 1.5F : -(dress.padding * 1.5F) - frame.ui->measure(list[i].name);
            frame.ui->textAt(list[i].name, at + glm::vec2(along, -dress.lineHeight * 0.5F), dress.text);
        }
    };
    sockets(Side::Input, node.inputs);
    sockets(Side::Output, node.outputs);
}

};  // namespace v3d::ui::graph
