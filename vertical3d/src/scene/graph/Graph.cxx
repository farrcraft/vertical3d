/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Graph.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Cache.h"
#include "Declaration.h"
#include "Input.h"
#include "Name.h"
#include "Node.h"
#include "Pool.h"
#include "Value.h"
#include "Work.h"

#include <boost/container_hash/hash.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::graph {

/**
 **/
std::size_t Graph::Moment::Hash::operator()(const Moment& moment) const noexcept {
    std::size_t seed = 0;
    boost::hash_combine(seed, moment.entry);
    boost::hash_combine(seed, moment.time.frame);
    boost::hash_combine(seed, moment.time.overlaid);
    return seed;
}

/**
 **/
Graph::Graph(std::size_t threads) : pool_(threads) {
}

/**
 **/
Graph::~Graph() {
    for (const Flight& flight : flights_) {
        flight.work->stop();
    }
}

/**
 **/
void Graph::set(const Name& name, const Value& value) {
    const auto found = entries_.find(name);
    if (found != entries_.end() && found->second.node) {
        throw std::invalid_argument(name.describe() + " is made by a node, and cannot be set");
    }
    changes_++;
    reset(dependents({ name }));
    entries_[name].value = value;
}

/**
 **/
void Graph::overlay(const Name& name, const Value& value) {
    const auto found = entries_.find(name);
    if (found == entries_.end() || found->second.node) {
        throw std::invalid_argument(name.describe() + " was not set, and nothing can be laid over it");
    }
    found->second.overlay = value;
    cover(dependents({ name }));
}

/**
 **/
void Graph::uncover(const Name& name) {
    const auto found = entries_.find(name);
    if (found != entries_.end() && found->second.overlay) {
        found->second.overlay.reset();
        cover(dependents({ name }));
    }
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

    changes_++;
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
    changes_++;
    cache_.drop(&found->second.results);
    timed_ -= found->second.timed ? 1 : 0;
    entries_.erase(found);
    reset(dependents({ name }));
    return true;
}

/**
 **/
std::vector<Value> Graph::evaluate(const std::vector<Name>& wanted, float frame, Overlays overlays) {
    if (!std::isfinite(frame)) {
        throw std::invalid_argument("a graph was evaluated at a frame that is not finite");
    }
    for (const Flight& flight : flights_) {
        if (current(flight, frame)) {
            flight.work->finish(&pool_);
        }
    }
    collect();

    std::vector<Moment> moments;
    moments.reserve(wanted.size());
    for (const Name& name : wanted) {
        moments.push_back(moment(name, { .frame = frame, .overlaid = overlays == Overlays::Read }, nullptr));
    }
    const Plan todo = plan(moments, frame, Runs::Now);
    todo.work->finish(&pool_);
    if (const std::exception_ptr failure = todo.work->failure()) {
        std::rethrow_exception(failure);
    }
    // no node is left to throw, so the results are kept together or not at all
    keep(todo);
    computed_.clear();
    computed_.reserve(todo.order.size());
    for (const Plan::At& each : todo.order) {
        computed_.push_back(each.moment.entry->node->declaration().output);
    }

    std::vector<Value> values;
    values.reserve(moments.size());
    for (const Moment& each : moments) {
        const Value* const same = constant(each);
        values.push_back(same == nullptr ? *todo.work->value(todo.places.at(each)) : *same);
    }
    return values;
}

/**
 **/
void Graph::ahead(const std::vector<Name>& wanted, const std::vector<float>& frames) {
    collect();
    if (failed_ == changes_) {
        return;
    }
    const std::vector<float> kept = this->frames();
    const std::size_t each = cache_.frameBytes();
    const std::size_t room = each == 0 ? frames.size() : std::min(cache_.bound() / AHEAD / each, frames.size());
    std::size_t begins = 0;
    for (std::size_t at = 0; at < room && begins < BEGINS && flights_.size() < pool_.threads(); ++at) {
        const float frame = frames[at];
        const bool begun = std::ranges::any_of(flights_, [&](const Flight& flight) { return current(flight, frame); });
        if (begun || std::ranges::binary_search(kept, frame)) {
            continue;
        }
        if (std::ranges::any_of(flights_, &Flight::earlier)) {
            return;
        }
        std::vector<Moment> moments;
        moments.reserve(wanted.size());
        for (const Name& name : wanted) {
            moments.push_back(moment(name, { .frame = frame }, nullptr));
        }
        const Plan todo = plan(moments, frame, Runs::Behind);
        if (todo.earlier && !flights_.empty()) {
            return;
        }
        begins++;
        if (!todo.order.empty()) {
            begin(todo);
        }
    }
}

/**
 **/
