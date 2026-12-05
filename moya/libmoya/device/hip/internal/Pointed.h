/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip::internal {

/**
 * HIP RT's search for HIP's runtime, pointed at the runtime this library loaded for as long as it
 * lasts. HIP RT looks under HIP_PATH and then ROCM_PATH before it looks by name, and a second
 * runtime would hold none of this library's memory or contexts. HIP_PATH names the directory
 * above the runtime's, where a ROCm keeps it under bin, and ROCM_PATH is cleared. A runtime
 * loaded from elsewhere is then found by its name, which names the one already loaded.
 **/
class Pointed final {
 public:
    /** Points the search at the runtime loaded from a file. **/
    explicit Pointed(const boost::filesystem::path & runtime);

    Pointed(const Pointed &) = delete;
    Pointed & operator=(const Pointed &) = delete;
    Pointed(Pointed &&) = delete;
    Pointed & operator=(Pointed &&) = delete;

    /** Gives both variables back what they held. **/
    ~Pointed();

 private:
    /** An environment variable's value, or nothing when it is not set. **/
    static std::optional<std::string> variable(const char * name);

    /** Sets an environment variable, or clears it for nothing. **/
    static void setVariable(const char * name, const std::optional<std::string> & value);

    std::optional<std::string> hip_;
    std::optional<std::string> rocm_;
};

};  // namespace v3d::moya::device::hip::internal
