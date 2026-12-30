/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Work.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include "Node.h"
#include "Pool.h"
#include "Reads.h"
#include "Value.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::graph {

/**
 **/
Work::Work(std::size_t bound) : bound_(bound) {
}

/**
 **/
Work::Place Work::hold(const Value& value, Lasts lasts) {
    slots_.push_back({ .value = value, .lasts = lasts });
    return slots_.size() - 1;
}

/**
 **/
Work::Place Work::make(const boost::shared_ptr<const Node>& node, float frame, const std::vector<Place>& from, Lasts lasts) {
    const std::size_t step = steps_.size();
    std::size_t waits = 0;
    for (const Place place : from) {
        if (place == ABSENT) {
            continue;
        }
        Slot& slot = slots_[place];
        slot.reads++;
        if (!slot.value) {
            readers_.push_back({ .step = step, .next = slot.readers });
            slot.readers = readers_.size() - 1;
            waits++;
        }
    }
    slots_.push_back({ .lasts = lasts });
    steps_.push_back({ .node = node, .frame = frame, .from = from, .to = slots_.size() - 1, .waits = waits });
    heavy_ += node->heavy() ? 1 : 0;
    if (waits == 0) {
        next_.push(step);
    }
    return slots_.size() - 1;
}

/**
 **/
void Work::finish(Pool* pool) {
    std::unique_lock<std::mutex> lock(mutex_);
    background_ = false;
    for (;;) {
        changed_.wait(lock, [this]() { return ready() || running_ == 0; });
        if (!ready()) {
            return;
        }
        run(&lock, pool);
    }
}

/**
 **/
void Work::start(Pool* pool) {
    const std::lock_guard<std::mutex> lock(mutex_);
    background_ = true;
    call(pool);
}

/**
 **/
void Work::stop() noexcept {
    stopped_ = true;
}

/**
 **/
bool Work::ended() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return running_ == 0 && !ready();
}

/**
 **/
std::exception_ptr Work::failure() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(failure_, nullptr);
}

/**
 **/
const std::optional<Value>& Work::value(Place place) const {
    return slots_[place].value;
}

/**
 **/
bool Work::ready() const {
    return !stopped_ && !next_.empty() && next_.top() < limit_;
}

/**
 **/
std::vector<std::size_t> Work::take(const Pool& pool) {
    // a share gets smaller as fewer steps are left, so the threads end at about the same time
    const std::size_t most = pool.threads() == 0 ? 1 : std::max<std::size_t>(next_.size() / (2 * (pool.threads() + 1)), 1);
    std::vector<std::size_t> taken;
    while (taken.size() < most && ready()) {
        const std::size_t step = next_.top();
        const bool heavy = steps_[step].node->heavy();
        if (heavy && !taken.empty()) {
            break;
        }
        next_.pop();
        taken.push_back(step);
        if (heavy) {
            heavy_--;
            break;
        }
    }
    return taken;
}

/**
 **/
void Work::run(std::unique_lock<std::mutex>* lock, Pool* pool) {
    const std::vector<std::size_t> taken = take(*pool);
    call(pool);
    running_++;
    lock->unlock();
    std::vector<Made> made;
    made.reserve(taken.size());
    for (const std::size_t step : taken) {
        made.push_back(stopped_ ? Made() : compute(steps_[step]));
    }
    lock->lock();
    running_--;
    for (std::size_t each = 0; each < taken.size(); ++each) {
        record(taken[each], made[each]);
    }
    changed_.notify_all();
}

/**
 **/
void Work::call(Pool* pool) {
    if (!ready()) {
        return;
    }
    const std::size_t worth = std::max<std::size_t>(std::min(heavy_, next_.size()) + (next_.size() / MANY), background_ ? 1 : 0);
    const std::size_t wanted = std::min(worth, pool->threads());
    while (helpers_ < wanted) {
        helpers_++;
        pool->post([work = shared_from_this(), pool]() { work->help(pool); }, background_ ? Pool::Turn::Later : Pool::Turn::Sooner);
    }
}

/**
 **/
void Work::help(Pool* pool) {
    std::unique_lock<std::mutex> lock(mutex_);
    while (ready()) {
        run(&lock, pool);
        if (background_ && pool->hurried()) {
            break;
        }
    }
    helpers_--;
    // a thread that leaves for other work asks for another in its place
    call(pool);
}

/**
 **/
void Work::record(std::size_t step, const Made& made) {
    if (made.failure) {
        if (step < limit_) {
            limit_ = step;
            failure_ = made.failure;
        }
        return;
    }
    if (!made.value) {
        return;
    }
    Slot& slot = slots_[steps_[step].to];
    slot.value = made.value;
    for (std::size_t each = slot.readers; each != NONE; each = readers_[each].next) {
        Step& reader = steps_[readers_[each].step];
        if (--reader.waits == 0) {
            next_.push(readers_[each].step);
        }
    }

    for (const Place place : steps_[step].from) {
        if (place != ABSENT && --slots_[place].reads == 0 && slots_[place].lasts == Lasts::UntilRead) {
            const std::optional<Value>& spent = slots_[place].value;
            spent_.push_back(place);
            spentBytes_ += spent ? spent->bytes() : 0;
        }
    }
    while (spentBytes_ > bound_ && spentFrom_ < spent_.size()) {
        std::optional<Value>& first = slots_[spent_[spentFrom_++]].value;
        spentBytes_ -= first ? first->bytes() : 0;
        first.reset();
    }
}

/**
 **/
Work::Made Work::compute(const Step& step) const {
    try {
        std::vector<std::optional<Value>> values;
        values.reserve(step.from.size());
        for (const Place place : step.from) {
            values.push_back(place == ABSENT ? std::nullopt : slots_[place].value);
        }
        return { .value = step.node->compute(Reads(step.node->declaration(), std::move(values), step.frame)) };
    } catch (...) {
        return { .failure = std::current_exception() };
    }
}

};  // namespace v3d::editor::scene::graph