void Graph::collect() {
    std::vector<Flight> left;
    for (Flight& flight : flights_) {
        if (flight.work->ended()) {
            land(flight);
            continue;
        }
        if (flight.checked != changes_) {
            flight.checked = changes_;
            const bool useful = std::ranges::any_of(flight.made, [&](const Flight::Made& made) { return wanted(flight, made) != nullptr; });
            if (!useful) {
                flight.work->stop();
                continue;
            }
        }
        left.push_back(std::move(flight));
    }
    flights_ = std::move(left);
    cache_.trim();
}

/**
 **/
std::size_t Graph::begun() const noexcept {
    return flights_.size();
}

/**
 **/
const std::vector<Name>& Graph::computed() const noexcept {
    return computed_;
}

/**
 **/
bool Graph::timed(const Name& name) const {
    const auto found = entries_.find(name);
    return found != entries_.end() && found->second.timed;
}

/**
 **/
std::vector<float> Graph::frames() const {
    return timed_ == 0 ? std::vector<float>() : cache_.frames(timed_);
}

/**
 **/
std::uint64_t Graph::changes() const noexcept {
    return changes_;
}

/**
 **/
void Graph::bound(std::size_t bytes) {
    cache_.bound(bytes);
    cache_.turn();
    cache_.trim();
}

/**
 **/
std::size_t Graph::bytes() const noexcept {
    return cache_.bytes();
}

/**
 **/
void Graph::clear() noexcept {
    changes_++;
    for (const Flight& flight : flights_) {
        flight.work->stop();
    }
    flights_.clear();
    cache_.clear();
    timed_ = 0;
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
            Entry& entry = found->second;
            entry.value.reset();
            entry.changed = changes_;
            cache_.drop(&entry.results);
            timed_ -= entry.timed ? 1 : 0;
            entry.timed = false;
        }
    }
    spread(names, &Entry::timed, [this](const Entry& entry) { return entry.node && timed(*entry.node); });
    timed_ += static_cast<std::size_t>(std::ranges::count_if(names, [this](const Name& name) { return timed(name); }));
    cover(names);
}

/**
 **/
void Graph::cover(const Names& names) {
    for (const Name& name : names) {
        const auto found = entries_.find(name);
        if (found != entries_.end()) {
            cache_.dropOverlaid(&found->second.results);
            found->second.overlaid = false;
        }
    }
    spread(names, &Entry::overlaid, [this](const Entry& entry) { return overlaid(entry); });
}

/**
 **/
