/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace v3d::editor::scene::graph {

/**
 * A few threads that run tasks. They start with the first task, so a pool that is given none costs
 * nothing.
 *
 * Destroying a pool drops every task that has not started, waits for those that are running, and
 * joins its threads. A pool is therefore a member of what uses it, and never a static object, whose
 * destructor would run after main() has returned.
 **/
class Pool final {
 public:
    /**
     * A task never throws.
     **/
    using Task = std::function<void()>;

    /**
     * Whether a task goes before every task posted as Later, or after all of them.
     **/
    enum class Turn : std::uint8_t { Sooner, Later };

    /**
     * @return a thread for each of the machine's but one, which the caller keeps busy, and at least
     *         one
     **/
    static std::size_t spare() noexcept;

    /**
     * @param threads how many threads to run, or 0 for a pool that runs nothing
     **/
    explicit Pool(std::size_t threads);
    ~Pool();

    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;
    Pool(Pool&&) = delete;
    Pool& operator=(Pool&&) = delete;

    std::size_t threads() const noexcept;

    /**
     * Run a task on one of the threads. Any thread may post one. A pool of no threads drops it.
     **/
    void post(const Task& task, Turn turn);

    /**
     * @return whether a task posted as Sooner waits for a thread
     **/
    bool hurried() const;

 private:
    /**
     * Start the threads. When the system gives fewer than were asked for, the pool goes on with
     * those.
     **/
    void start();

    /**
     * What each thread does: take a task and run it, until the pool stops.
     **/
    void run();

    std::size_t threads_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Task> sooner_;
    std::deque<Task> later_;
    bool started_ = false;
    bool stopping_ = false;
    std::vector<std::thread> running_;
};

};  // namespace v3d::editor::scene::graph
