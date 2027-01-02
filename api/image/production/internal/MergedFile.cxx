/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#include "MergedFile.h"

#include <api/image/production/layer/Locate.h>
#include <api/image/production/layer/Section.h>
#include <OpenImageIO/filesystem.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::image::production::internal {

namespace {

/** Add a number, its largest byte first. **/
template <typename Value>
void put(Value value, std::vector<std::uint8_t> * out) {
    constexpr std::size_t bits = 8;
    for (std::size_t i = sizeof(Value); i > 0; --i) {
        out->push_back(static_cast<std::uint8_t>((value >> ((i - 1) * bits)) & 0xFF));
    }
}

/** Add a length, which takes as many bytes as the file's own lengths do. **/
void putLength(std::size_t length, const layer::Section & section, std::vector<std::uint8_t> * out) {
    if (section.wide) {
        put(static_cast<std::uint64_t>(length), out);
    } else {
        put(static_cast<std::uint32_t>(length), out);
    }
}

/**
 * One layer of one black pixel, with a count of layers that says the merged picture has an alpha.
 *
 * The count says it by being negative, so there has to be a layer. It has the four channels a CMYK
 * file's layer does, and a file of another colour mode ignores those it has no use for.
 **/
std::vector<std::uint8_t> oneLayer(const layer::Section & section) {
    constexpr std::uint16_t channels = 4;
    constexpr std::size_t multiple = 4;
    constexpr std::uint16_t minusOne = 0xFFFF;
    constexpr std::uint8_t opaque = 0xFF;
    // the length of no mask, that of no blending ranges, and an empty name with its padding
    constexpr std::size_t furtherBytes = 12;
    // a compression of zero, which is none, and one sample
    const std::size_t channelBytes = sizeof(std::uint16_t) + ((section.bits + std::size_t { 7 }) / 8);
    std::vector<std::uint8_t> out;
    put(minusOne, &out);
    // its edges, in the order top, left, bottom and right
    for (const std::uint32_t edge : { 0U, 0U, 1U, 1U }) {
        put(edge, &out);
    }
    put(channels, &out);
    for (std::uint16_t channel = 0; channel < channels; ++channel) {
        put(channel, &out);
        putLength(channelBytes, section, &out);
    }
    for (const char letter : std::string_view("8BIMnorm")) {
        out.push_back(static_cast<std::uint8_t>(letter));
    }
    out.push_back(opaque);
    // not clipped, no flags, and a byte of padding
    out.resize(out.size() + 3);
    put(static_cast<std::uint32_t>(furtherBytes), &out);
    out.resize(out.size() + furtherBytes + (channels * channelBytes));
    out.resize((out.size() + multiple - 1) / multiple * multiple);
    return out;
}

/** The section that replaces a file's layers. **/
std::vector<std::uint8_t> shortened(const layer::Section & section) {
    std::vector<std::uint8_t> out;
    if (!section.alpha) {
        putLength(0, section, &out);
        return out;
    }
    const std::vector<std::uint8_t> held = oneLayer(section);
    putLength((section.wide ? sizeof(std::uint64_t) : sizeof(std::uint32_t)) + held.size(), section, &out);
    putLength(held.size(), section, &out);
    out.insert(out.end(), held.begin(), held.end());
    return out;
}

};  // namespace

MergedFile::MergedFile(const std::string & filename) : IOProxy(filename, Read), file_(filename, Read) {
    if (!file_.opened()) {
        return;
    }
    const auto bytes = [this](std::uint64_t offset, std::size_t count) {
        std::vector<std::uint8_t> out(count);
        out.resize(readFile(out, offset));
        return out;
    };
    const std::optional<layer::Section> section = layer::locate(bytes, file_.size());
    if (section) {
        found_ = true;
        begin_ = section->begin;
        end_ = section->end;
        instead_ = shortened(*section);
    }
}

bool MergedFile::found() const {
    return found_;
}

const char* MergedFile::proxytype() const {
    return "v3d::MergedFile";
}

std::size_t MergedFile::read(void* buffer, std::size_t size) {
    const std::size_t done = pread(buffer, size, m_pos);
    m_pos += static_cast<std::int64_t>(done);
    return done;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the base class gives the parameters
std::size_t MergedFile::pread(void* buffer, std::size_t size, std::int64_t offset) {
    if (offset < 0) {
        return 0;
    }
    const std::scoped_lock lock(mutex_);
    const std::span<std::uint8_t> out(static_cast<std::uint8_t*>(buffer), size);
    const std::uint64_t after = begin_ + instead_.size();
    std::size_t done = 0;
    while (done < size) {
        const std::uint64_t at = static_cast<std::uint64_t>(offset) + done;
        const std::size_t left = size - done;
        if (at >= begin_ && at < after) {
            const auto from = static_cast<std::size_t>(at - begin_);
            const std::size_t count = std::min(left, instead_.size() - from);
            std::ranges::copy(std::span(instead_).subspan(from, count), out.subspan(done).begin());
            done += count;
            continue;
        }
        const bool before = at < begin_;
        const std::size_t wanted = before ? static_cast<std::size_t>(std::min<std::uint64_t>(left, begin_ - at)) : left;
        const std::size_t count = readFile(out.subspan(done, wanted), before ? at : at - after + end_);
        done += count;
        if (count < wanted) {
            break;
        }
    }
    return done;
}

std::size_t MergedFile::size() const {
    return static_cast<std::size_t>(file_.size() - (end_ - begin_) + instead_.size());
}

std::size_t MergedFile::readFile(std::span<std::uint8_t> out, std::uint64_t offset) {
    // a seek drops what the file has read ahead, so reads that follow each other do without one
    const auto place = static_cast<std::int64_t>(offset);
    if (file_.tell() != place && !file_.seek(place)) {
        return 0;
    }
    return file_.read(out.data(), out.size());
}

};  // namespace v3d::image::production::internal