void Graph::spread(const Names& names, bool Entry::* flag, const std::function<bool(const Entry&)>& takes) {
    std::vector<Name> waiting;
    const auto mark = [&](const Name& name) {
        const auto found = entries_.find(name);
        if (found != entries_.end() && !(found->second.*flag) && takes(found->second)) {
            found->second.*flag = true;
            waiting.push_back(name);
        }
    };
    std::ranges::for_each(names, mark);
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
bool Graph::overlaid(const Entry& entry) const {
    return entry.overlay || (entry.node && std::ranges::any_of(entry.node->declaration().inputs, [this](const Input& input) {
        const auto from = entries_.find(input.from);
        return !input.earlier && from != entries_.end() && from->second.overlaid;
    }));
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
Graph::Moment Graph::moment(const Name& name, const Cache::Time& time, const Node* reader) {
    const auto found = entries_.find(name);
    if (found == entries_.end()) {
        const std::string by = reader == nullptr ? "" : ", which " + reader->declaration().output.describe() + " reads";
        throw std::logic_error("the graph holds no " + name.describe() + by);
    }
    Entry& entry = found->second;
    return { .entry = &entry, .time = { .frame = entry.timed ? time.frame : 0.0F, .overlaid = time.overlaid && entry.overlaid } };
}

/**
 **/
std::optional<Graph::Moment> Graph::source(const Node& node, const Input& input, const Cache::Time& time) {
    if (!input.earlier) {
        return moment(input.from, time, &node);
    }
    const float before = time.frame - input.earlier->frames;
    if (before >= time.frame) {
        throw std::invalid_argument("frame " + std::to_string(time.frame) + " is too large to step back from");
    }
    if (before < input.earlier->first) {
        return std::nullopt;
    }
    return moment(input.from, { .frame = before }, &node);
}

/**
 **/
Graph::Plan Graph::plan(const std::vector<Moment>& wanted, float frame, Runs runs) {
    Plan todo{ .frame = frame, .runs = runs, .work = boost::make_shared<Work>(cache_.bound()) };
    for (const Moment& each : wanted) {
        if (!place(each, &todo)) {
            todo.path.push_back({ .moment = each });
        }
        while (!todo.path.empty()) {
            Plan::Open& at = todo.path.back();
            const boost::shared_ptr<const Node>& node = at.moment.entry->node;
            const std::vector<Input>& inputs = node->declaration().inputs;
            if (at.from.size() == inputs.size()) {
                const Moment made = at.moment;
                const Work::Place to = todo.work->make(node, made.time.frame, at.from, lasts(made, todo));
                todo.places.emplace(made, to);
                todo.order.push_back({ .moment = made, .place = to });
                todo.path.pop_back();
                if (!todo.path.empty()) {
                    todo.path.back().from.push_back(to);
                }
                continue;
            }
            const std::optional<Moment> from = source(*node, inputs[at.from.size()], at.moment.time);
            if (!from) {
                at.from.push_back(Work::ABSENT);
                continue;
            }
            todo.earlier = todo.earlier || lasts(*from, todo) == Work::Lasts::UntilRead;
            if (const std::optional<Work::Place> found = place(*from, &todo)) {
                at.from.push_back(*found);
            } else {
                todo.path.push_back({ .moment = *from });
            }
        }
    }
    return todo;
}

/**
 **/
std::optional<Work::Place> Graph::place(const Moment& moment, Plan* plan) {
    if (const Value* const same = constant(moment)) {
        return hold(moment, *same, plan);
    }
    const auto known = plan->places.find(moment);
    if (known != plan->places.end()) {
        return known->second;
    }
    const Value* const kept = Cache::find(moment.entry->results, moment.time);
    if (kept == nullptr) {
        return std::nullopt;
    }
    const Work::Place at = hold(moment, *kept, plan);
    plan->places.emplace(moment, at);
    plan->reused.push_back({ .moment = moment, .place = at });
    return at;
}

/**
 **/
Work::Place Graph::hold(const Moment& moment, const Value& value, Plan* plan) {
    const Value& given = plan->runs == Runs::Behind ? value.still() : value;
    if (!given.shares(value)) {
        plan->copies.emplace_back(given, value);
    }
    return plan->work->hold(given, lasts(moment, *plan));
}

/**
 **/
Work::Lasts Graph::lasts(const Moment& moment, const Plan& plan) {
    return moment.entry->timed && moment.time.frame != plan.frame ? Work::Lasts::UntilRead : Work::Lasts::Kept;
}

/**
 **/
const Value* Graph::constant(const Moment& moment) {
    const Entry& entry = *moment.entry;
    if (moment.time.overlaid) {
        return entry.overlay ? &*entry.overlay : nullptr;
    }
    return entry.value ? &*entry.value : nullptr;
}

/**
 **/
void Graph::keep(const Plan& plan) {
    cache_.turn();
    for (const bool own : { false, true }) {
        for (const std::vector<Plan::At>* const found : { &plan.reused, &plan.order }) {
            for (const auto& [moment, place] : *found) {
                Entry& entry = *moment.entry;
                const std::optional<Value>& value = plan.work->value(place);
                if (!value || (!entry.timed || moment.time.frame == plan.frame) != own) {
                    continue;
                }
                if (!entry.timed && !moment.time.overlaid) {
                    entry.value = value;
                    continue;
                }
                cache_.keep(&entry.results, moment.time, *value, own ? Cache::Hold::Spared : Cache::Hold::Bounded);
            }
        }
    }
    cache_.trim();
}

/**
 **/
void Graph::begin(const Plan& plan) {
    Flight flight{ .frame = plan.frame, .earlier = plan.earlier, .changes = changes_, .checked = changes_, .work = plan.work, .made = {}, .copies = plan.copies };
    flight.made.reserve(plan.order.size());
    for (const auto& [moment, place] : plan.order) {
        flight.made.push_back({ .name = moment.entry->node->declaration().output, .frame = moment.time.frame, .place = place });
    }
    flights_.push_back(std::move(flight));
    plan.work->start(&pool_);
}

/**
 **/
Graph::Entry* Graph::wanted(const Flight& flight, const Flight::Made& made) {
    const auto found = entries_.find(made.name);
    return found == entries_.end() || !found->second.node || found->second.changed > flight.changes ? nullptr : &found->second;
}

/**
 **/
void Graph::land(const Flight& flight) {
    if (flight.work->failure()) {
        failed_ = flight.changes;
    }
    for (const Flight::Made& made : flight.made) {
        const std::optional<Value>& value = flight.work->value(made.place);
        Entry* const entry = value ? wanted(flight, made) : nullptr;
        if (entry == nullptr) {
            continue;
        }
        // a node that hands on a copy it was given hands on what the graph holds
        const auto copy = std::ranges::find_if(flight.copies, [&value](const auto& each) { return each.first.shares(*value); });
        const Value& result = copy == flight.copies.end() ? *value : copy->second;
        if (entry->timed) {
            cache_.keep(&entry->results, { .frame = made.frame }, result, Cache::Hold::Bounded);
        } else if (!entry->value) {
            entry->value = result;
        }
    }
}

/**
 **/
bool Graph::current(const Flight& flight, float frame) const {
    return flight.frame == frame && flight.changes == changes_;
}

};  // namespace v3d::editor::scene::graph
