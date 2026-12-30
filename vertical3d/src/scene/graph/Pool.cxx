/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pool.h"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

namespace v3d::editor::scene::graph {

/**
 **/
std::size_t Pool::spare() noexcept {
    return std::max(std::thread::hardware_concurrency(), 2U) - 1U;
}

/**
 **/
Pool::Pool(std::size_t threads) : threads_(threads) {
}

/**
 **/
Pool::~Pool() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        // each thread tests this before it takes a task, so no waiting task starts after it
        stopping_ = true;
    }
    wake_.notify_all();
    for (std::thread& thread : running_) {
        thread.join();
    }
}

/**
 **/
std::size_t Pool::threads() const noexcept {
    return threads_;
}

/**
 **/
void Pool::post(const Task& task, Turn turn) {
    if (threads_ == 0) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!started_) {
            start();
        }
        (turn == Turn::Sooner ? sooner_ : later_).push_back(task);
    }
    wake_.notify_one();
}

/**
 **/
bool Pool::hurried() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return !sooner_.empty();
}

/**
 **/
void Pool::start() {
    started_ = true;
    running_.reserve(threads_);
    try {
        while (running_.size() < threads_) {
            running_.emplace_back([this]() { run(); });
        }
    } catch (const std::system_error&) {
        // the caller of an evaluation runs whatever no thread takes, so fewer threads are enough
        return;
    }
}

/**
 **/
void Pool::run() {
    for (;;) {
        Task task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this]() { return stopping_ || !sooner_.empty() || !later_.empty(); });
            if (stopping_) {
                return;
            }
            std::deque<Task>& tasks = sooner_.empty() ? later_ : sooner_;
            task = std::move(tasks.front());
            tasks.pop_front();
        }
        task();
    }
}

};  // namespace v3d::editor::scene::graph
