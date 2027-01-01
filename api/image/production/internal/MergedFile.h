/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OpenImageIO/filesystem.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace v3d::image::production::internal {

/**
 * A PSD or a PSB without its layers, for OpenImageIO to read the merged picture from.
 *
 * OpenImageIO reads every layer's record when it opens a file, and refuses the whole file for one
 * it cannot read. The record of a group is one, because it has no size. Here the section that
 * holds the layers is replaced by a short one, and every other byte is the file's own.
 **/
class MergedFile final : public OIIO::Filesystem::IOProxy {
 public:
    explicit MergedFile(const std::string & filename);

    /** Whether the file is a PSD or a PSB whose layers were found. Any other is given as it is. **/
    bool found() const;

    const char* proxytype() const override;
    std::size_t read(void* buffer, std::size_t size) override;
    std::size_t pread(void* buffer, std::size_t size, std::int64_t offset) override;
    std::size_t size() const override;

 private:
    /** Read from the file itself, at an offset in it, and give how many bytes were read. **/
    std::size_t readFile(std::span<std::uint8_t> out, std::uint64_t offset);

    OIIO::Filesystem::IOFile file_;
    std::mutex mutex_;
    bool found_ { false };

    /** The bytes of the file that are replaced, from the first to the one past the last. **/
    std::uint64_t begin_ { 0 };
    std::uint64_t end_ { 0 };

    /** What replaces them. **/
    std::vector<std::uint8_t> instead_;
};

};  // namespace v3d::image::production::internal
