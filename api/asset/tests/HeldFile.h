/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <chrono>
#include <fstream>
#include <ios>
#include <thread>

#include <boost/filesystem/path.hpp>

namespace v3d::asset::test {

/**
 * A file held open for reading, as another process that reads it holds it. On Windows nothing can
 * be renamed over the file while it is held. Other systems allow the rename.
 **/
class HeldFile final {
 public:
    /** Holds the file until this object is destroyed. **/
    explicit HeldFile(const boost::filesystem::path& path) : file_(path.c_str(), std::ios::binary) {
    }

    /** Holds the file for a time, then closes it from another thread. **/
    HeldFile(const boost::filesystem::path& path, std::chrono::milliseconds time) : HeldFile(path) {
        closing_ = std::thread([this, time]() {
            std::this_thread::sleep_for(time);
            file_.close();
        });
    }

    ~HeldFile() {
        if (closing_.joinable()) {
            closing_.join();
        }
    }

    HeldFile(const HeldFile&) = delete;
    HeldFile& operator=(const HeldFile&) = delete;

 private:
    std::ifstream file_;
    std::thread closing_;
};

};  // namespace v3d::asset::test
