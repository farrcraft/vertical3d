/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::tracing::hip {

/** The exit code that tells ctest the suite was skipped. **/
inline constexpr int kSkipped = 77;

/**
 * Why the suite cannot run on this machine, or nothing when it can. It can when ROCm's HIP runtime
 * loads from the directory the build names, and the runtime finds a device. The runtime is loaded
 * once, at the first call, and kept for the life of the process.
 **/
std::string unavailable();

/** The code objects a build compiled from one source, one for each GPU target, by their paths. **/
std::vector<std::string> codeObjects(const std::string & joined);

/**
 * A code object loaded onto the device: the first of a list that the device can run. A device
 * runs a code object compiled for its own GPU or for the generic target that covers it, and
 * refuses any other.
 **/
class Module {
 public:
    /** Loads the first code object the device runs. Throws when it runs none, with each reason. **/
    explicit Module(const std::vector<std::string> & paths);
    Module(const Module &) = delete;
    Module & operator=(const Module &) = delete;
    ~Module();

    /** The path of the code object loaded. **/
    const std::string & path() const;

    /**
     * Runs a kernel over count threads in blocks of 64, given a pointer to each of its arguments,
     * and waits for it to end. Throws when the kernel is not found or does not run.
     **/
    void launch(const char * name, std::uint32_t count, void ** arguments) const;

 private:
    void * module_ { nullptr };
    std::string path_;
};

/** Memory on the device, of a size fixed when it is made. **/
class Buffer {
 public:
    /** Allocates size bytes on the device. Throws when it cannot. **/
    explicit Buffer(std::size_t size);
    Buffer(const Buffer &) = delete;
    Buffer & operator=(const Buffer &) = delete;
    ~Buffer();

    /** The device's address of the memory, which the host cannot read through. **/
    void * address() const;

    /** Copies size bytes from the host into the memory. Throws when the copy fails. **/
    void upload(const void * from) const;

    /** Copies size bytes from the memory to the host. Throws when the copy fails. **/
    void download(void * to) const;

 private:
    void * address_ { nullptr };
    std::size_t size_ { 0 };
};

};  // namespace v3d::moya::tracing::hip
