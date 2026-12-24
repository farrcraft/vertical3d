/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Graph.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Declaration.h"
#include "Input.h"
#include "Name.h"
#include "Node.h"
#include "Reads.h"
#include "Value.h"

#include <boost/container_hash/hash.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::graph {

/**
 **/
std::size_t Graph::Moment::Hash::operator()(const Moment& moment) const noexcept {
    std::size_t seed = 0;
    boost::hash_combine(seed, moment.entry);
    boost::hash_combine(seed, moment.frame);
    return seed;
}

/**
 **/
void Graph::set(const Name& name, const Value& value) {
    const auto found = entries_.find(name);
    if (found != entries_.end() && found->second.node) {
        throw std::invalid_argument(name.describe() + " is made by a node, and cannot be set");
    }
    reset(dependents({ name }));
    entries_[name].value = value;
}

/**
 **/
std::expected<void, v3d::type::Failure> Graph::put(const Nodes& nodes) {
    const std::vector<Name> loop = cycle(nodes);
    if (!loop.empty()) {
        std::string reason = loop.front().describe();
        for (std::size_t i = 1; i < loop.size(); ++i) {
            reason += " depends on " + loop[i].describe() + ", which";
        }
        return v3d::type::fail(reason + " depends on " + loop.front().describe());
    }

    std::vector<Name> names;
    names.reserve(nodes.size());
    for (const boost::shared_ptr<const Node>& node : nodes) {
        const Declaration& declaration = node->declaration();
        Entry& entry = entries_[declaration.output];
        if (entry.node) {
            unread(*entry.node);
        }
        entry.node = node;
        for (const Input& input : declaration.inputs) {
            readers_[input.from].insert(declaration.output);
        }
        names.push_back(declaration.output);
    }
    reset(dependents(names));
    return {};
}

/**
 **/
std::vector<Name> Graph::cycle(const Nodes& nodes) const {
    check(nodes);
    std::unordered_map<Name, const Node*, Name::Hash> fresh;
    for (const boost::shared_ptr<const Node>& node : nodes) {
        fresh[node->declaration().output] = node.get();
    }

    // a walk down the inputs from each new node. A node met again while it is still on the path is
    // made from itself. The path is a list, so a chain of any length can be walked
    std::vector<std::pair<const Declaration*, std::size_t>> path;
    std::unordered_set<const Declaration*> open;
    std::unordered_set<const Declaration*> done;
    const auto enter = [&](const Declaration* declaration) {
        if (declaration != nullptr && !done.contains(declaration)) {
            path.emplace_back(declaration, 0);
            open.insert(declaration);
        }
    };
    for (const boost::shared_ptr<const Node>& node : nodes) {
        enter(&node->declaration());
        while (!path.empty()) {
            const Declaration* const at = path.back().first;
            const std::size_t next = path.back().second++;
            if (next == at->inputs.size()) {
                open.erase(at);
                done.insert(at);
                path.pop_back();
                continue;
            }
            if (at->inputs[next].earlier) {
                continue;
            }
            const Declaration* const from = declared(at->inputs[next].from, fresh);
            if (open.contains(from)) {
                const auto start = std::ranges::find(path, from, &std::pair<const Declaration*, std::size_t>::first);
                std::vector<Name> loop;
                std::transform(start, path.end(), std::back_inserter(loop), [](const auto& each) { return each.first->output; });
                return loop;
            }
            enter(from);
        }
    }
    return {};
}

/**
 **/
bool Graph::remove(const Name& name) {
    const auto found = entries_.find(name);
    if (found == entries_.end()) {
        return false;
    }
    if (found->second.node) {
        unread(*found->second.node);
    }
    entries_.erase(found);
    reset(dependents({ name }));
    return true;
}

/**
 **/
std::vector<Value> Graph::evaluate(const std::vector<Name>& wanted, float frame) {
    if (!std::isfinite(frame)) {
        throw std::invalid_argument("a graph was evaluated at a frame that is not finite");
    }
    std::vector<Moment> moments;
    moments.reserve(wanted.size());
    for (const Name& name : wanted) {
        moments.push_back(moment(name, frame, nullptr));
    }

    Plan todo = plan(moments);
    for (const Moment& each : todo.order) {
        todo.found.emplace(each, compute(each, todo.found));
    }
    keep(todo.found);
    computed_.clear();
    computed_.reserve(todo.order.size());
    for (const Moment& each : todo.order) {
        computed_.push_back(each.entry->node->declaration().output);
    }

    std::vector<Value> values;
    values.reserve(moments.size());
    for (const Moment& each : moments) {
        values.push_back(read(each, todo.found));
    }
    return values;
}

/**
 **/
const std::vector<Name>& Graph::computed() const noexcept {
    return computed_;
}

/**
 **/
void Graph::clear() noexcept {
    entries_.clear();
    readers_.clear();
    computed_.clear();
}

/**
 **/
void Graph::check(const Nodes& nodes) const {
    Names made;
    for (const boost::shared_ptr<const Node>& node : nodes) {
        if (!node) {
            throw std::invalid_argument("an empty node was put in a graph");
        }
        const Name& name = node->declaration().output;
        if (!made.insert(name).second) {
            throw std::invalid_argument("two nodes make " + name.describe());
        }
        const auto held = entries_.find(name);
        if (held != entries_.end() && !held->second.node) {
            throw std::invalid_argument(name.describe() + " was set, and cannot be made by a node");
        }
    }
}

/**
 **/
