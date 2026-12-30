/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>
#include <api/image/production/layer/Mask.h>
#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/internal/Bounds.h>
#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Extent.h>
#include <api/image/production/layer/internal/MaskChoice.h>
#include <api/image/production/layer/internal/Record.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::image::production::layer::internal {

/**
 * Reads the layers of one PSD or PSB file held in memory.
 *
 * The file is a header, two sections that say nothing of the layers, the records of every layer
 * from the bottom up, and then the channels of each in the same order. A file of 16 or 32 bits
 * keeps the records and the channels in a tagged block after the place where they otherwise are.
 **/
class Reader final {
 public:
    explicit Reader(std::span<const std::uint8_t> bytes);

    std::expected<Painting, v3d::type::Failure> read();

 private:
    using Status = std::expected<void, v3d::type::Failure>;

    /** A record's channels by their numbers, each unpacked. **/
    using Planes = std::map<std::int16_t, std::vector<std::uint8_t>>;

    /** The most pixels across or down a canvas or a layer has, which is a PSB's limit. **/
    static constexpr std::uint64_t LARGEST = 300000;

    /** Read the header, and check that the file is one this reads. **/
    Status header(Cursor * cursor);

    /** The part of the file that holds the layers' records, empty when it holds no layers. **/
    std::expected<std::span<const std::uint8_t>, v3d::type::Failure> records(Cursor * cursor) const;

    /** Read every record and its channels. **/
    Status layers(Cursor cursor);

    /** Add the layer a record is, or begin or end a group. **/
    Status add(const Record & record, Cursor * cursor);

    /** Unpack a record's colours, alpha and chosen mask, and pass over every other channel. **/
    std::expected<Planes, v3d::type::Failure> planes(const Record & record, const std::optional<MaskChoice> & choice, Cursor * cursor) const;

    /** What a record says of its layer or group, but for the mask. **/
    static Attributes attributes(const Record & record);

    std::expected<boost::shared_ptr<Image>, v3d::type::Failure> pixels(const Record & record, const Planes & planes) const;
    std::expected<Mask, v3d::type::Failure> mask(const MaskChoice & choice, const Planes & planes) const;

    Extent extentOf(const Bounds & bounds) const;

    std::span<const std::uint8_t> bytes_;
    Painting painting_;

    /** Whether the file is a PSB, whose lengths take more bytes. **/
    bool wide_ { false };

    /** How many channels hold the colour: 1 for grey and 3 for RGB. **/
    std::int16_t colours_ { 0 };

    /** The groups begun and not ended, the innermost last, by their places in the painting. **/
    std::vector<std::size_t> open_;
};

};  // namespace v3d::image::production::layer::internal