const Declaration* Graph::declared(const Name& name, const std::unordered_map<Name, const Node*, Name::Hash>& fresh) const {
    const auto added = fresh.find(name);
    if (added != fresh.end()) {
        return &added->second->declaration();
    }
    const auto held = entries_.find(name);
    return held == entries_.end() || !held->second.node ? nullptr : &held->second.node->declaration();
}

/**
 **/
Graph::Names Graph::dependents(const std::vector<Name>& names) const {
    Names found(names.begin(), names.end());
    std::vector<Name> waiting = names;
    while (!waiting.empty()) {
        const auto readers = readers_.find(waiting.back());
        waiting.pop_back();
        if (readers == readers_.end()) {
            continue;
        }
        for (const Name& reader : readers->second) {
            if (found.insert(reader).second) {
                waiting.push_back(reader);
            }
        }
    }
    return found;
}

/**
 **/
void Graph::reset(const Names& names) {
    for (const Name& name : names) {
        const auto found = entries_.find(name);
        if (found != entries_.end()) {
            found->second.value.reset();
            found->second.timed = false;
        }
    }
    std::vector<Name> waiting;
    const auto mark = [&](const Name& name) {
        const auto found = entries_.find(name);
        if (found != entries_.end() && found->second.node && !found->second.timed && timed(*found->second.node)) {
            found->second.timed = true;
            waiting.push_back(name);
        }
    };
    for (const Name& name : names) {
        mark(name);
    }
    while (!waiting.empty()) {
        const auto readers = readers_.find(waiting.back());
        waiting.pop_back();
        if (readers != readers_.end()) {
            std::ranges::for_each(readers->second, mark);
        }
    }
}

/**
 **/
bool Graph::timed(const Node& node) const {
    const Declaration& declaration = node.declaration();
    return declaration.frame || std::ranges::any_of(declaration.inputs, [this](const Input& input) {
        const auto from = entries_.find(input.from);
        return input.earlier.has_value() || (from != entries_.end() && from->second.timed);
    });
}

/**
 **/
void Graph::unread(const Node& node) {
    for (const Input& input : node.declaration().inputs) {
        const auto readers = readers_.find(input.from);
        if (readers == readers_.end()) {
            continue;
        }
        readers->second.erase(node.declaration().output);
        if (readers->second.empty()) {
            readers_.erase(readers);
        }
    }
}

/**
 **/
Graph::Moment Graph::moment(const Name& name, float frame, const Node* reader) {
    const auto found = entries_.find(name);
    if (found == entries_.end()) {
        const std::string by = reader == nullptr ? "" : ", which " + reader->declaration().output.describe() + " reads";
        throw std::logic_error("the graph holds no " + name.describe() + by);
    }
    return { .entry = &found->second, .frame = found->second.timed ? frame : 0.0F };
}

/**
 **/
std::optional<Graph::Moment> Graph::source(const Node& node, const Input& input, float frame) {
    if (!input.earlier) {
        return moment(input.from, frame, &node);
    }
    const float before = frame - input.earlier->frames;
    if (before >= frame) {
        throw std::invalid_argument("frame " + std::to_string(frame) + " is too large to step back from");
    }
    if (before < input.earlier->first) {
        return std::nullopt;
    }
    return moment(input.from, before, &node);
}

/**
 **/
Graph::Plan Graph::plan(const std::vector<Moment>& wanted) {
    Plan todo;
    for (const Moment& each : wanted) {
        enter(each, &todo);
        while (!todo.path.empty()) {
            const Moment at = todo.path.back().first;
            const std::size_t next = todo.path.back().second++;
            const std::vector<Input>& inputs = at.entry->node->declaration().inputs;
            if (next == inputs.size()) {
                todo.order.push_back(at);
                todo.ordered.insert(at);
                todo.path.pop_back();
                continue;
            }
            const std::optional<Moment> from = source(*at.entry->node, inputs[next], at.frame);
            if (from) {
                enter(*from, &todo);
            }
        }
    }
    return todo;
}

/**
 **/
void Graph::enter(const Moment& moment, Plan* plan) {
    if (plan->ordered.contains(moment) || plan->found.contains(moment)) {
        return;
    }
    // a value that is the same at every frame is read from its entry, which nothing replaces
    // while the graph is evaluated
    if (moment.entry->value && !moment.entry->timed) {
        return;
    }
    if (moment.entry->value && moment.entry->frame == moment.frame) {
        plan->found.emplace(moment, *moment.entry->value);
        return;
    }
    plan->path.emplace_back(moment, 0);
}

/**
 **/
const Value& Graph::read(const Moment& moment, const Found& found) {
    return moment.entry->value && !moment.entry->timed ? *moment.entry->value : found.at(moment);
}

/**
 **/
Value Graph::compute(const Moment& moment, const Found& found) {
    const Node& node = *moment.entry->node;
    std::vector<std::optional<Value>> values;
    values.reserve(node.declaration().inputs.size());
    for (const Input& input : node.declaration().inputs) {
        const std::optional<Moment> from = source(node, input, moment.frame);
        values.push_back(from ? std::optional<Value>(read(*from, found)) : std::nullopt);
    }
    return node.compute(Reads(node.declaration(), values, moment.frame));
}

/**
 **/
void Graph::keep(const Found& found) {
    for (const auto& [moment, value] : found) {
        moment.entry->value.reset();
    }
    for (const auto& [moment, value] : found) {
        Entry& entry = *moment.entry;
        if (!entry.value || entry.frame < moment.frame) {
            entry.value = value;
            entry.frame = moment.frame;
        }
    }
}

};  // namespace v3d::editor::scene::graph
